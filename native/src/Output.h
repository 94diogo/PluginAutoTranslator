#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

// Files the translator keeps: the cache of translated texts per plugin, the state of each
// plugin (to skip the ones that did not change), and the Dynamic String Distributor files.
namespace pat::output
{
	// Version of the text rules and the translation settings. A change here makes every plugin
	// translate again (cache and state are per version).
	inline constexpr int kRules = 3;

	struct Entry
	{
		std::string formId;  // "051424BD"
		std::string type;    // "BOOK DESC"
		std::string text;    // Portuguese
	};

	struct State
	{
		std::uintmax_t size = 0;
		std::int64_t   mtime = 0;
		std::size_t    entries = 0;
		int            rules = 0;
	};

	// userDir: Documents\My Games\Skyrim Special Edition\SKSE\PluginAutoTranslator
	// dsdDir:  Data\SKSE\Plugins\DynamicStringDistributor
	void Init(std::filesystem::path a_userDir, std::filesystem::path a_dsdDir);

	[[nodiscard]] std::unordered_map<std::string, std::string> LoadCache(const std::string& a_plugin);
	void                                                       SaveCache(const std::string& a_plugin, const std::unordered_map<std::string, std::string>& a_cache);

	[[nodiscard]] std::map<std::string, State> LoadStates();
	void                                       SaveStates(const std::map<std::string, State>& a_states);

	// Writes Data\SKSE\Plugins\DynamicStringDistributor\<plugin>\PAT_<plugin>.json (atomically).
	bool WriteEntries(const std::string& a_plugin, const std::vector<Entry>& a_entries);
	void RemoveEntries(const std::string& a_plugin);
}
