#include "PCH.h"

#include "Engine.h"
#include "TranslationCore.h"

#include <bcrypt.h>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// The translation engine is the Auto Translation Core (TranslationCore.dll in
// Data\SKSE\Plugins\TranslationCore), API v1. This plugin ships no engine and no models: 1.3 and later
// need the Core file of the language the player uses (docs/PLANO.md, Etapa 2).
namespace mcmat::engine
{
	namespace
	{
		struct State
		{
			std::filesystem::path                     modDir;
			std::filesystem::path                     coreDir;  // Data\SKSE\Plugins\TranslationCore
			HMODULE                                   dll = nullptr;
			bool                                      dllFailed = false;
			const TcApi1*                             api = nullptr;
			std::unordered_map<std::string, TcModel*> models;
			std::unordered_set<std::string>           broken;    // do not retry this session
			std::unordered_map<std::string, int>      failures;  // failed calls in a row, per model
			std::unordered_map<std::string, std::uint64_t> lastUse;  // for the memory cap
			std::uint64_t                             uses = 0;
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

		bool LoadCore()
		{
			auto& s = S();
			if (s.api) {
				return true;
			}
			if (s.dllFailed) {
				return false;
			}
			const auto path = s.coreDir / L"TranslationCore.dll";
			s.dll = ::LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
			if (!s.dll) {
				s.dllFailed = true;
				spdlog::error("engine: cannot load {} (error {}); install the Auto Translation Core file of your language", Utf8(path), ::GetLastError());
				return false;
			}
			using GetApiFn = const TcApi1* (*)(int);
			const auto getApi = reinterpret_cast<GetApiFn>(::GetProcAddress(s.dll, "TC_GetApi"));
			s.api = getApi ? getApi(TC_API_VERSION_1) : nullptr;
			if (!s.api || !s.api->Version || !s.api->GetModel || !s.api->ReleaseModel || !s.api->Translate || !s.api->Free) {
				s.dllFailed = true;
				s.api = nullptr;
				spdlog::error("engine: {} is not the expected library", Utf8(path));
				return false;
			}
			char version[128]{};
			s.api->Version(version, sizeof(version));
			spdlog::info("engine: core loaded ({})", version);
			return true;
		}

		// Hex SHA-256 of a file, or empty on any error.
		std::string Sha256Hex(const std::filesystem::path& a_file)
		{
			BCRYPT_ALG_HANDLE  alg = nullptr;
			BCRYPT_HASH_HANDLE hash = nullptr;
			std::string        out;
			if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) {
				return out;
			}
			DWORD objLen = 0;
			DWORD got = 0;
			if (BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objLen), sizeof(objLen), &got, 0) == 0) {
				std::vector<UCHAR> obj(objLen);
				if (BCryptCreateHash(alg, &hash, obj.data(), objLen, nullptr, 0, 0) == 0) {
					std::ifstream     in(a_file, std::ios::binary);
					std::vector<char> buf(1 << 20);
					bool              ok = static_cast<bool>(in);
					while (ok && in) {
						in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
						const auto n = in.gcount();
						if (n > 0 && BCryptHashData(hash, reinterpret_cast<PUCHAR>(buf.data()), static_cast<ULONG>(n), 0) != 0) {
							ok = false;
						}
					}
					DWORD digestLen = 0;
					if (ok && BCryptGetProperty(alg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&digestLen), sizeof(digestLen), &got, 0) == 0) {
						std::vector<UCHAR> digest(digestLen);
						if (BCryptFinishHash(hash, digest.data(), digestLen, 0) == 0) {
							static constexpr char hex[] = "0123456789abcdef";
							for (const auto b : digest) {
								out.push_back(hex[b >> 4]);
								out.push_back(hex[b & 15]);
							}
						}
					}
					BCryptDestroyHash(hash);
				}
			}
			BCryptCloseAlgorithmProvider(alg, 0);
			return out;
		}

		// The "bytes" and "sha256" of one file in the pair's manifest.json (written by the Core).
		bool ManifestEntry(const std::string& a_json, std::string_view a_file, std::uintmax_t& a_bytes, std::string& a_sha)
		{
			const auto key = "\"" + std::string(a_file) + "\"";
			const auto at = a_json.find(key);
			if (at == std::string::npos) {
				return false;
			}
			const auto end = a_json.find('}', at);
			const auto block = a_json.substr(at, end == std::string::npos ? std::string::npos : end - at);
			const auto b = block.find("\"bytes\"");
			const auto s = block.find("\"sha256\"");
			if (b == std::string::npos || s == std::string::npos) {
				return false;
			}
			const auto colon = block.find(':', b);
			if (colon == std::string::npos) {
				return false;
			}
			a_bytes = std::strtoull(block.c_str() + colon + 1, nullptr, 10);
			const auto q1 = block.find('"', block.find(':', s) + 1);
			const auto q2 = q1 == std::string::npos ? std::string::npos : block.find('"', q1 + 1);
			if (q2 == std::string::npos) {
				return false;
			}
			a_sha = block.substr(q1 + 1, q2 - q1 - 1);
			return a_bytes > 0 && a_sha.size() == 64;
		}

		// Size and SHA-256 of the three files against the pair's manifest.json. A damaged file never reaches the engine.
		bool VerifyModel(const std::filesystem::path& a_dir)
		{
			std::ifstream in(a_dir / L"manifest.json", std::ios::binary);
			if (!in) {
				return false;
			}
			std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
			for (const char* name : { "model.bin", "vocab.src.spm", "vocab.trg.spm" }) {
				std::uintmax_t bytes = 0;
				std::string    sha;
				if (!ManifestEntry(json, name, bytes, sha)) {
					return false;
				}
				const auto file = a_dir / std::filesystem::path(name, std::filesystem::path::format::generic_format);
				std::error_code ec;
				if (std::filesystem::file_size(file, ec) != bytes || ec) {
					return false;
				}
				if (Sha256Hex(file) != sha) {
					return false;
				}
			}
			return true;
		}

		TcModel* GetModel(const std::string& a_name)
		{
			auto& s = S();
			if (const auto it = s.models.find(a_name); it != s.models.end()) {
				return it->second;
			}
			if (s.broken.contains(a_name)) {
				return nullptr;
			}
			const auto      dir = s.coreDir / L"models" / a_name;
			std::error_code ec;
			if (!std::filesystem::exists(dir / L"model.bin", ec) || !std::filesystem::exists(dir / L"vocab.src.spm", ec) || !std::filesystem::exists(dir / L"vocab.trg.spm", ec)) {
				s.broken.insert(a_name);
				spdlog::warn("engine: model {} is not installed in the Auto Translation Core", a_name);
				return nullptr;
			}
			if (!VerifyModel(dir)) {
				s.broken.insert(a_name);
				spdlog::error("engine: model {} is damaged (reinstall the Auto Translation Core file)", a_name);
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
				s.api->ReleaseModel(oldest->second);
				spdlog::info("engine: model {} released", oldest->first);
				s.models.erase(oldest);
			}

			TcModel* loaded = nullptr;
			char     error[512]{};
			const int rc = s.api->GetModel(Utf8(dir).c_str(), &loaded, error, sizeof(error));
			if (rc != 0 || !loaded) {
				s.broken.insert(a_name);
				spdlog::error("engine: model {} failed to load ({}): {}", a_name, rc, error);
				return nullptr;
			}
			spdlog::info("engine: model {} ready", a_name);
			s.models.emplace(a_name, loaded);
			return loaded;
		}
	}

	void Init(std::filesystem::path a_modDir)
	{
		auto& s = S();
		s.modDir = std::move(a_modDir);
		s.coreDir = s.modDir.parent_path() / L"TranslationCore";
	}

	int InstallLanguage(std::filesystem::path a_modDir, std::string& a_code)
	{
		a_code.clear();
		Init(std::move(a_modDir));
		if (!LoadCore()) {
			return -1;
		}
		auto& s = S();
		using GetApiFn = const TcApi1* (*)(int);
		const auto getApi = reinterpret_cast<GetApiFn>(::GetProcAddress(s.dll, "TC_GetApi"));
		const auto* v2 = getApi ? reinterpret_cast<const TcApi2*>(getApi(TC_API_VERSION_2)) : nullptr;
		if (!v2 || !v2->InstallLanguage) {
			return -1;
		}
		char out[64]{};
		char err[256]{};
		const int rc = v2->InstallLanguage(out, sizeof(out), err, sizeof(err));
		if (rc != 0) {
			spdlog::error("engine: InstallLanguage failed ({}): {}", rc, err);
			return rc;
		}
		a_code = out;
		return 0;
	}

	Result Translate(std::string_view a_model, std::span<const std::string> a_in, std::vector<std::string>& a_out)
	{
		a_out.clear();
		if (a_in.empty()) {
			return Result::kOk;
		}
		if (!LoadCore()) {
			return Result::kUnavailable;
		}
		const std::string name(a_model);
		auto*             model = GetModel(name);
		if (!model) {
			// Only this route is missing its model: the texts that need it are left as they
			// are, and the other routes still run (the session is not stopped).
			return Result::kMissing;
		}
		auto& s = S();
		s.lastUse[name] = ++s.uses;

		std::vector<const char*> inputs;
		inputs.reserve(a_in.size());
		for (const auto& text : a_in) {
			inputs.push_back(text.c_str());
		}
		std::vector<char*> outputs(a_in.size(), nullptr);
		char               error[512]{};
		const int          rc = s.api->Translate(model, inputs.data(), static_cast<int>(inputs.size()), outputs.data(), error, sizeof(error));
		if (rc != 0) {
			spdlog::error("engine: {} failed ({}): {}", a_model, rc, error);
			// A model that failed is loaded fresh on the next call. Several failures in a row
			// and it is left alone for the session.
			s.api->ReleaseModel(model);
			s.models.erase(name);
			if (++s.failures[name] >= 6) {
				s.broken.insert(name);
				spdlog::error("engine: giving up on {} for this session", a_model);
				return Result::kUnavailable;
			}
			return Result::kFailed;
		}
		s.failures[name] = 0;
		a_out.reserve(outputs.size());
		for (auto* out : outputs) {
			a_out.emplace_back(out ? out : "");
			if (out) {
				s.api->Free(out);
			}
		}
		return Result::kOk;
	}

	void Unload()
	{
		auto& s = S();
		if (s.api) {
			for (auto& [name, model] : s.models) {
				s.api->ReleaseModel(model);
			}
		}
		if (!s.models.empty()) {
			spdlog::info("engine: models released");
		}
		s.models.clear();
	}
}
