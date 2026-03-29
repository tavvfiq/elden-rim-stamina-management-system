#include "pch.h"

#include "GameSettings.h"

#include "Config.h"
#include "Log.h"

namespace ERSMS::GameSettings
{
	namespace
	{
		// Vanilla SSE defaults (Creation Kit) if both read as 0 (e.g. mid-session GMST left at zero).
		constexpr float kVanillaSprintStaminaWeightBase = 5.0f;
		constexpr float kVanillaSprintStaminaWeightMult = 2.0f;

		float g_sprintWeightBaseCombat = 0.0f;
		float g_sprintWeightMultCombat = 0.0f;
		bool g_sprintBaselineCaptured = false;

		void SetFloatGMST(const char* a_name, float a_value)
		{
			auto* coll = RE::GameSettingCollection::GetSingleton();
			if (!coll) {
				ERSMSLog::Line("ERSMS: GameSettingCollection missing");
				return;
			}
			auto* st = coll->GetSetting(a_name);
			if (!st) {
				ERSMSLog::LineF("ERSMS: GMST '%s' not found", a_name);
				return;
			}
			if (st->GetType() != RE::Setting::Type::kFloat) {
				ERSMSLog::LineF("ERSMS: GMST '%s' is not float", a_name);
				return;
			}
			st->data.f = a_value;
		}

		[[nodiscard]] bool ReadFloatGMST(const char* a_name, float& a_out)
		{
			auto* coll = RE::GameSettingCollection::GetSingleton();
			if (!coll) {
				return false;
			}
			auto* st = coll->GetSetting(a_name);
			if (!st || st->GetType() != RE::Setting::Type::kFloat) {
				return false;
			}
			a_out = st->data.f;
			return true;
		}

		void ApplyPlayerStaminaRate()
		{
			const auto& cfg = Config::Get();
			if (!cfg.force_player_stamina_rate) {
				return;
			}
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!pc) {
				return;
			}
			pc->AsActorValueOwner()->SetBaseActorValue(RE::ActorValue::kStaminaRate, cfg.player_stamina_rate);
			if (cfg.debug_log) {
				ERSMSLog::LineF("ERSMS: player StaminaRate base -> %.2f", cfg.player_stamina_rate);
			}
		}
	}

	void Apply()
	{
		const auto& cfg = Config::Get();
		SetFloatGMST("fDamagedStaminaRegenDelay", cfg.damaged_stamina_regen_delay);
		SetFloatGMST("fCombatStaminaRegenRateMult", cfg.combat_stamina_regen_rate_mult);
		if (cfg.weighted_attack_costs && cfg.zero_power_attack_stamina_penalty_gmst) {
			SetFloatGMST("fPowerAttackStaminaPenalty", 0.0f);
		}
		ApplyPlayerStaminaRate();
		CaptureSprintStaminaBaselineIfNeeded();

		if (cfg.debug_log) {
			ERSMSLog::LineF(
				"ERSMS: GMST fDamagedStaminaRegenDelay=%.3f fCombatStaminaRegenRateMult=%.3f",
				cfg.damaged_stamina_regen_delay,
				cfg.combat_stamina_regen_rate_mult);
		}
	}

	void CaptureSprintStaminaBaselineIfNeeded()
	{
		const auto& cfg = Config::Get();
		if (!cfg.infinite_ooc_sprint || g_sprintBaselineCaptured) {
			return;
		}
		float base = 0.0f;
		float mult = 0.0f;
		const bool okBase = ReadFloatGMST("fSprintStaminaWeightBase", base);
		const bool okMult = ReadFloatGMST("fSprintStaminaWeightMult", mult);
		if (!okBase || !okMult) {
			// Without a captured baseline, ApplySprintWeightsForCombat() is a no-op and weights can stay
			// stuck at 0 from OOC — so always fall back to vanilla-like values for restore.
			base = kVanillaSprintStaminaWeightBase;
			mult = kVanillaSprintStaminaWeightMult;
			ERSMSLog::Line(
				"ERSMS: could not read fSprintStaminaWeight* (using vanilla fallback 5/2 for combat restore)");
		} else if (base == 0.0f && mult == 0.0f) {
			base = kVanillaSprintStaminaWeightBase;
			mult = kVanillaSprintStaminaWeightMult;
			if (cfg.debug_log) {
				ERSMSLog::Line("ERSMS: sprint weight GMSTs were 0; using vanilla fallback base/mult");
			}
		}
		g_sprintWeightBaseCombat = base;
		g_sprintWeightMultCombat = mult;
		g_sprintBaselineCaptured = true;
		if (cfg.debug_log) {
			ERSMSLog::LineF(
				"ERSMS: cached combat sprint weights base=%.3f mult=%.3f",
				g_sprintWeightBaseCombat,
				g_sprintWeightMultCombat);
		}
	}

	void ApplySprintWeightsForOutOfCombat()
	{
		SetFloatGMST("fSprintStaminaWeightBase", 0.0f);
		SetFloatGMST("fSprintStaminaWeightMult", 0.0f);
	}

	void ApplySprintWeightsForCombat()
	{
		if (!g_sprintBaselineCaptured) {
			return;
		}
		SetFloatGMST("fSprintStaminaWeightBase", g_sprintWeightBaseCombat);
		SetFloatGMST("fSprintStaminaWeightMult", g_sprintWeightMultCombat);
	}

	void RestoreSprintWeightsAfterLoad()
	{
		const auto& cfg = Config::Get();
		if (!cfg.infinite_ooc_sprint) {
			return;
		}
		CaptureSprintStaminaBaselineIfNeeded();
		ApplySprintWeightsForCombat();
	}
}
