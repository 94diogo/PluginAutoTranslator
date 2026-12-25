#pragma once

#include <filesystem>
#include <string_view>

// Recognizes Polish text with fastText (lid.176.ftz, shipped in the mod's models folder).
// It only blocks: Polish text is never translated, because there is no Polish-to-English
// model (Polish is only a target language). Without the model, IsPolish is always false.
namespace mcmat::polish
{
	// Loads the model once, before the worker starts. A file of the wrong size is refused.
	bool Init(const std::filesystem::path& a_model);

	[[nodiscard]] bool IsPolish(std::string_view a_text);
}
