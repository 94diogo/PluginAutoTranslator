#pragma once

#include "Text.h"

#include <string>
#include <vector>

// Plugin texts to the player's language (the package's language). Worker thread only.
namespace pat::translate
{
	enum class Outcome
	{
		kDone,         // every text went through the engine (some may be left as they are)
		kUnavailable,  // the engine cannot be used: stop for this session
	};

	// One answer per source: the translated text, or empty when the text is left as it is
	// (a code name, a failed check). a_retry[i] is true when the engine failed for that text
	// (for example its model is not installed): the text must be tried again later, not cached as empty.
	Outcome Run(const std::vector<std::string>& a_sources, std::vector<std::string>& a_out, mcmat::text::Lang a_target, std::vector<bool>& a_retry);
}
