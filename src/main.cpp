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

	void InitializeLogging()
	{
		auto path = F4SE::log::log_directory();
		if (!path) {
			F4SE::stl::report_and_fail("Failed to find F4SE log directory"sv);
		}

		*path /= std::format("{}.log"sv, Plugin::NAME);
		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
		auto log = std::make_shared<spdlog::logger>("global"s, std::move(sink));
		log->set_level(spdlog::level::trace);
		log->flush_on(spdlog::level::info);
		spdlog::set_default_logger(std::move(log));
	}

	void MessageCallback(F4SE::MessagingInterface::Message* a_msg)
	{
		if (!a_msg || !g_pluginEnabled.load()) {
			return;
		}

		switch (a_msg->type) {
		case F4SE::MessagingInterface::kGameDataReady:
			logger::info("[FPCameraOverhaul] kGameDataReady - initializing");
			Settings::GetSingleton()->Load();
			CameraSettle::Install();
			Menu::Register();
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
	InitializeLogging();
	logger::info("{} v{}.{}.{} loading", Plugin::NAME, Plugin::VERSION[0], Plugin::VERSION[1], Plugin::VERSION[2]);

	F4SE::Init(a_f4se);
	F4SE::AllocTrampoline(128);

	auto* messaging = F4SE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener(MessageCallback)) {
		logger::critical("[FPCameraOverhaul] Failed to register messaging listener");
		g_pluginEnabled.store(false);
		return false;
	}

	logger::info("[FPCameraOverhaul] Plugin loaded, waiting for kGameDataReady");
	return true;
}
