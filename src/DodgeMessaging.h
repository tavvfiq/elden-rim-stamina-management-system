#pragma once

#include <cstdint>

namespace ERSMS::DodgeMessaging
{
	// Dodge / iframe mods can call:
	// SKSE::GetMessagingInterface()->Dispatch(
	//   pluginName, kStaminaCostMessage, static_cast<void*>(&cost), sizeof(float));
	// where cost is positive stamina lost (triggers damaged-stamina regen delay like other costs).
	inline constexpr std::uint32_t kStaminaCostMessage =
		(static_cast<std::uint32_t>('E')) | (static_cast<std::uint32_t>('R') << 8) |
		(static_cast<std::uint32_t>('M') << 16) | (static_cast<std::uint32_t>('1') << 24);

	void Register();
}
