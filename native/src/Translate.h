#pragma once

#include <string>
#include <vector>

// Plugin texts to Brazilian Portuguese. Worker thread only.
namespace pat::translate
{
	enum class Outcome
	{
		kDone,         // every text went through the engine (some may be left as they are)
		kUnavailable,  // the engine cannot be used: stop for this session
	};

	// One answer per source: the Portuguese text, or empty when the text is left as it is
	// (not English, a code name, a failed check).
	Outcome Run(const std::vector<std::string>& a_sources, std::vector<std::string>& a_out);
}
