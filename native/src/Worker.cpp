#include "PCH.h"

#include "Worker.h"

#include "Engine.h"
#include "Output.h"
#include "Text.h"
#include "Plugins.h"
#include "Translate.h"

#include <set>
#include <thread>
#include <unordered_set>

namespace pat::worker
{
	namespace
	{
		constexpr auto kDoneNotice = "Plugins traduzidos. Reinicie o jogo."sv;
		constexpr auto kStartNotice = "Traduzindo plugins..."sv;

		void Notice(std::string a_text)
		{
			if (auto* tasks = SKSE::GetTaskInterface()) {
				tasks->AddUITask([text = std::move(a_text)]() {
					RE::SendHUDMessage::ShowHUDMessage(text.c_str());
				});
			}
		}

		// Plugins to translate this session when Data\SKSE\Plugins\PluginAutoTranslator.ini has
		// [Debug] Only=A.esp,B.esp (testing). Empty: all of them.
		std::set<std::string> OnlyList(const std::filesystem::path& a_ini)
		{
			std::set<std::string> out;
			wchar_t               value[4096]{};
			::GetPrivateProfileStringW(L"Debug", L"Only", L"", value, static_cast<DWORD>(std::size(value)), a_ini.c_str());
			std::string list = mcmat::text::Narrow(value);
			std::string item;
			for (const char c : list + ',') {
				if (c == ',') {
					item = std::string(mcmat::text::Trim(item));
					if (!item.empty()) {
						out.insert(mcmat::text::LowerAscii(item));
					}
					item.clear();
				} else {
					item += c;
				}
			}
			return out;
		}

		void Run(std::filesystem::path a_dataDir, std::filesystem::path a_modDir, mcmat::text::Lang a_lang)
		{
			::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);

			wchar_t* local = nullptr;
			_wdupenv_s(&local, nullptr, L"LOCALAPPDATA");
			if (!local) {
				spdlog::error("LOCALAPPDATA not set: nothing translated");
				return;
			}
			const auto pluginsTxt = std::filesystem::path(local) / L"Skyrim Special Edition" / L"plugins.txt";
			std::free(local);

			const auto only = OnlyList(a_dataDir / L"SKSE" / L"Plugins" / L"PluginAutoTranslator.ini");
			const auto active = plugins::ActivePlugins(pluginsTxt);
			auto       states = output::LoadStates();

			std::set<std::string> activeSet;
			for (const auto& name : active) {
				activeSet.insert(name);
			}
			// Plugins that left the load order: their files go.
			for (auto it = states.begin(); it != states.end();) {
				if (!activeSet.contains(it->first)) {
					output::RemoveEntries(it->first);
					it = states.erase(it);
				} else {
					++it;
				}
			}

			// Plugins with work to do: new, changed, or never finished.
			std::vector<plugins::Info> todo;
			for (const auto& name : active) {
				if (plugins::IsOfficial(name) || (!only.empty() && !only.contains(mcmat::text::LowerAscii(name)))) {
					continue;
				}
				plugins::Info info;
				if (!plugins::ReadInfo(a_dataDir / name, info)) {
					spdlog::warn("skip {}: cannot read its header", name);
					continue;
				}
				if (info.localized) {
					spdlog::info("skip {}: localized plugin (text in string tables)", name);
					continue;
				}
				if (info.light) {
					spdlog::info("skip {}: light plugin (ESL), not read in this version", name);
					continue;
				}
				const auto found = states.find(name);
				if (found != states.end() && found->second.rules == output::kRules && found->second.size == info.size && found->second.mtime == info.mtime) {
					continue;
				}
				todo.push_back(std::move(info));
			}
			if (todo.empty()) {
				output::SaveStates(states);
				spdlog::info("nothing new to translate ({} plugins active)", active.size());
				return;
			}

			spdlog::info("{} plugins to translate", todo.size());
			Notice(std::string(kStartNotice));
			mcmat::engine::Init(a_modDir);

			bool wrote = false;
			for (const auto& info : todo) {
				std::vector<plugins::Field> fields;
				if (!plugins::ReadTexts(info, fields)) {
					spdlog::warn("skip {}: malformed records", info.name);
					continue;
				}

				auto cache = output::LoadCache(info.name);
				std::vector<std::string> missing;
				std::unordered_set<std::string> seen;
				for (const auto& field : fields) {
					if (!cache.contains(field.text) && seen.insert(field.text).second) {
						missing.push_back(field.text);
					}
				}

				std::vector<std::string> answers;
				std::vector<bool>        retry;
				bool                     incomplete = false;  // some text must be tried again on a later run
				if (!missing.empty()) {
					if (translate::Run(missing, answers, a_lang, retry) == translate::Outcome::kUnavailable) {
						spdlog::error("engine unavailable: {} and the rest stop for this session", info.name);
						break;
					}
					for (std::size_t i = 0; i < missing.size(); ++i) {
						if (retry[i]) {
							incomplete = true;  // not cached: an empty answer here would stay empty for good
							continue;
						}
						cache[missing[i]] = answers[i];
					}
					output::SaveCache(info.name, cache);
				}

				std::vector<output::Entry> entries;
				for (const auto& field : fields) {
					const auto& pt = cache[field.text];
					if (!pt.empty()) {
						entries.push_back({ field.formId, field.type, pt });
					}
				}
				if (entries.empty()) {
					output::RemoveEntries(info.name);
				} else if (!output::WriteEntries(info.name, entries)) {
					spdlog::error("cannot write the DSD file for {}", info.name);
					continue;
				}
				wrote = wrote || !entries.empty();
				if (incomplete) {
					states.erase(info.name);  // not marked done: the plugin is looked at again next time
				} else {
					states[info.name] = { info.size, info.mtime, entries.size(), output::kRules };
				}
				output::SaveStates(states);
				spdlog::info("{}: {} texts, {} translated now", info.name, fields.size(), entries.size());
			}

			mcmat::engine::Unload();
			if (wrote) {
				Notice(std::string(kDoneNotice));
			}
		}
	}

	void Start(std::filesystem::path a_dataDir, std::filesystem::path a_userDir, std::filesystem::path a_modDir, mcmat::text::Lang a_lang)
	{
		output::Init(std::move(a_userDir), a_dataDir / L"SKSE" / L"Plugins" / L"DynamicStringDistributor");
		std::thread([dataDir = std::move(a_dataDir), modDir = std::move(a_modDir), a_lang]() {
			Run(dataDir, modDir, a_lang);
		}).detach();
	}
}

