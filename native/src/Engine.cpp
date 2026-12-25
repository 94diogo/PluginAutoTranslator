#include "PCH.h"

#include "Engine.h"

#include <unordered_map>
#include <unordered_set>

namespace mcmat::engine
{
	namespace
	{
		struct Model;  // opaque, owned by the engine DLL

		using LoadFn = Model* (*)(const char*, const char*, const char*, const char*, char*, int);
		using TranslateFn = int (*)(Model*, const char* const*, int, char**, char*, int);
		using FreeFn = void (*)(char*);
		using UnloadFn = void (*)(Model*);
		using VersionFn = const char* (*)();

		struct State
		{
			std::filesystem::path                    modDir;
			HMODULE                                  dll = nullptr;
			bool                                     dllFailed = false;
			LoadFn                                   load = nullptr;
			TranslateFn                              translate = nullptr;
			FreeFn                                   free = nullptr;
			UnloadFn                                 unload = nullptr;
			std::unordered_map<std::string, Model*>  models;
			std::unordered_set<std::string>          broken;  // do not retry this session
			std::unordered_map<std::string, int>     failures;  // failed calls in a row, per model
			std::unordered_map<std::string, std::uint64_t> lastUse;  // for the memory cap
			std::uint64_t                            uses = 0;
		};

		State& S()
		{
			static State state;
			return state;
		}

		std::string Utf8(const std::filesystem::path& a_path)
		{
			const auto u8 = a_path.u8string();
			return { reinterpret_cast<const char*>(u8.data()), u8.size() };
		}

		bool LoadDll()
		{
			auto& s = S();
			if (s.dll) {
				return true;
			}
			if (s.dllFailed) {
				return false;
			}
			const auto path = s.modDir / L"mcmat_translator.dll";
			s.dll = ::LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
			if (!s.dll) {
				s.dllFailed = true;
				spdlog::error("engine: cannot load {} (error {})", Utf8(path), ::GetLastError());
				return false;
			}
			s.load = reinterpret_cast<LoadFn>(::GetProcAddress(s.dll, "mcmat_load"));
			s.translate = reinterpret_cast<TranslateFn>(::GetProcAddress(s.dll, "mcmat_translate"));
			s.free = reinterpret_cast<FreeFn>(::GetProcAddress(s.dll, "mcmat_free"));
			s.unload = reinterpret_cast<UnloadFn>(::GetProcAddress(s.dll, "mcmat_unload"));
			const auto version = reinterpret_cast<VersionFn>(::GetProcAddress(s.dll, "mcmat_version"));
			if (!s.load || !s.translate || !s.free || !s.unload) {
				s.dllFailed = true;
				spdlog::error("engine: {} is not the expected library", Utf8(path));
				return false;
			}
			spdlog::info("engine: loaded ({})", version ? version() : "?");
			return true;
		}

		// The exact size of each model this plugin ships with. A damaged or
		// swapped file must never reach the engine.
		std::uintmax_t ExpectedSize(std::string_view a_name)
		{
			static constexpr std::pair<std::string_view, std::uintmax_t> sizes[] = {
				{ "en-pt", 31561787 }, { "en-ru", 42992955 }, { "en-ja", 43849787 },
				{ "en-zh", 43849787 }, { "ru-en", 31561787 }, { "zh-en", 59504955 },
				{ "en-es", 31561787 }, { "en-ko", 59504955 }, { "ko-en", 59504955 },
				{ "en-it", 31561787 }, { "ja-en", 59504955 }, { "es-en", 31561787 }, { "pt-en", 31561787 },
				{ "it-en", 31561787 }, { "en-de", 31561787 }, { "en-fr", 31561787 }, { "fr-en", 31561787 }, { "de-en", 31561787 }, { "en-pl", 31561787 },
			};
			for (const auto& [name, size] : sizes) {
				if (name == a_name) {
					return size;
				}
			}
			return 0;
		}

		Model* GetModel(const std::string& a_name)
		{
			auto& s = S();
			if (const auto it = s.models.find(a_name); it != s.models.end()) {
				return it->second;
			}
			if (s.broken.contains(a_name)) {
				return nullptr;
			}
			const auto      dir = s.modDir / L"models" / a_name;
			const auto      model = dir / L"model.bin";
			const auto      vocabSrc = dir / L"vocab.src.spm";
			const auto      vocabTrg = dir / L"vocab.trg.spm";
			std::error_code ec;
			if (!std::filesystem::exists(model, ec) || !std::filesystem::exists(vocabSrc, ec) || !std::filesystem::exists(vocabTrg, ec)) {
				s.broken.insert(a_name);
				spdlog::warn("engine: model {} is not installed", a_name);
				return nullptr;
			}
			if (const auto size = std::filesystem::file_size(model, ec); ec || size != ExpectedSize(a_name)) {
				s.broken.insert(a_name);
				spdlog::error("engine: model {} is damaged (reinstall the mod)", a_name);
				return nullptr;
			}
			// Two models per route at most are in use at a time: past three loaded,
			// the one unused the longest goes.
			while (s.models.size() >= 3) {
				auto oldest = s.models.begin();
				for (auto it = s.models.begin(); it != s.models.end(); ++it) {
					if (s.lastUse[it->first] < s.lastUse[oldest->first]) {
						oldest = it;
					}
				}
				s.unload(oldest->second);
				spdlog::info("engine: model {} released", oldest->first);
				s.models.erase(oldest);
			}
			const auto modelPath = Utf8(model), srcPath = Utf8(vocabSrc), trgPath = Utf8(vocabTrg);

			char  error[512]{};
			auto* loaded = s.load(modelPath.c_str(), srcPath.c_str(), trgPath.c_str(), nullptr /* no word shortlist: results must not depend on the batch */, error, sizeof(error));
			if (!loaded) {
				s.broken.insert(a_name);
				spdlog::error("engine: model {} failed to load: {}", a_name, error);
				return nullptr;
			}
			spdlog::info("engine: model {} ready", a_name);
			s.models.emplace(a_name, loaded);
			return loaded;
		}
	}

	void Init(std::filesystem::path a_modDir)
	{
		S().modDir = std::move(a_modDir);
	}

	Result Translate(std::string_view a_model, std::span<const std::string> a_in, std::vector<std::string>& a_out)
	{
		a_out.clear();
		if (a_in.empty()) {
			return Result::kOk;
		}
		if (!LoadDll()) {
			return Result::kUnavailable;
		}
		const std::string name(a_model);
		auto*             model = GetModel(name);
		if (!model) {
			// Only this route is missing its model: the texts that need it are left as they
			// are, and the other routes still run (the session is not stopped).
			return Result::kMissing;
		}
		S().lastUse[name] = ++S().uses;

		std::vector<const char*> inputs;
		inputs.reserve(a_in.size());
		for (const auto& text : a_in) {
			inputs.push_back(text.c_str());
		}
		std::vector<char*> outputs(a_in.size(), nullptr);
		char               error[512]{};
		const int          rc = S().translate(model, inputs.data(), static_cast<int>(inputs.size()), outputs.data(), error, sizeof(error));
		if (rc != 0) {
			spdlog::error("engine: {} failed ({}): {}", a_model, rc, error);
			// A model that failed is not used again: it is loaded fresh on the next
			// call. Several failures in a row and it is left alone for the session.
			auto& s = S();
			s.unload(model);
			s.models.erase(name);
			if (++s.failures[name] >= 6) {
				s.broken.insert(name);
				spdlog::error("engine: giving up on {} for this session", a_model);
				return Result::kUnavailable;
			}
			return Result::kFailed;
		}
		S().failures[name] = 0;
		a_out.reserve(outputs.size());
		for (auto* out : outputs) {
			a_out.emplace_back(out ? out : "");
			if (out) {
				S().free(out);
			}
		}
		return Result::kOk;
	}

	void Unload()
	{
		auto& s = S();
		for (auto& [name, model] : s.models) {
			s.unload(model);
		}
		if (!s.models.empty()) {
			spdlog::info("engine: models released");
		}
		s.models.clear();
	}
}
