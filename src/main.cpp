#include "CameraSettle.h"
#include "Menu.h"
#include "Settings.h"

namespace Plugin
{
	static constexpr auto NAME = "FPCameraOverhaul"sv;
	static constexpr auto VERSION = REL::Version{ 1, 0, 0 };
}

namespace
{
	std::atomic<bool> g_pluginEnabled{ true };

	void MessageCallback(F4SE::MessagingInterface::Message* a_msg)
	{
		if (!a_msg || !g_pluginEnabled.load()) {
			return;
		}

		switch (a_msg->type) {
		case F4SE::MessagingInterface::kPostLoad:
			// Every F4SE plugin has returned from Load, so F4SE Menu Framework
			// is available regardless of plugins.txt order.
			Menu::Register();
			break;

		case F4SE::MessagingInterface::kGameDataReady:
			logger::info("[FPCameraOverhaul] kGameDataReady - initializing");
			Settings::GetSingleton()->Load();
			CameraSettle::Install();
			break;

		case F4SE::MessagingInterface::kPostLoadGame:
		case F4SE::MessagingInterface::kNewGame:
			logger::info("[FPCameraOverhaul] Game loaded - refreshing state");
			Settings::GetSingleton()->Load();
			CameraSettle::CameraSettleManager::GetSingleton()->OnGameLoaded();
			break;

		default:
			break;
		}
	}
}

extern "C" DLLEXPORT bool F4SEAPI F4SEPlugin_Query(const F4SE::QueryInterface* a_f4se, F4SE::PluginInfo* a_info)
{
	a_info->infoVersion = F4SE::PluginInfo::kVersion;
	a_info->name = Plugin::NAME.data();
	a_info->version = 1;

	if (a_f4se->IsEditor()) {
		return false;
	}

	if (a_f4se->RuntimeVersion() < F4SE::RUNTIME_1_10_162) {
		return false;
	}

	return true;
}

extern "C" DLLEXPORT bool F4SEAPI F4SEPlugin_Load(const F4SE::LoadInterface* a_f4se)
{
	F4SE::Init(a_f4se, {
		.log = true,
		.logName = Plugin::NAME.data(),
		.trampoline = false,
	});

	logger::info("{} v{}.{}.{} loading", Plugin::NAME, Plugin::VERSION[0], Plugin::VERSION[1], Plugin::VERSION[2]);
	logger::info(
		"Runtime {} selected ({})",
		a_f4se->RuntimeVersion().string(),
		REX::FModule::IsRuntimeOG() ? "OG" :
			REX::FModule::IsRuntimeNG() ? "NG" : "AE");

	auto* messaging = F4SE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener(MessageCallback)) {
		logger::critical("[FPCameraOverhaul] Failed to register messaging listener");
		g_pluginEnabled.store(false);
		return false;
	}

	logger::info("[FPCameraOverhaul] Plugin loaded, waiting for kPostLoad / kGameDataReady");
	return true;
}
