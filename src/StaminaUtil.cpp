#include "pch.h"

#include "StaminaUtil.h"

namespace ERSMS::StaminaUtil
{
	void DamageCurrentStamina(RE::Actor* a_actor, float a_amount)
	{
		if (a_amount <= 0.0f || !a_actor) {
			return;
		}
		// Positive third arg on kDamage = restore *from* damage (heal). Negative applies damage to current AV.
		a_actor->AsActorValueOwner()->RestoreActorValue(
			RE::ACTOR_VALUE_MODIFIER::kDamage,
			RE::ActorValue::kStamina,
			-a_amount);
	}

	void RefreshStaminaRegenDelay(RE::Actor* a_actor, float a_delaySeconds)
	{
		if (!a_actor || a_delaySeconds < 0.0f) {
			return;
		}
		a_actor->UpdateRegenDelay(RE::ActorValue::kStamina, a_delaySeconds);
	}
}
