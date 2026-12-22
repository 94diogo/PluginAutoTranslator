#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

// Files the translator keeps: the cache of translated texts per plugin, the state of each
// plugin (to skip the ones that did not change), and the Dynamic String Distributor files.
namespace pat::output
{
	// Version of the text rules and the translation settings. A change here makes every plugin
	// translate again (cache and state are per version).
	inline constexpr int kRules = 4;

	struct Entry
	{
		std::string formId;  // "051424BD" (own) or "00019FEA" (override of Skyrim.esm)
		std::string type;    // "BOOK DESC"
		std::string text;    // Portuguese
		std::string origin;  // plugin that defines the record: names the DSD folder and the "|plugin" of form_id
	};

	struct State
	{
		std::uintmax_t size = 0;
		std::int64_t   mtime = 0;
		std::size_t    entries = 0;
		int            rules = 0;
		int            lang = -1;  // target language the file was translated to (-1: written by an older version)
	};

	// userDir: Documents\My Games\Skyrim Special Edition\SKSE\PluginAutoTranslator
	// dsdDir:  Data\SKSE\Plugins\DynamicStringDistributor
	void Init(std::filesystem::path a_userDir, std::filesystem::path a_dsdDir);

	// The cache is per plugin AND per target language: a text translated to one language is never reused for another.
	[[nodiscard]] std::unordered_map<std::string, std::string> LoadCache(const std::string& a_plugin, int a_lang);
	void                                                       SaveCache(const std::string& a_plugin, int a_lang, const std::unordered_map<std::string, std::string>& a_cache);

	[[nodiscard]] std::map<std::string, State> LoadStates();
	void                                       SaveStates(const std::map<std::string, State>& a_states);

	// Writes Data\SKSE\Plugins\DynamicStringDistributor\<origin>\PAT_<plugin>.json for each origin (atomically),
	// after removing the files this plugin wrote before, in every folder.
	bool WriteEntries(const std::string& a_plugin, const std::vector<Entry>& a_entries);
	void RemoveEntries(const std::string& a_plugin);
	// Removes the PAT files of plugins that are not in the load order (uninstalled ones), in every folder.
	void RemoveFilesNotIn(const std::set<std::string>& a_active);
	// The language of this user folder, and the language the DSD folders were last written for.
	[[nodiscard]] std::wstring UserLanguage();
	[[nodiscard]] std::wstring DsdLanguage();
	void                       SetDsdLanguage(const std::wstring& a_language);
}
