#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// Reads plugin files (ESP/ESM) straight from disk: no game access, any thread.
namespace pat::plugins
{
	struct Info
	{
		std::string           name;      // "3DNPC.esp"
		std::filesystem::path path;
		std::uintmax_t        size = 0;
		std::int64_t          mtime = 0; // last write, 100 ns ticks
		std::vector<std::string> masters;
		bool                  localized = false;  // text kept in string tables: not read in this version
		bool                  light = false;      // ESL: FormIDs are compact, not read in this version
	};

	// One translatable text of a record the plugin defines or overrides.
	struct Field
	{
		std::string formId;  // 8 hex digits as the DSD key needs them: "051424BD" (own record) or "00019FEA" (override)
		std::string origin;  // plugin that defines the record: the plugin itself, or the master it overrides (Skyrim.esm)
		std::string type;    // "BOOK DESC", "ARMO FULL", ...
		std::string text;    // UTF-8
	};

	// Plugin names of the load order file that are enabled, in load order.
	[[nodiscard]] std::vector<std::string> ActivePlugins(const std::filesystem::path& a_pluginsTxt);

	// Header only: size, time, masters, flags.
	[[nodiscard]] bool ReadInfo(const std::filesystem::path& a_path, Info& a_out);

	// Every FULL/DESC text of the records the plugin defines or overrides (an override has its master as origin).
	// Returns false when the file cannot be read or is malformed.
	[[nodiscard]] bool ReadTexts(const Info& a_info, std::vector<Field>& a_out);

	// Plugins Skyrim ships with, and Creation Club files: their text is already translated
	// by the game's own language files.
	[[nodiscard]] bool IsOfficial(std::string_view a_name);
}
