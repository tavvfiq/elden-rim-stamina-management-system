#include "pch.h"

#include "DodgeMessaging.h"

#include "Config.h"
#include "Log.h"
#include "StaminaUtil.h"

#include <atomic>

namespace ERSMS::DodgeMessaging
{
	namespace
	{
		std::atomic<bool> g_listenerRegistered{ false };

		void OnMessage(SKSE::MessagingInterface::Message* a_msg)
		{
			if (!a_msg || a_msg->type != kStaminaCostMessage) {
				return;
			}
			const auto& cfg = Config::Get();
			if (!cfg.dodge_messaging_enabled) {
				return;
			}
			if (a_msg->dataLen < sizeof(float) || !a_msg->data) {
				return;
			}
			const float cost = *static_cast<const float*>(a_msg->data);
			if (cost <= 0.0f) {
				return;
			}
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!pc) {
				return;
			}
			StaminaUtil::DamageCurrentStamina(pc, cost);
			StaminaUtil::RefreshStaminaRegenDelay(pc, cfg.damaged_stamina_regen_delay);
			if (cfg.debug_log) {
				ERSMSLog::LineF("ERSMS: dodge/message stamina cost %.2f", cost);
			}
		}
	}

	void Register()
	{
		if (g_listenerRegistered.exchange(true, std::memory_order_acq_rel)) {
			return;
		}
		const auto* messaging = SKSE::GetMessagingInterface();
		if (!messaging || !messaging->RegisterListener(OnMessage)) {
			g_listenerRegistered.store(false, std::memory_order_release);
			ERSMSLog::Line("ERSMS: failed to register dodge messaging listener");
		}
	}
}
