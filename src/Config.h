#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>

namespace ERSMS
{
	namespace Config
	{
		struct Values
		{
			bool debug_log = false;

			float damaged_stamina_regen_delay = 0.75f;
			float combat_stamina_regen_rate_mult = 1.0f;

			bool force_player_stamina_rate = true;
			float player_stamina_rate = 18.0f;

			// Player only: force passive regen AV bases to 0 (restored when disabled / after load reset).
			bool disable_player_health_regen = false;
			bool disable_player_magicka_regen = false;

			bool block_pause_enabled = true;

			// §2.1: zero sprint stamina drain when not in combat (Elden-style open world).
			bool infinite_ooc_sprint = true;

			bool bow_drain_enabled = true;
			float bow_drain_per_second = 3.0f;

			bool jump_cost_enabled = true;
			float jump_stamina_cost = 10.0f;

			bool dodge_messaging_enabled = true;

			// §3 — weight-scaled melee swing costs; zeros vanilla power-attack stamina GMST when enabled.
			bool weighted_attack_costs = true;
			bool zero_power_attack_stamina_penalty_gmst = true;
			float attack_light_base = 8.0f;
			float attack_light_weight_mult = 1.0f;
			float attack_power_base = 15.0f;
			float attack_power_weight_mult = 1.5f;

			// §4.1 — treat stamina at/below this as "empty" (no sprint drain even in combat).
			float exhausted_stamina_epsilon = 0.05f;

			// Elden-style: block starting attack/block/sprint/shout while exhausted; jump stays usable (no jump cost).
			bool exhausted_action_lock_enabled = true;

			// §4.2 — blocked hit while blocking and stamina depleted → animation notify (best-effort).
			bool guard_break_enabled = true;
		};

		void Load();
		std::optional<std::filesystem::path> GetPluginDirectory();
		const Values& Get();
	}
}
