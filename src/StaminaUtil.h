#pragma once

namespace RE
{
	class Actor;
}

namespace ERSMS::StaminaUtil
{
	// Same modifier path as Papyrus DamageActorValue — keeps HUD/regen state in sync vs ModActorValue.
	void DamageCurrentStamina(RE::Actor* a_actor, float a_amount);

	// Optional: refresh damaged-stamina regen delay (player HUD pip) after a manual cost.
	void RefreshStaminaRegenDelay(RE::Actor* a_actor, float a_delaySeconds);
}
