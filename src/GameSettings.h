#pragma once

namespace ERSMS::GameSettings
{
	// GMST overrides + optional player StaminaRate base (config).
	void Apply();

	// Snapshot fSprintStaminaWeight* once (when infinite_ooc_sprint is enabled).
	void CaptureSprintStaminaBaselineIfNeeded();

	void ApplySprintWeightsForOutOfCombat();
	void ApplySprintWeightsForCombat();

	// After load/new game: undo stuck OOC zeros before the next player tick.
	void RestoreSprintWeightsAfterLoad();
}
