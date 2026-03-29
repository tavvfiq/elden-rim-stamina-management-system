#include "pch.h"

#include "AttackStamina.h"
#include "Config.h"
#include "DodgeMessaging.h"
#include "ExhaustedInput.h"
#include "GuardBreak.h"
#include "GameSettings.h"
#include "Log.h"
#include "PlayerStaminaHook.h"

namespace
{
	void OnSkseLifecycleMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		if (!a_msg) {
			return;
		}
		switch (a_msg->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			ERSMSLog::Line("ERSMS: kDataLoaded");
			ERSMS::Config::Load();
			ERSMS::GameSettings::Apply();
			ERSMS::GameSettings::RestoreSprintWeightsAfterLoad();
			ERSMS::PlayerStaminaHook::Install();
			ERSMS::ExhaustedInput::Install();
			ERSMS::AttackStamina::Register();
			ERSMS::GuardBreak::Register();
			ERSMS::DodgeMessaging::Register();
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
			ERSMSLog::Line("ERSMS: kPostLoadGame");
			ERSMS::PlayerStaminaHook::ResetAfterLoad();
			ERSMS::ExhaustedInput::ResetAfterLoad();
			ERSMS::GameSettings::Apply();
			ERSMS::GameSettings::RestoreSprintWeightsAfterLoad();
			break;
		case SKSE::MessagingInterface::kNewGame:
			ERSMSLog::Line("ERSMS: kNewGame");
			ERSMS::PlayerStaminaHook::ResetAfterLoad();
			ERSMS::ExhaustedInput::ResetAfterLoad();
			ERSMS::GameSettings::Apply();
			ERSMS::GameSettings::RestoreSprintWeightsAfterLoad();
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	ERSMSLog::Init();
	ERSMSLog::Line("ERSMS: plugin loaded");

	const auto* messaging = SKSE::GetMessagingInterface();
	if (!messaging) {
		ERSMSLog::Line("ERSMS: missing messaging interface");
		return false;
	}
	if (!messaging->RegisterListener(OnSkseLifecycleMessage)) {
		ERSMSLog::Line("ERSMS: failed to register lifecycle listener");
	}

	return true;
}
