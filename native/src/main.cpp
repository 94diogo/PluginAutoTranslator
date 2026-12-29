#include "PCH.h"

#include "Worker.h"

#include <spdlog/sinks/basic_file_sink.h>

namespace
{
	constexpr auto kVersion = "2.0.0"sv;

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

	// The file the player downloaded says which language it is for (as in MCM Auto Translator).
	std::optional<mcmat::text::Lang> ReadLanguage(const std::filesystem::path& a_ini, std::wstring& a_code)
	{
		wchar_t value[64]{};
		::GetPrivateProfileStringW(L"General", L"Language", L"", value, static_cast<DWORD>(std::size(value)), a_ini.c_str());
		a_code = value;
		std::wstring language(value);
		for (auto& c : language) {
			c = static_cast<wchar_t>(::towupper(c));
		}
		using mcmat::text::Lang;
		if (language == L"PTBR" || language == L"PORTUGUESE") {
			return Lang::kPortugueseBR;
		}
		if (language == L"RUSSIAN") {
			return Lang::kRussian;
		}
		if (language == L"JAPANESE") {
			return Lang::kJapanese;
		}
		if (language == L"CHINESE") {
			return Lang::kChinese;
		}
		if (language == L"ENGLISH") {
			return Lang::kEnglish;
		}
		if (language == L"SPANISH") {
			return Lang::kSpanish;
		}
		if (language == L"KOREAN") {
			return Lang::kKorean;
		}
		if (language == L"ITALIAN") {
			return Lang::kItalian;
		}
		if (language == L"GERMAN") {
			return Lang::kGerman;
		}
		if (language == L"POLISH") {
			return Lang::kPolish;
		}
		if (language == L"FRENCH") {
			return Lang::kFrench;
		}
		if (language == L"ARABIC") {
			return Lang::kArabic;
		}
		if (language == L"URDU") {
			return Lang::kUrdu;
		}
		if (language == L"MARATHI") {
			return Lang::kMarathi;
		}
		if (language == L"CHINESE_TRADITIONAL") {
			return Lang::kChineseTraditional;
		}
		if (language == L"VIETNAMESE") {
			return Lang::kVietnamese;
		}
		if (language == L"ICELANDIC") {
			return Lang::kIcelandic;
		}
		if (language == L"INDONESIAN") {
			return Lang::kIndonesian;
		}
		if (language == L"HINDI") {
			return Lang::kHindi;
		}
		if (language == L"BENGALI") {
			return Lang::kBengali;
		}
		return std::nullopt;
	}

	void OnDataLoaded()
	{
		const auto dataDir = GameDir() / L"Data";
		const auto pluginsDir = dataDir / L"SKSE" / L"Plugins";
		const auto modDir = pluginsDir / L"PluginAutoTranslator";

		std::wstring code;
		const auto   language = ReadLanguage(pluginsDir / L"PluginAutoTranslator.ini", code);
		if (!language) {
			spdlog::error("PluginAutoTranslator.ini has no valid Language: nothing will be translated");
			return;
		}
		spdlog::info("language {}", mcmat::text::Narrow(code));
		// The state and cache live in %LOCALAPPDATA% (not Documents: OneDrive locks those files).
		// One folder per language: a player who switches packages starts clean.
		wchar_t* local = nullptr;
		_wdupenv_s(&local, nullptr, L"LOCALAPPDATA");
		if (!local) {
			spdlog::error("LOCALAPPDATA not set: nothing will be translated");
			return;
		}
		std::filesystem::path userDir = std::filesystem::path(local) / L"PluginAutoTranslator" / code;
		std::free(local);
		pat::worker::Start(dataDir, userDir, modDir, *language);
	}

	void OnSKSEMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		if (!a_msg) {
			return;
		}
		if (a_msg->type == SKSE::MessagingInterface::kDataLoaded) {
			OnDataLoaded();
		} else if (a_msg->type == SKSE::MessagingInterface::kPostLoadGame || a_msg->type == SKSE::MessagingInterface::kNewGame) {
			pat::worker::OnGameLoaded();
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
