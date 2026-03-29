#include "pch.h"

#include "ExhaustedInput.h"

#include "Config.h"
#include "Log.h"

#include <RE/A/AttackBlockHandler.h>
#include <RE/P/PlayerControls.h>
#include <RE/S/ShoutHandler.h>
#include <RE/S/SprintHandler.h>

#include <atomic>
#include <cstdint>
#include <utility>
#include <vector>

namespace ERSMS::ExhaustedInput
{
	namespace
	{
		using CanProcessFn = bool (*)(RE::PlayerInputHandler* a_self, RE::InputEvent* a_event);

		std::vector<std::pair<std::uintptr_t, CanProcessFn>> g_attackBlockCanProcessOrig;
		std::vector<std::pair<std::uintptr_t, CanProcessFn>> g_sprintCanProcessOrig;
		std::vector<std::pair<std::uintptr_t, CanProcessFn>> g_shoutCanProcessOrig;
		std::atomic<bool> g_installed{ false };

		[[nodiscard]] bool PlayerExhaustedForInputLock()
		{
			const auto& cfg = Config::Get();
			if (!cfg.exhausted_action_lock_enabled) {
				return false;
			}
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!pc) {
				return false;
			}
			const float stam = pc->AsActorValueOwner()->GetActorValue(RE::ActorValue::kStamina);
			return stam <= cfg.exhausted_stamina_epsilon;
		}

		[[nodiscard]] CanProcessFn ResolveOrig(
			RE::PlayerInputHandler* a_self,
			const std::vector<std::pair<std::uintptr_t, CanProcessFn>>& a_map)
		{
			if (!a_self) {
				return nullptr;
			}
			const auto vtbl = *reinterpret_cast<const std::uintptr_t*>(a_self);
			for (const auto& e : a_map) {
				if (e.first == vtbl) {
					return e.second;
				}
			}
			return nullptr;
		}

		bool AttackBlockCanProcessThunk(RE::AttackBlockHandler* a_self, RE::InputEvent* a_event)
		{
			if (PlayerExhaustedForInputLock()) {
				return false;
			}
			CanProcessFn orig = ResolveOrig(
				reinterpret_cast<RE::PlayerInputHandler*>(a_self),
				g_attackBlockCanProcessOrig);
			if (orig) {
				return orig(reinterpret_cast<RE::PlayerInputHandler*>(a_self), a_event);
			}
			return false;
		}

		bool SprintCanProcessThunk(RE::SprintHandler* a_self, RE::InputEvent* a_event)
		{
			if (PlayerExhaustedForInputLock()) {
				return false;
			}
			CanProcessFn orig = ResolveOrig(
				reinterpret_cast<RE::PlayerInputHandler*>(a_self),
				g_sprintCanProcessOrig);
			if (orig) {
				return orig(reinterpret_cast<RE::PlayerInputHandler*>(a_self), a_event);
			}
			return false;
		}

		bool ShoutCanProcessThunk(RE::ShoutHandler* a_self, RE::InputEvent* a_event)
		{
			if (PlayerExhaustedForInputLock()) {
				return false;
			}
			CanProcessFn orig = ResolveOrig(
				reinterpret_cast<RE::PlayerInputHandler*>(a_self),
				g_shoutCanProcessOrig);
			if (orig) {
				return orig(reinterpret_cast<RE::PlayerInputHandler*>(a_self), a_event);
			}
			return false;
		}

		void PatchCanProcessVtable(
			const auto& a_vtables,
			std::vector<std::pair<std::uintptr_t, CanProcessFn>>& a_outMap,
			std::uintptr_t a_thunk)
		{
			constexpr std::size_t kCanProcessIndex = 1;
			for (const auto& vid : a_vtables) {
				const auto addr = vid.address();
				if (!addr) {
					continue;
				}
				REL::Relocation<std::uintptr_t> vtbl{ addr };
				const auto old = vtbl.write_vfunc(kCanProcessIndex, a_thunk);
				if (old != 0) {
					a_outMap.push_back({ addr, reinterpret_cast<CanProcessFn>(old) });
				}
			}
		}
	}

	void DropHeldCombatInputs()
	{
		auto* ctrls = RE::PlayerControls::GetSingleton();
		if (!ctrls) {
			return;
		}
		if (ctrls->attackBlockHandler) {
			ctrls->attackBlockHandler->SetHeldStateActive(false);
		}
		if (ctrls->sprintHandler) {
			ctrls->sprintHandler->SetHeldStateActive(false);
		}
	}

	void Install()
	{
		if (g_installed.exchange(true, std::memory_order_acq_rel)) {
			return;
		}
		if (!Config::Get().exhausted_action_lock_enabled) {
			g_installed.store(false, std::memory_order_release);
			return;
		}

		PatchCanProcessVtable(
			RE::VTABLE_AttackBlockHandler,
			g_attackBlockCanProcessOrig,
			reinterpret_cast<std::uintptr_t>(&AttackBlockCanProcessThunk));
		PatchCanProcessVtable(
			RE::VTABLE_SprintHandler,
			g_sprintCanProcessOrig,
			reinterpret_cast<std::uintptr_t>(&SprintCanProcessThunk));
		PatchCanProcessVtable(
			RE::VTABLE_ShoutHandler,
			g_shoutCanProcessOrig,
			reinterpret_cast<std::uintptr_t>(&ShoutCanProcessThunk));

		ERSMSLog::LineF(
			"ERSMS: exhausted input lock installed (attack/block vtbl=%zu sprint=%zu shout=%zu)",
			g_attackBlockCanProcessOrig.size(),
			g_sprintCanProcessOrig.size(),
			g_shoutCanProcessOrig.size());
	}

	void ResetAfterLoad()
	{
	}
}
