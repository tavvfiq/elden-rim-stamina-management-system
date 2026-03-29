#include "pch.h"

#include "GuardBreak.h"

#include "Config.h"
#include "Log.h"

#include <RE/S/ScriptEventSourceHolder.h>
#include <RE/T/TESHitEvent.h>

namespace ERSMS::GuardBreak
{
	namespace
	{
		struct Sink : RE::BSTEventSink<RE::TESHitEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(
				const RE::TESHitEvent* a_event,
				RE::BSTEventSource<RE::TESHitEvent>*) override
			{
				const auto& cfg = Config::Get();
				if (!cfg.guard_break_enabled) {
					return RE::BSEventNotifyControl::kContinue;
				}
				if (!a_event || !a_event->target) {
					return RE::BSEventNotifyControl::kContinue;
				}
				auto* target = a_event->target.get();
				if (!target || !target->IsPlayerRef()) {
					return RE::BSEventNotifyControl::kContinue;
				}
				if (!a_event->flags.any(RE::TESHitEvent::Flag::kHitBlocked)) {
					return RE::BSEventNotifyControl::kContinue;
				}

				auto* actor = target->As<RE::Actor>();
				if (!actor || !actor->IsBlocking()) {
					return RE::BSEventNotifyControl::kContinue;
				}

				const float stam = actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kStamina);
				if (stam > cfg.exhausted_stamina_epsilon) {
					return RE::BSEventNotifyControl::kContinue;
				}

				static const RE::BSFixedString kRecoilLarge("recoilLarge");
				static const RE::BSFixedString kRecoil("Recoil");
				actor->NotifyAnimationGraph(kRecoilLarge);
				actor->NotifyAnimationGraph(kRecoil);

				if (cfg.debug_log) {
					ERSMSLog::LineF("ERSMS: guard break (stamina=%.3f)", stam);
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		Sink g_sink;
	}

	void Register()
	{
		auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
		if (!holder) {
			ERSMSLog::Line("ERSMS: ScriptEventSourceHolder missing (guard break)");
			return;
		}
		holder->AddEventSink<RE::TESHitEvent>(std::addressof(g_sink));
	}
}
