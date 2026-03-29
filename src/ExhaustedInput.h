#pragma once

namespace ERSMS::ExhaustedInput
{
	// Patch AttackBlock / Sprint / Shout PlayerInputHandler::CanProcess so exhausted players cannot
	// start attacks, block, sprint, or powers (JumpHandler is untouched — jump still works).
	void Install();

	// Release held sprint / attack / block when stamina drops into the exhausted band.
	void DropHeldCombatInputs();

	void ResetAfterLoad();
}
