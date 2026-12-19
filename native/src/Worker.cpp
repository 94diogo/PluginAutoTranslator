#include "PCH.h"

#include "Worker.h"

#include "Engine.h"
#include "Output.h"
#include "Text.h"
#include "Plugins.h"
#include "Translate.h"

#include <chrono>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
#include <unordered_set>

namespace pat::worker
{
	namespace
	{
		// On-screen notices, in the language the player chose (Portuguese when unknown).
		std::string StartNotice(mcmat::text::Lang a_lang)
		{
			switch (a_lang) {
			case mcmat::text::Lang::kEnglish: return "Translating plugins...";
			case mcmat::text::Lang::kChinese: return "Translating plugins...";
			case mcmat::text::Lang::kSpanish: return "Traduciendo plugins...";
			case mcmat::text::Lang::kItalian: return "Traduzione dei plugin...";
				case mcmat::text::Lang::kGerman: return "Plugins werden übersetzt...";
			default: return "Traduzindo plugins...";
			}
		}

		std::string DoneNotice(mcmat::text::Lang a_lang)
		{
			switch (a_lang) {
			case mcmat::text::Lang::kEnglish: return "Plugins translated. Restart the game.";
			case mcmat::text::Lang::kChinese: return "Plugins translated. Restart the game.";
			case mcmat::text::Lang::kSpanish: return "Plugins traducidos. Reinicia el juego.";
			case mcmat::text::Lang::kItalian: return "Plugin tradotti. Riavvia il gioco.";
				case mcmat::text::Lang::kGerman: return "Plugins übersetzt. Starte das Spiel neu.";
			default: return "Plugins traduzidos. Reinicie o jogo.";
			}
		}

			// Shown when the run finished but no text needed a translation (only English plugins, or
			// only plugins whose model is not installed).
			std::string NothingNotice(mcmat::text::Lang a_lang)
			{
				switch (a_lang) {
				case mcmat::text::Lang::kEnglish: return "No plugin needed translation.";
			case mcmat::text::Lang::kChinese: return "No plugin needed translation.";
				case mcmat::text::Lang::kSpanish: return "Ningún plugin necesitaba traducción.";
				case mcmat::text::Lang::kItalian: return "Nessun plugin aveva bisogno di traduzione.";
					case mcmat::text::Lang::kGerman: return "Kein Plugin musste übersetzt werden.";
				default: return "Nenhum plugin precisou de tradução.";
				}
			}


		// The HUD only shows messages while a game is loaded. The worker starts on the main menu, so a
		// notice raised before the player loads a save is kept (only the latest one) and shown then.
		std::mutex                gNoticeMutex;
		bool                      gInGame = false;
		std::optional<std::string> gPendingNotice;

		void ShowNow(std::string a_text)
		{
			if (auto* tasks = SKSE::GetTaskInterface()) {
				tasks->AddUITask([text = std::move(a_text)]() {
					RE::SendHUDMessage::ShowHUDMessage(text.c_str());
				});
			}
		}

		void Notice(std::string a_text)
		{
			{
				std::lock_guard lock(gNoticeMutex);
				if (!gInGame) {
					gPendingNotice = std::move(a_text);
					return;
				}
			}
			ShowNow(std::move(a_text));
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

			const auto active = plugins::ActivePlugins(pluginsTxt);
			auto       states = output::LoadStates();

			std::set<std::string> activeSet;
			for (const auto& name : active) {
				activeSet.insert(name);
			}
			// Plugins that left the load order: their files go.
			// An empty list (missing or unreadable plugins.txt) must not delete everything: skip this step then.
			for (auto it = states.begin(); !active.empty() && it != states.end();) {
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
				if (plugins::IsOfficial(name)) {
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
			Notice(StartNotice(a_lang));
			mcmat::engine::Init(a_modDir);

			bool wrote = false;
			bool stopped = false;  // the engine became unavailable: no finish notice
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
						stopped = true;
						break;
					}
					for (std::size_t i = 0; i < missing.size(); ++i) {
						if (retry[i]) {
							incomplete = true;  // not cached: an empty answer here would stay empty for good
							continue;
						}
						// An empty answer is not cached: a later run (a model installed since) tries that text again.
						if (!answers[i].empty()) {
							cache[missing[i]] = answers[i];
						}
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
				// An incomplete plugin keeps the file it already has: a missing model must not erase earlier translations.
				if (!incomplete) {
					if (entries.empty()) {
						output::RemoveEntries(info.name);
					} else if (!output::WriteEntries(info.name, entries)) {
						spdlog::error("cannot write the DSD file for {}", info.name);
						continue;
					}
					wrote = wrote || !entries.empty();
				}
				if (incomplete) {
					states.erase(info.name);  // not marked done: the plugin is looked at again next time
				} else {
					states[info.name] = { info.size, info.mtime, entries.size(), output::kRules };
				}
				output::SaveStates(states);
				spdlog::info("{}: {} texts, {} translated now", info.name, fields.size(), entries.size());
			}

			mcmat::engine::Unload();
			if (!stopped) {
				Notice(wrote ? DoneNotice(a_lang) : NothingNotice(a_lang));
			}
		}
	}

	void OnGameLoaded()
	{
		std::optional<std::string> pending;
		{
			std::lock_guard lock(gNoticeMutex);
			gInGame = true;
			pending = std::move(gPendingNotice);
			gPendingNotice.reset();
		}
		if (pending) {
			// The HUD is not ready while the save loads, so the message would be lost: show it a few seconds later.
			std::thread([text = std::move(*pending)]() {
				std::this_thread::sleep_for(std::chrono::seconds(6));
				ShowNow(text);
			}).detach();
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

