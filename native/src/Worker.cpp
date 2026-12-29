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
			case mcmat::text::Lang::kRussian: return "Перевод плагинов...";
			case mcmat::text::Lang::kSpanish: return "Traduciendo plugins...";
			case mcmat::text::Lang::kItalian: return "Traduzione dei plugin...";
			case mcmat::text::Lang::kFrench: return "Traduction des plugins...";
			case mcmat::text::Lang::kGerman: return "Plugins werden übersetzt...";
			case mcmat::text::Lang::kJapanese: return "プラグインを翻訳中...";
			case mcmat::text::Lang::kKorean: return "플러그인 번역 중...";
			case mcmat::text::Lang::kPolish: return "Tlumaczenie pluginow...";  // ASCII: the HUD font has no Polish letters
			case mcmat::text::Lang::kArabic: return "جارٍ ترجمة الإضافات...";
			case mcmat::text::Lang::kUrdu: return "پلگ ان ترجمہ ہو رہے ہیں...";
			case mcmat::text::Lang::kMarathi: return "प्लगइन अनुवादित होत आहेत...";
			case mcmat::text::Lang::kChineseTraditional: return "正在翻譯外掛...";
			case mcmat::text::Lang::kVietnamese: return "Đang dịch plugin...";
			case mcmat::text::Lang::kIcelandic: return "Þýði viðbætur...";
			case mcmat::text::Lang::kHindi: return "प्लगइन का अनुवाद हो रहा है...";
			case mcmat::text::Lang::kBengali: return "প্লাগইন অনুবাদ করা হচ্ছে...";
			default: return "Traduzindo plugins...";
			}
		}

		std::string DoneNotice(mcmat::text::Lang a_lang)
		{
			switch (a_lang) {
			case mcmat::text::Lang::kEnglish: return "Plugins translated. Restart the game.";
			case mcmat::text::Lang::kChinese: return "Plugins translated. Restart the game.";
			case mcmat::text::Lang::kRussian: return "Плагины переведены. Перезапустите игру.";
			case mcmat::text::Lang::kSpanish: return "Plugins traducidos. Reinicia el juego.";
			case mcmat::text::Lang::kItalian: return "Plugin tradotti. Riavvia il gioco.";
			case mcmat::text::Lang::kFrench: return "Plugins traduits. Redémarrez le jeu.";
			case mcmat::text::Lang::kGerman: return "Plugins übersetzt. Starte das Spiel neu.";
			case mcmat::text::Lang::kJapanese: return "プラグインの翻訳が完了しました。ゲームを再起動してください。";
			case mcmat::text::Lang::kKorean: return "플러그인 번역 완료. 게임을 다시 시작하세요.";
			case mcmat::text::Lang::kPolish: return "Pluginy przetlumaczone. Uruchom gre ponownie.";  // ASCII: the HUD font has no Polish letters
			case mcmat::text::Lang::kArabic: return "تمت ترجمة الإضافات. أعد تشغيل اللعبة.";
			case mcmat::text::Lang::kUrdu: return "پلگ ان ترجمہ ہو گئے۔ گیم دوبارہ شروع کریں۔";
			case mcmat::text::Lang::kMarathi: return "प्लगइन अनुवादित झाले. गेम पुन्हा सुरू करा.";
			case mcmat::text::Lang::kChineseTraditional: return "外掛已翻譯完成。請重新啟動遊戲。";
			case mcmat::text::Lang::kVietnamese: return "Đã dịch xong plugin. Hãy khởi động lại game.";
			case mcmat::text::Lang::kIcelandic: return "Viðbætur þýddar. Endurræstu leikinn.";
			case mcmat::text::Lang::kHindi: return "प्लगइन का अनुवाद हो गया। गेम दोबारा शुरू करें।";
			case mcmat::text::Lang::kBengali: return "প্লাগইন অনুবাদ সম্পন্ন। গেমটি আবার চালু করুন।";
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
			case mcmat::text::Lang::kRussian: return "Ни одному плагину не требовался перевод.";
			case mcmat::text::Lang::kSpanish: return "Ningún plugin necesitaba traducción.";
			case mcmat::text::Lang::kItalian: return "Nessun plugin aveva bisogno di traduzione.";
			case mcmat::text::Lang::kFrench: return "Aucun plugin n'avait besoin de traduction.";
			case mcmat::text::Lang::kGerman: return "Kein Plugin musste übersetzt werden.";
			case mcmat::text::Lang::kJapanese: return "翻訳が必要なプラグインはありませんでした。";
			case mcmat::text::Lang::kKorean: return "번역이 필요한 플러그인이 없습니다.";
			case mcmat::text::Lang::kPolish: return "Zaden plugin nie wymagal tlumaczenia.";  // ASCII: the HUD font has no Polish letters
			case mcmat::text::Lang::kArabic: return "لم يحتج أي إضافة إلى ترجمة.";
			case mcmat::text::Lang::kUrdu: return "کسی پلگ ان کو ترجمے کی ضرورت نہیں تھی۔";
			case mcmat::text::Lang::kMarathi: return "कोणत्याही प्लगइनला अनुवादाची गरज नव्हती.";
			case mcmat::text::Lang::kChineseTraditional: return "沒有外掛需要翻譯。";
			case mcmat::text::Lang::kVietnamese: return "Không có plugin nào cần dịch.";
			case mcmat::text::Lang::kIcelandic: return "Engin viðbót þurfti þýðingu.";
			case mcmat::text::Lang::kHindi: return "किसी भी प्लगइन को अनुवाद की ज़रूरत नहीं थी।";
			case mcmat::text::Lang::kBengali: return "কোনো প্লাগইনের অনুবাদের প্রয়োজন ছিল না।";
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


		// The record a text belongs to: origin plugin, local FormID (low 24 bits) and type.
		std::string DefinerKey(const plugins::Field& a_field)
		{
			return a_field.origin + "|" + a_field.formId.substr(2) + "|" + a_field.type;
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

			// The DSD folders hold one language at a time. After a language switch the files of the other one are dropped,
			// and this language is translated again (each language keeps its own cache and state).
			const bool languageChanged = output::DsdLanguage() != output::UserLanguage();
			if (languageChanged) {
				output::RemoveFilesNotIn({});
				states.clear();
				output::SetDsdLanguage(output::UserLanguage());  // marked now: a crash mid-run leaves no stale state behind
			}

			std::unordered_map<std::string, std::size_t> indexOf;
			for (std::size_t i = 0; i < active.size(); ++i) {
				indexOf[active[i]] = i;
			}
			std::set<std::string> activeSet;
			for (const auto& name : active) {
				activeSet.insert(name);
			}
			// Files of plugins that were uninstalled (their state is gone too): swept from every folder.
			if (!active.empty()) {
				output::RemoveFilesNotIn(activeSet);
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
				if (found != states.end() && found->second.rules == output::kRules && found->second.lang == static_cast<int>(a_lang) && found->second.size == info.size && found->second.mtime == info.mtime) {
					continue;
				}
				todo.push_back(std::move(info));
			}
			if (todo.empty()) {
				output::SaveStates(states);
				spdlog::info("nothing new to translate ({} plugins active)", active.size());
				return;
			}

			// The game uses the last plugin in the load order that defines a record. Only that plugin's text is written:
			// an earlier plugin's text would be applied to the same record on top of it. Read only when there is work.
			std::unordered_map<std::string, std::size_t> lastDefiner;
			for (std::size_t i = 0; i < active.size(); ++i) {
				if (plugins::IsOfficial(active[i])) {
					continue;
				}
				plugins::Info info;
				if (!plugins::ReadInfo(a_dataDir / active[i], info) || info.localized || info.light) {
					continue;
				}
				std::vector<plugins::Field> defined;
				if (!plugins::ReadTexts(info, defined)) {
					continue;
				}
				for (const auto& field : defined) {
					lastDefiner[DefinerKey(field)] = i;
				}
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

				const std::size_t me = indexOf[info.name];
				std::erase_if(fields, [&](const plugins::Field& a_field) {
					const auto found = lastDefiner.find(DefinerKey(a_field));
					return found != lastDefiner.end() && found->second != me;
				});

				auto cache = output::LoadCache(info.name, static_cast<int>(a_lang));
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
					output::SaveCache(info.name, static_cast<int>(a_lang), cache);
				}

				std::vector<output::Entry> entries;
				for (const auto& field : fields) {
					const auto& pt = cache[field.text];
					if (!pt.empty()) {
						entries.push_back({ field.formId, field.type, pt, field.origin });
					}
				}
				// An incomplete plugin keeps the file it already has: a missing model must not erase earlier translations.
				if (!incomplete) {
					if (entries.empty()) {
						output::RemoveEntries(info.name);
					} else if (!output::WriteEntries(info.name, entries)) {
						spdlog::error("cannot write the DSD file for {}", info.name);
						states.erase(info.name);  // not marked done: the plugin is tried again on the next run
						output::SaveStates(states);
						continue;
					}
					wrote = wrote || !entries.empty();
				}
				if (incomplete) {
					states.erase(info.name);  // not marked done: the plugin is looked at again next time
				} else {
					states[info.name] = { info.size, info.mtime, entries.size(), output::kRules, static_cast<int>(a_lang) };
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
			// An exception that leaves this thread ends the whole game process (abort, 0xc0000409): log the reason instead.
				try {
					Run(dataDir, modDir, a_lang);
				} catch (const std::exception& e) {
					spdlog::error("worker: stopped by an exception: {}", e.what());
				} catch (...) {
					spdlog::error("worker: stopped by an unknown exception");
				}
		}).detach();
	}
}

