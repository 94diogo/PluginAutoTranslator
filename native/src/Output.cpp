#include "PCH.h"

#include "Output.h"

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

	std::unordered_map<std::string, std::string> LoadCache(const std::string& a_plugin)
	{
		std::unordered_map<std::string, std::string> out;
		std::ifstream in(g_userDir / L"cache" / std::filesystem::path(a_plugin + ".r" + std::to_string(kRules) + ".tsv"), std::ios::binary);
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

	void SaveCache(const std::string& a_plugin, const std::unordered_map<std::string, std::string>& a_cache)
	{
		std::string content;
		for (const auto& [source, translation] : a_cache) {
			content += Escape(source) + '\t' + Escape(translation) + '\n';
		}
		WriteAtomic(g_userDir / L"cache" / std::filesystem::path(a_plugin + ".r" + std::to_string(kRules) + ".tsv"), content);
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
				out[name] = s;
			}
		}
		return out;
	}

	void SaveStates(const std::map<std::string, State>& a_states)
	{
		std::string content;
		for (const auto& [name, s] : a_states) {
			content += name + '\t' + std::to_string(s.size) + ' ' + std::to_string(s.mtime) + ' ' + std::to_string(s.entries) + ' ' + std::to_string(s.rules) + '\n';
		}
		WriteAtomic(g_userDir / L"state.tsv", content);
	}

	bool WriteEntries(const std::string& a_plugin, const std::vector<Entry>& a_entries)
	{
		std::string json = "[\n";
		for (std::size_t i = 0; i < a_entries.size(); ++i) {
			const auto& e = a_entries[i];
			json += "  {\n    \"form_id\": " + JsonString(e.formId + "|" + a_plugin) +
			        ",\n    \"type\": " + JsonString(e.type) + ",\n    \"string\": " + JsonString(e.text) + "\n  }";
			json += i + 1 < a_entries.size() ? ",\n" : "\n";
		}
		json += "]\n";
		return WriteAtomic(g_dsdDir / a_plugin / ("PAT_" + a_plugin + ".json"), json);
	}

	void RemoveEntries(const std::string& a_plugin)
	{
		std::error_code ec;
		std::filesystem::remove(g_dsdDir / a_plugin / ("PAT_" + a_plugin + ".json"), ec);
	}
}
