#include "PCH.h"

#include "Output.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace pat::output
{
	namespace
	{
		std::filesystem::path g_userDir;
		std::filesystem::path g_dsdDir;

		std::string Escape(std::string_view a_text)
		{
			std::string out;
			out.reserve(a_text.size());
			for (const char c : a_text) {
				switch (c) {
				case '\\': out += "\\\\"; break;
				case '\t': out += "\\t"; break;
				case '\n': out += "\\n"; break;
				case '\r': out += "\\r"; break;
				default: out += c;
				}
			}
			return out;
		}

		std::string Unescape(std::string_view a_text)
		{
			std::string out;
			for (std::size_t i = 0; i < a_text.size(); ++i) {
				if (a_text[i] == '\\' && i + 1 < a_text.size()) {
					const char n = a_text[++i];
					out += n == 't' ? '\t' : n == 'n' ? '\n' : n == 'r' ? '\r' : n;
				} else {
					out += a_text[i];
				}
			}
			return out;
		}

		std::string JsonString(std::string_view a_text)
		{
			std::string out = "\"";
			for (const unsigned char c : a_text) {
				switch (c) {
				case '"': out += "\\\""; break;
				case '\\': out += "\\\\"; break;
				case '\n': out += "\\n"; break;
				case '\r': out += "\\r"; break;
				case '\t': out += "\\t"; break;
				default:
					if (c < 0x20) {
						char buf[8];
						std::snprintf(buf, sizeof(buf), "\\u%04x", c);
						out += buf;
					} else {
						out += static_cast<char>(c);  // UTF-8 bytes pass through
					}
				}
			}
			out += '"';
			return out;
		}

		bool WriteAtomic(const std::filesystem::path& a_path, const std::string& a_content)
		{
			std::error_code ec;
			std::filesystem::create_directories(a_path.parent_path(), ec);
			auto tmp = a_path;
			tmp += L".tmp";
			{
				std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
				if (!out) {
					return false;
				}
				out << a_content;
				if (!out) {
					return false;
				}
			}
			return ::MoveFileExW(tmp.c_str(), a_path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
		}
	}

	void Init(std::filesystem::path a_userDir, std::filesystem::path a_dsdDir)
	{
		g_userDir = std::move(a_userDir);
		g_dsdDir = std::move(a_dsdDir);
	}

	std::unordered_map<std::string, std::string> LoadCache(const std::string& a_plugin, int a_lang)
	{
		std::unordered_map<std::string, std::string> out;
		std::ifstream in(g_userDir / L"cache" / std::filesystem::path(a_plugin + ".l" + std::to_string(a_lang) + ".r" + std::to_string(kRules) + ".tsv"), std::ios::binary);
		std::string   line;
		while (std::getline(in, line)) {
			if (!line.empty() && line.back() == '\r') {
				line.pop_back();
			}
			const auto tab = line.find('\t');
			if (tab != std::string::npos) {
				out.emplace(Unescape(line.substr(0, tab)), Unescape(line.substr(tab + 1)));
			}
		}
		return out;
	}

	void SaveCache(const std::string& a_plugin, int a_lang, const std::unordered_map<std::string, std::string>& a_cache)
	{
		std::string content;
		for (const auto& [source, translation] : a_cache) {
			content += Escape(source) + '\t' + Escape(translation) + '\n';
		}
		WriteAtomic(g_userDir / L"cache" / std::filesystem::path(a_plugin + ".l" + std::to_string(a_lang) + ".r" + std::to_string(kRules) + ".tsv"), content);
	}

	std::map<std::string, State> LoadStates()
	{
		std::map<std::string, State> out;
		std::ifstream                in(g_userDir / L"state.tsv", std::ios::binary);
		std::string                  line;
		while (std::getline(in, line)) {
			std::istringstream row(line);
			std::string        name;
			State              s;
			if (std::getline(row, name, '\t') && (row >> s.size >> s.mtime >> s.entries >> s.rules)) {
				if (!(row >> s.lang)) {
					s.lang = -1;  // line written by an older version: translated again once
				}
				out[name] = s;
			}
		}
		return out;
	}

	void SaveStates(const std::map<std::string, State>& a_states)
	{
		std::string content;
		for (const auto& [name, s] : a_states) {
			content += name + '\t' + std::to_string(s.size) + ' ' + std::to_string(s.mtime) + ' ' + std::to_string(s.entries) + ' ' + std::to_string(s.rules) + ' ' + std::to_string(s.lang) + '\n';
		}
		WriteAtomic(g_userDir / L"state.tsv", content);
	}

	// Removes Data\SKSE\Plugins\DynamicStringDistributor\<folder>\PAT_<plugin>.json in every folder, except the ones in a_keep.
	void RemoveStale(const std::string& a_plugin, const std::vector<std::filesystem::path>& a_keep)
	{
		std::error_code ec;
		std::filesystem::directory_iterator it(g_dsdDir, ec);
		if (ec) {
			return;
		}
		for (; it != std::filesystem::directory_iterator(); it.increment(ec)) {
			if (ec) {
				break;
			}
			std::error_code ignored;
			if (!it->is_directory(ignored)) {
				continue;
			}
			const auto path = it->path() / ("PAT_" + a_plugin + ".json");
			if (std::find(a_keep.begin(), a_keep.end(), path) == a_keep.end()) {
				std::filesystem::remove(path, ignored);
			}
		}
	}

	// Removes the PAT_<name>.json files whose plugin is not in the load order.
	void RemoveFilesNotIn(const std::set<std::string>& a_active)
	{
		std::error_code ec;
		std::filesystem::directory_iterator dirs(g_dsdDir, ec);
		if (ec) {
			return;
		}
		for (; dirs != std::filesystem::directory_iterator(); dirs.increment(ec)) {
			if (ec) {
				break;
			}
			std::error_code ignored;
			if (!dirs->is_directory(ignored)) {
				continue;
			}
			std::filesystem::directory_iterator files(dirs->path(), ignored);
			if (ignored) {
				continue;
			}
			for (; files != std::filesystem::directory_iterator(); files.increment(ignored)) {
				if (ignored) {
					break;
				}
				const std::string file = files->path().filename().string();
				if (!file.starts_with("PAT_") || !file.ends_with(".json") || file.size() <= 9) {
					continue;
				}
				const std::string plugin = file.substr(4, file.size() - 9);
				if (!a_active.contains(plugin)) {
					std::error_code removeEc;
					std::filesystem::remove(files->path(), removeEc);
				}
			}
		}
	}

	std::wstring UserLanguage()
	{
		return g_userDir.filename().wstring();
	}

	std::wstring DsdLanguage()
	{
		std::ifstream in(g_userDir.parent_path() / L"dsd-language.txt");
		std::string   line;
		std::getline(in, line);
		return { line.begin(), line.end() };
	}

	void SetDsdLanguage(const std::wstring& a_language)
	{
		std::string text;  // language codes are ASCII
		for (const wchar_t c : a_language) {
			text.push_back(static_cast<char>(c));
		}
		WriteAtomic(g_userDir.parent_path() / L"dsd-language.txt", text);
	}

	bool WriteEntries(const std::string& a_plugin, const std::vector<Entry>& a_entries)
	{
		std::map<std::string, std::vector<const Entry*>> byOrigin;
		for (const auto& e : a_entries) {
			if (!e.origin.empty()) {  // an empty origin would write to the DSD root
				byOrigin[e.origin].push_back(&e);
			}
		}
		std::vector<std::filesystem::path> written;
		bool ok = true;
		for (const auto& [origin, list] : byOrigin) {
			std::string json = "[\n";
			for (std::size_t i = 0; i < list.size(); ++i) {
				const auto& e = *list[i];
				json += "  {\n    \"form_id\": " + JsonString(e.formId + "|" + origin) +
				        ",\n    \"type\": " + JsonString(e.type) + ",\n    \"string\": " + JsonString(e.text) + "\n  }";
				json += i + 1 < list.size() ? ",\n" : "\n";
			}
			json += "]\n";
			const auto path = g_dsdDir / origin / ("PAT_" + a_plugin + ".json");
			if (WriteAtomic(path, json)) {
				written.push_back(path);
			} else {
				ok = false;
			}
		}
		// An override that is gone must not keep its file: removed only after the new files are written.
		if (ok) {
			RemoveStale(a_plugin, written);
		}
		return ok;
	}

	void RemoveEntries(const std::string& a_plugin)
	{
		RemoveStale(a_plugin, {});
	}
}
