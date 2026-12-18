#include "PCH.h"

#include "Worker.h"

#include <spdlog/sinks/basic_file_sink.h>

namespace
{
	constexpr auto kVersion = "1.0.0"sv;

	void InitLog()
	{
		auto path = SKSE::log::log_directory();
		if (!path) {
			return;
		}
		*path /= "PluginAutoTranslator.log";
		try {
			auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
			auto logger = std::make_shared<spdlog::logger>("pat", std::move(sink));
			logger->set_level(spdlog::level::info);
			logger->flush_on(spdlog::level::info);
			logger->set_pattern("[%H:%M:%S.%e] %v");
			spdlog::set_default_logger(std::move(logger));
		} catch (...) {
			// No log file: the plugin still works.
		}
	}

	std::filesystem::path GameDir()
	{
		wchar_t     buffer[MAX_PATH * 4]{};
		const DWORD length = ::GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
		return std::filesystem::path(std::wstring(buffer, length)).parent_path();
	}

	void OnDataLoaded()
	{
		const auto dataDir = GameDir() / L"Data";
		const auto modDir = dataDir / L"SKSE" / L"Plugins" / L"PluginAutoTranslator";
		auto       userDir = SKSE::log::log_directory();
		if (!userDir) {
			spdlog::error("no SKSE folder in Documents: nothing will be translated");
			return;
		}
		*userDir /= "PluginAutoTranslator";
		pat::worker::Start(dataDir, *userDir, modDir);
	}

	void OnSKSEMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		if (a_msg && a_msg->type == SKSE::MessagingInterface::kDataLoaded) {
			OnDataLoaded();
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	InitLog();
	SKSE::InitInfo info{};
	info.log = false;
	SKSE::Init(a_skse, info);

	spdlog::info("Plugin Auto Translator {} game {}", kVersion, a_skse->RuntimeVersion().string());

	if (auto* messaging = SKSE::GetMessagingInterface()) {
		messaging->RegisterListener(OnSKSEMessage);
	}
	return true;
}
