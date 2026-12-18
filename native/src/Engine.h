#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <vector>

// The translation engine, a separate DLL loaded only when there is work.
// Worker thread only.
namespace mcmat::engine
{
	void Init(std::filesystem::path a_modDir);

	enum class Result
	{
		kOk,
		kUnavailable,  // engine or model missing or given up on: nothing to do this session
		kFailed,       // this call failed; the model is loaded again on the next one
		kMissing,      // the model is not installed or damaged: it stays so until the mod is reinstalled; the texts are not retried
	};

	// Translates a_in with the model in models/<a_model>. a_out is left empty unless kOk.
	Result Translate(std::string_view a_model, std::span<const std::string> a_in, std::vector<std::string>& a_out);

	// Frees the models (the DLL stays loaded).
	void Unload();
}
