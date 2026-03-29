#include "pch.h"

#include "Config.h"
#include "Log.h"

#include <REX/W32.h>

#include <algorithm>
#include <filesystem>
#include <string>

#include <toml.hpp>

namespace ERSMS
{
	namespace Config
	{
		namespace
		{
			Values s_values;
			bool s_loaded = false;
		}

		static void LoadFile(const std::filesystem::path& a_path)
		{
			try {
				auto result = toml::try_parse(a_path.string().c_str());
				if (!result.is_ok()) {
					ERSMSLog::Line("ERSMS: toml parse failed, using defaults");
					return;
				}

				const auto& tbl = result.unwrap();
				auto& v = s_values;
				v.debug_log = toml::find_or<bool>(tbl, "debug_log", v.debug_log);
				v.damaged_stamina_regen_delay =
					toml::find_or<float>(tbl, "damaged_stamina_regen_delay", v.damaged_stamina_regen_delay);
				v.combat_stamina_regen_rate_mult =
					toml::find_or<float>(tbl, "combat_stamina_regen_rate_mult", v.combat_stamina_regen_rate_mult);
				v.force_player_stamina_rate =
					toml::find_or<bool>(tbl, "force_player_stamina_rate", v.force_player_stamina_rate);
				v.player_stamina_rate = toml::find_or<float>(tbl, "player_stamina_rate", v.player_stamina_rate);
				v.disable_player_health_regen =
					toml::find_or<bool>(tbl, "disable_player_health_regen", v.disable_player_health_regen);
				v.disable_player_magicka_regen =
					toml::find_or<bool>(tbl, "disable_player_magicka_regen", v.disable_player_magicka_regen);
				v.block_pause_enabled = toml::find_or<bool>(tbl, "block_pause_enabled", v.block_pause_enabled);
				v.infinite_ooc_sprint =
					toml::find_or<bool>(tbl, "infinite_ooc_sprint", v.infinite_ooc_sprint);
				v.bow_drain_enabled = toml::find_or<bool>(tbl, "bow_drain_enabled", v.bow_drain_enabled);
				v.bow_drain_per_second =
					toml::find_or<float>(tbl, "bow_drain_per_second", v.bow_drain_per_second);
				v.jump_cost_enabled = toml::find_or<bool>(tbl, "jump_cost_enabled", v.jump_cost_enabled);
				v.jump_stamina_cost = toml::find_or<float>(tbl, "jump_stamina_cost", v.jump_stamina_cost);
				v.dodge_messaging_enabled =
					toml::find_or<bool>(tbl, "dodge_messaging_enabled", v.dodge_messaging_enabled);

				v.weighted_attack_costs =
					toml::find_or<bool>(tbl, "weighted_attack_costs", v.weighted_attack_costs);
				v.zero_power_attack_stamina_penalty_gmst = toml::find_or<bool>(
					tbl,
					"zero_power_attack_stamina_penalty_gmst",
					v.zero_power_attack_stamina_penalty_gmst);
				v.attack_light_base = toml::find_or<float>(tbl, "attack_light_base", v.attack_light_base);
				v.attack_light_weight_mult =
					toml::find_or<float>(tbl, "attack_light_weight_mult", v.attack_light_weight_mult);
				v.attack_power_base = toml::find_or<float>(tbl, "attack_power_base", v.attack_power_base);
				v.attack_power_weight_mult =
					toml::find_or<float>(tbl, "attack_power_weight_mult", v.attack_power_weight_mult);
				v.exhausted_stamina_epsilon =
					toml::find_or<float>(tbl, "exhausted_stamina_epsilon", v.exhausted_stamina_epsilon);
				v.exhausted_action_lock_enabled = toml::find_or<bool>(
					tbl,
					"exhausted_action_lock_enabled",
					v.exhausted_action_lock_enabled);
				v.guard_break_enabled =
					toml::find_or<bool>(tbl, "guard_break_enabled", v.guard_break_enabled);

				v.damaged_stamina_regen_delay = (std::max)(0.0f, v.damaged_stamina_regen_delay);
				v.bow_drain_per_second = (std::max)(0.0f, v.bow_drain_per_second);
				v.jump_stamina_cost = (std::max)(0.0f, v.jump_stamina_cost);
				v.player_stamina_rate = (std::max)(0.0f, v.player_stamina_rate);
				v.exhausted_stamina_epsilon = (std::max)(0.0f, v.exhausted_stamina_epsilon);
				v.attack_light_base = (std::max)(0.0f, v.attack_light_base);
				v.attack_light_weight_mult = (std::max)(0.0f, v.attack_light_weight_mult);
				v.attack_power_base = (std::max)(0.0f, v.attack_power_base);
				v.attack_power_weight_mult = (std::max)(0.0f, v.attack_power_weight_mult);

				ERSMSLog::Line("ERSMS: loaded ersms.toml");
			} catch (...) {
				ERSMSLog::Line("ERSMS: exception parsing ersms.toml, using defaults");
			}
		}

		void Load()
		{
			if (s_loaded) {
				return;
			}
			s_loaded = true;

			auto pluginDir = GetPluginDirectory();
			if (!pluginDir || pluginDir->empty()) {
				ERSMSLog::Line("ERSMS: plugin directory unavailable; using defaults");
				return;
			}
			const auto path = *pluginDir / "ersms.toml";
			if (std::filesystem::exists(path)) {
				ERSMSLog::LineF("ERSMS: reading '%s'", path.string().c_str());
				LoadFile(path);
			} else {
				ERSMSLog::Line("ERSMS: ersms.toml not found; using defaults");
			}
		}

		std::optional<std::filesystem::path> GetPluginDirectory()
		{
			REX::W32::HMODULE hMod = nullptr;
			const wchar_t* dllNames[] = { L"ersms.dll", L"ERSMS.dll" };
			for (const wchar_t* dllName : dllNames) {
				hMod = REX::W32::GetModuleHandleW(dllName);
				if (hMod) {
					break;
				}
			}
			if (!hMod) {
				return std::nullopt;
			}

			wchar_t buf[REX::W32::MAX_PATH]{};
			if (REX::W32::GetModuleFileNameW(hMod, buf, static_cast<std::uint32_t>(std::size(buf))) == 0) {
				return std::nullopt;
			}
			std::filesystem::path p(buf);
			p = p.remove_filename();
			return p;
		}

		const Values& Get()
		{
			return s_values;
		}
	}
}
