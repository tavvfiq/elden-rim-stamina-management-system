#include "pch.h"

#include "AttackStamina.h"

#include "Config.h"
#include "Log.h"
#include "StaminaUtil.h"

#include <RE/T/TESObjectWEAP.h>

#include <chrono>

namespace ERSMS::AttackStamina
{
	namespace
	{
		[[nodiscard]] bool IsMeleeWeapon(const RE::TESForm* a_form)
		{
			const auto* w = a_form ? a_form->As<RE::TESObjectWEAP>() : nullptr;
			if (!w) {
				return false;
			}
			const auto t = w->GetWeaponType();
			return t != RE::WEAPON_TYPE::kBow && t != RE::WEAPON_TYPE::kCrossbow;
		}

		[[nodiscard]] float WeaponWeightOrZero(const RE::TESForm* a_form)
		{
			const auto* w = a_form ? a_form->As<RE::TESObjectWEAP>() : nullptr;
			return w ? w->weight : 0.0f;
		}

		[[nodiscard]] float CombinedMeleeWeaponWeight(RE::Actor* a_actor)
		{
			const auto* r = a_actor->GetEquippedObject(false);
			const auto* l = a_actor->GetEquippedObject(true);
			const bool rMelee = IsMeleeWeapon(r);
			const bool lMelee = IsMeleeWeapon(l);
			float sum = 0.0f;
			if (rMelee) {
				sum += WeaponWeightOrZero(r);
			}
			if (lMelee) {
				sum += WeaponWeightOrZero(l);
			}
			if (rMelee || lMelee) {
				return sum;
			}
			return 0.0f;
		}

		[[nodiscard]] bool TryGetPowerAttack(RE::Actor* a_actor, bool& a_out)
		{
			a_out = false;
			static const RE::BSFixedString kIsPowerAttack("IsPowerAttack");
			if (a_actor->GetGraphVariableBool(kIsPowerAttack, a_out)) {
				return true;
			}
			static const RE::BSFixedString kPowerAttack("PowerAttack");
			return a_actor->GetGraphVariableBool(kPowerAttack, a_out);
		}

		struct Sink : RE::BSTEventSink<SKSE::ActionEvent>
		{
			RE::BSEventNotifyControl ProcessEvent(
				const SKSE::ActionEvent* a_event,
				RE::BSTEventSource<SKSE::ActionEvent>*) override
			{
				if (!a_event || a_event->type != SKSE::ActionEvent::Type::kWeaponSwing) {
					return RE::BSEventNotifyControl::kContinue;
				}
				const auto& cfg = Config::Get();
				if (!cfg.weighted_attack_costs) {
					return RE::BSEventNotifyControl::kContinue;
				}

				auto* actor = a_event->actor;
				if (!actor || !actor->IsPlayerRef()) {
					return RE::BSEventNotifyControl::kContinue;
				}

				const auto* right = actor->GetEquippedObject(false);
				if (right && right->IsWeapon()) {
					const auto* rw = right->As<RE::TESObjectWEAP>();
					if (rw) {
						const auto wt = rw->GetWeaponType();
						if (wt == RE::WEAPON_TYPE::kBow || wt == RE::WEAPON_TYPE::kCrossbow) {
							return RE::BSEventNotifyControl::kContinue;
						}
					}
				}

				const auto now = std::chrono::steady_clock::now();
				if (now - lastSwing_ < debounce_) {
					return RE::BSEventNotifyControl::kContinue;
				}
				lastSwing_ = now;

				const float w = CombinedMeleeWeaponWeight(actor);
				bool power = false;
				(void)TryGetPowerAttack(actor, power);

				const float cost =
					power ? (cfg.attack_power_base + w * cfg.attack_power_weight_mult) :
							(cfg.attack_light_base + w * cfg.attack_light_weight_mult);

				if (cost <= 0.0f) {
					return RE::BSEventNotifyControl::kContinue;
				}

				const float cur = actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kStamina);
				if (cur <= cfg.exhausted_stamina_epsilon) {
					return RE::BSEventNotifyControl::kContinue;
				}

				StaminaUtil::DamageCurrentStamina(actor, cost);
				StaminaUtil::RefreshStaminaRegenDelay(actor, cfg.damaged_stamina_regen_delay);

				if (cfg.debug_log) {
					ERSMSLog::LineF(
						"ERSMS: melee swing cost=%.2f (power=%d weight=%.2f)",
						cost,
						power ? 1 : 0,
						w);
				}
				return RE::BSEventNotifyControl::kContinue;
			}

			std::chrono::steady_clock::time_point lastSwing_{};
			const std::chrono::milliseconds debounce_{ 150 };
		};

		Sink g_sink;
	}

	void Register()
	{
		if (const auto src = SKSE::GetActionEventSource()) {
			src->AddEventSink(std::addressof(g_sink));
		} else {
			ERSMSLog::Line("ERSMS: ActionEvent source missing (attack stamina)");
		}
	}
}
