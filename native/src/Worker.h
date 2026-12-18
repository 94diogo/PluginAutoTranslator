#pragma once

#include <filesystem>

// Background work: reads the active plugins, translates their texts and writes the DSD files.
namespace pat::worker
{
	// a_dataDir: Data folder; a_userDir: Documents\...\SKSE\PluginAutoTranslator; a_modDir: Data\SKSE\Plugins\PluginAutoTranslator
	void Start(std::filesystem::path a_dataDir, std::filesystem::path a_userDir, std::filesystem::path a_modDir);
}
