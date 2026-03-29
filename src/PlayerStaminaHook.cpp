#include "pch.h"

#include "PlayerStaminaHook.h"

#include "Config.h"
#include "ExhaustedInput.h"
#include "GameSettings.h"
#include "Log.h"
#include "StaminaUtil.h"

#include <RE/C/CombatGroup.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <optional>
#include <unordered_set>
#include <utility>
#include <vector>

namespace ERSMS::PlayerStaminaHook
{
	namespace
	{
		using ActorUpdateFn = void (*)(RE::Actor*, float);

		std::vector<std::pair<std::uintptr_t, ActorUpdateFn>> g_playerUpdateVtableOrig;
		std::atomic<bool> g_installed{ false };

		bool g_wasBlocking = false;
		float g_savedStaminaRateMult = 1.0f;

		std::optional<bool> g_lastCombatSprintWeightsOn;

		bool g_wasJumpPhysicsState = false;
		std::chrono::steady_clock::time_point g_lastJumpStaminaCharge{};

		struct SavedHealthRegenBases
		{
			float healRateMult;
			float combatHealthRegenMult;
		};
		std::optional<SavedHealthRegenBases> g_savedHealthRegen;
		std::optional<float> g_savedMagickaRateMultBase;

		bool g_prevPlayerExhausted = false;

		[[nodiscard]] ActorUpdateFn ResolveOriginal(RE::Actor* a_actor)
		{
			if (!a_actor) {
				return nullptr;
			}
			const auto vtbl = *reinterpret_cast<const std::uintptr_t*>(a_actor);
			for (const auto& e : g_playerUpdateVtableOrig) {
				if (e.first == vtbl) {
					return e.second;
				}
			}
			return nullptr;
		}

		[[nodiscard]] bool IsBowHeld(const RE::Actor* a_actor)
		{
			const auto* st = a_actor->AsActorState();
			if (!st) {
				return false;
			}
			switch (st->GetAttackState()) {
			case RE::ATTACK_STATE_ENUM::kBowDraw:
			case RE::ATTACK_STATE_ENUM::kBowAttached:
			case RE::ATTACK_STATE_ENUM::kBowDrawn:
				return true;
			default:
				return false;
			}
		}

		void CostStamina(RE::Actor* a_actor, float a_amount)
		{
			// Bow hold uses this every frame — do not call UpdateRegenDelay here (would freeze the regen pip).
			StaminaUtil::DamageCurrentStamina(a_actor, a_amount);
		}

		// Actor::IsInCombat() alone is often wrong for the Dragonborn; active combat targets are a reliable signal.
		[[nodiscard]] bool PlayerEffectivelyInCombat(RE::PlayerCharacter* a_pc)
		{
			if (!a_pc) {
				return false;
			}
			if (a_pc->IsInCombat()) {
				return true;
			}
			const auto* cg = a_pc->GetInfoRuntimeData().combatGroup;
			return cg && !cg->targets.empty();
		}

		// Anim graph jump events are inconsistent (tag vs payload, FNIS names). Havok kJumping is reliable.
		void MaybeApplyJumpStaminaFromController(RE::PlayerCharacter* a_pc, const Config::Values& cfg)
		{
			if (!a_pc || a_pc->IsDead() || a_pc->IsOnMount()) {
				g_wasJumpPhysicsState = false;
				return;
			}
			auto* ctrl = a_pc->GetCharController();
			if (!ctrl) {
				return;
			}
			const bool jumping =
				ctrl->context.currentState == RE::hkpCharacterStateType::kJumping ||
				ctrl->flags.all(RE::CHARACTER_FLAGS::kJumping);

			// Elden-style: at 0 stamina you can still jump at full height with no stamina cost.
			const float stamJump = a_pc->AsActorValueOwner()->GetActorValue(RE::ActorValue::kStamina);
			const bool exhaustedForJump = stamJump <= cfg.exhausted_stamina_epsilon;

			if (cfg.jump_cost_enabled && cfg.jump_stamina_cost > 0.0f && !exhaustedForJump) {
				if (jumping && !g_wasJumpPhysicsState) {
					const auto now = std::chrono::steady_clock::now();
					if (now - g_lastJumpStaminaCharge >= std::chrono::milliseconds(350)) {
						StaminaUtil::DamageCurrentStamina(a_pc, cfg.jump_stamina_cost);
						StaminaUtil::RefreshStaminaRegenDelay(a_pc, cfg.damaged_stamina_regen_delay);
						g_lastJumpStaminaCharge = now;
						if (cfg.debug_log) {
							ERSMSLog::LineF(
								"ERSMS: jump stamina (controller) cost=%.2f state=%u flags=0x%X",
								cfg.jump_stamina_cost,
								static_cast<std::uint32_t>(ctrl->context.currentState),
								ctrl->flags.underlying());
						}
					}
				}
			}
			g_wasJumpPhysicsState = jumping;
		}

		void ApplyPlayerRegenLocks(RE::PlayerCharacter* a_pc, const Config::Values& cfg)
		{
			auto* av = a_pc->AsActorValueOwner();
			if (!av) {
				return;
			}

			if (cfg.disable_player_health_regen) {
				if (!g_savedHealthRegen) {
					g_savedHealthRegen = SavedHealthRegenBases{
						av->GetBaseActorValue(RE::ActorValue::kHealRateMult),
						av->GetBaseActorValue(RE::ActorValue::kCombatHealthRegenMultiply)
					};
					if (cfg.debug_log) {
						ERSMSLog::LineF(
							"ERSMS: health regen lock on (saved HealRateMult=%.3f CombatHealthRegenMult=%.3f)",
							g_savedHealthRegen->healRateMult,
							g_savedHealthRegen->combatHealthRegenMult);
					}
				}
				av->SetActorValue(RE::ActorValue::kHealRateMult, 0.0f);
				av->SetActorValue(RE::ActorValue::kCombatHealthRegenMultiply, 0.0f);
			} else if (g_savedHealthRegen) {
				av->SetActorValue(RE::ActorValue::kHealRateMult, g_savedHealthRegen->healRateMult);
				av->SetActorValue(
					RE::ActorValue::kCombatHealthRegenMultiply,
					g_savedHealthRegen->combatHealthRegenMult);
				g_savedHealthRegen.reset();
				if (cfg.debug_log) {
					ERSMSLog::Line("ERSMS: health regen lock off (restored bases)");
				}
			}

			if (cfg.disable_player_magicka_regen) {
				if (!g_savedMagickaRateMultBase) {
					g_savedMagickaRateMultBase = av->GetBaseActorValue(RE::ActorValue::kMagickaRateMult);
					if (cfg.debug_log) {
						ERSMSLog::LineF(
							"ERSMS: magicka regen lock on (saved MagickaRateMult=%.3f)",
							*g_savedMagickaRateMultBase);
					}
				}
				av->SetActorValue(RE::ActorValue::kMagickaRateMult, 0.0f);
			} else if (g_savedMagickaRateMultBase) {
				av->SetActorValue(RE::ActorValue::kMagickaRateMult, *g_savedMagickaRateMultBase);
				g_savedMagickaRateMultBase.reset();
				if (cfg.debug_log) {
					ERSMSLog::Line("ERSMS: magicka regen lock off (restored base)");
				}
			}
		}

		void OnPlayerPostUpdate(RE::PlayerCharacter* a_pc, float a_delta)
		{
			if (!a_pc) {
				return;
			}
			const auto& cfg = Config::Get();

			{
				const float stam = a_pc->AsActorValueOwner()->GetActorValue(RE::ActorValue::kStamina);
				const bool exhausted = stam <= cfg.exhausted_stamina_epsilon;
				if (cfg.exhausted_action_lock_enabled && exhausted && !g_prevPlayerExhausted) {
					ExhaustedInput::DropHeldCombatInputs();
				}
				g_prevPlayerExhausted = exhausted;

				bool combatSprintOn = !exhausted;
				if (cfg.infinite_ooc_sprint) {
					combatSprintOn = combatSprintOn && PlayerEffectivelyInCombat(a_pc);
				}
				if (cfg.infinite_ooc_sprint || exhausted) {
					GameSettings::CaptureSprintStaminaBaselineIfNeeded();
				}
				if (!g_lastCombatSprintWeightsOn.has_value() ||
					*g_lastCombatSprintWeightsOn != combatSprintOn) {
					if (combatSprintOn) {
						GameSettings::ApplySprintWeightsForCombat();
					} else {
						GameSettings::ApplySprintWeightsForOutOfCombat();
					}
					g_lastCombatSprintWeightsOn = combatSprintOn;
					if (cfg.debug_log) {
						const auto* cg = a_pc->GetInfoRuntimeData().combatGroup;
						const std::size_t nTargets = (cg && !cg->targets.empty()) ? cg->targets.size() : 0;
						ERSMSLog::LineF(
							"ERSMS: sprint GMST %s (exhausted=%d inCombat=%d targets=%zu)",
							combatSprintOn ? "combat" : "zero",
							exhausted ? 1 : 0,
							PlayerEffectivelyInCombat(a_pc) ? 1 : 0,
							nTargets);
					}
				}
			}

			if (cfg.block_pause_enabled) {
				const bool blocking = a_pc->IsBlocking();
				if (blocking != g_wasBlocking) {
					if (blocking) {
						g_savedStaminaRateMult =
							a_pc->AsActorValueOwner()->GetActorValue(RE::ActorValue::kStaminaRateMult);
						a_pc->AsActorValueOwner()->SetActorValue(RE::ActorValue::kStaminaRateMult, 0.0f);
						if (cfg.debug_log) {
							ERSMSLog::LineF("ERSMS: block start (saved StaminaRateMult=%.3f)", g_savedStaminaRateMult);
						}
					} else {
						a_pc->AsActorValueOwner()->SetActorValue(
							RE::ActorValue::kStaminaRateMult,
							g_savedStaminaRateMult);
						if (cfg.debug_log) {
							ERSMSLog::Line("ERSMS: block end (restored StaminaRateMult)");
						}
					}
					g_wasBlocking = blocking;
				} else if (blocking) {
					const float m =
						a_pc->AsActorValueOwner()->GetActorValue(RE::ActorValue::kStaminaRateMult);
					if (std::fabs(m) > 1.0e-3f) {
						a_pc->AsActorValueOwner()->SetActorValue(RE::ActorValue::kStaminaRateMult, 0.0f);
					}
				}
			} else if (g_wasBlocking) {
				a_pc->AsActorValueOwner()->SetActorValue(RE::ActorValue::kStaminaRateMult, g_savedStaminaRateMult);
				g_wasBlocking = false;
			}

			if (cfg.disable_player_health_regen || cfg.disable_player_magicka_regen ||
				g_savedHealthRegen || g_savedMagickaRateMultBase) {
				ApplyPlayerRegenLocks(a_pc, cfg);
			}

			if (cfg.bow_drain_enabled && cfg.bow_drain_per_second > 0.0f && IsBowHeld(a_pc)) {
				CostStamina(a_pc, cfg.bow_drain_per_second * a_delta);
			}

			MaybeApplyJumpStaminaFromController(a_pc, cfg);
		}

		void PlayerCharacterUpdateThunk(RE::Actor* a_this, float a_delta)
		{
			ActorUpdateFn orig = ResolveOriginal(a_this);
			if (!orig && !g_playerUpdateVtableOrig.empty()) {
				orig = g_playerUpdateVtableOrig.front().second;
			}
			if (orig) {
				orig(a_this, a_delta);
			} else {
				static std::atomic<bool> s_logged{ false };
				if (!s_logged.exchange(true, std::memory_order_acq_rel)) {
					ERSMSLog::Line("ERSMS: PlayerCharacter::Update original not resolved");
				}
			}

			if (a_this && a_this->IsPlayerRef()) {
				OnPlayerPostUpdate(static_cast<RE::PlayerCharacter*>(a_this), a_delta);
			}
		}

		void PatchPlayerCharacterVtables()
		{
			const std::size_t idx = REL::Relocate<std::size_t>(0xADu, 0xAFu);
			std::unordered_set<std::uintptr_t> patched{};
			for (const auto& vid : RE::VTABLE_PlayerCharacter) {
				const auto addr = vid.address();
				if (!addr || !patched.insert(addr).second) {
					continue;
				}
				REL::Relocation<std::uintptr_t> vtbl{ addr };
				const auto old = vtbl.write_vfunc(idx, &PlayerCharacterUpdateThunk);
				if (old != 0) {
					g_playerUpdateVtableOrig.push_back({ addr, reinterpret_cast<ActorUpdateFn>(old) });
				}
			}
		}
	}

	void Install()
	{
		if (g_installed.exchange(true, std::memory_order_acq_rel)) {
			return;
		}
		PatchPlayerCharacterVtables();
		ERSMSLog::LineF(
			"ERSMS: PlayerCharacter::Update hook installed (vtbl=%zu)",
			g_playerUpdateVtableOrig.size());
	}

	void ResetAfterLoad()
	{
		// Do not touch ActorValues here — the loaded save owns them. Only reset session flags so the
		// next Update re-syncs from the live actor.
		g_wasBlocking = false;
		g_savedStaminaRateMult = 1.0f;
		g_lastCombatSprintWeightsOn.reset();
		g_wasJumpPhysicsState = false;
		g_lastJumpStaminaCharge = {};
		g_savedHealthRegen.reset();
		g_savedMagickaRateMultBase.reset();
		g_prevPlayerExhausted = false;
	}
}
