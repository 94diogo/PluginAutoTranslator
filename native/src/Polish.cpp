#include "Polish.h"

#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "fasttext.h"

namespace mcmat::polish
{
	namespace
	{
		std::unique_ptr<fasttext::FastText> model;
	}

	bool Init(const std::filesystem::path& a_model)
	{
		// The file shipped is exactly this size (SMAT's models/lid/README.md, same file). A truncated
		// copy makes fastText read past the end, so it is refused before loading.
		constexpr std::uintmax_t kSize = 938013;
		std::error_code          ec;
		if (std::filesystem::file_size(a_model, ec) != kSize || ec) {
			return false;
		}
		auto loaded = std::make_unique<fasttext::FastText>();
		try {
			loaded->loadModel(a_model.string());
		} catch (...) {
			return false;
		}
		model = std::move(loaded);
		return true;
	}

	namespace
	{
		// Decodes the UTF-8 code points of a text; false on an invalid lead or continuation byte.
		template <class F>
		bool ForEachCodePoint(std::string_view a_text, F&& a_fn)
		{
			for (std::size_t i = 0; i < a_text.size();) {
				const auto  lead = static_cast<unsigned char>(a_text[i]);
				std::size_t len = lead < 0x80 ? 1 : (lead >> 5) == 0x6 ? 2 : (lead >> 4) == 0xE ? 3 : (lead >> 3) == 0x1E ? 4 : 0;
				if (len == 0 || i + len > a_text.size()) {
					return false;
				}
				char32_t cp = len == 1 ? lead : len == 2 ? (lead & 0x1F) : len == 3 ? (lead & 0x0F) : (lead & 0x07);
				for (std::size_t k = 1; k < len; ++k) {
					const auto cont = static_cast<unsigned char>(a_text[i + k]);
					if ((cont & 0xC0) != 0x80) {
						return false;
					}
					cp = (cp << 6) | (cont & 0x3F);
				}
				a_fn(cp);
				i += len;
			}
			return true;
		}

		// Greek, Cyrillic, kana, CJK, Hangul and fullwidth: a Polish line is Latin-script.
		bool NotLatinScript(char32_t a_cp)
		{
			return (a_cp >= 0x0370 && a_cp <= 0x052F) || (a_cp >= 0x3040 && a_cp <= 0x9FFF) ||
			       (a_cp >= 0xAC00 && a_cp <= 0xD7AF) || (a_cp >= 0xFF00 && a_cp <= 0xFFEF);
		}

		bool PolishLetter(char32_t a_cp)
		{
			constexpr std::u32string_view letters = U"ąćęłńóśźżĄĆĘŁŃÓŚŹŻ";
			return letters.find(a_cp) != std::u32string_view::npos;
		}
	}

	bool IsPolish(std::string_view a_text)
	{
		if (!model || a_text.empty()) {
			return false;
		}
		bool latin = true;
		bool polishLetter = false;
		if (!ForEachCodePoint(a_text, [&](char32_t cp) {
				latin = latin && !NotLatinScript(cp);
				polishLetter = polishLetter || PolishLetter(cp);
			}) || !latin) {
			return false;
		}
		std::string line(a_text);
		for (auto& c : line) {
			if (c == '\n' || c == '\r') {
				c = ' ';
			}
		}
		std::istringstream                                  in(line);
		std::vector<std::pair<fasttext::real, std::string>> predictions;
		try {
			model->predictLine(in, predictions, 1, 0.0f);
		} catch (...) {
			return false;
		}
		if (predictions.empty() || predictions.front().second != "__label__pl") {
			return false;
		}
		// Short Latin strings are sometimes read as Polish with little reason; a Polish letter
		// settles it, otherwise only a confident answer counts (known misses: German and
		// English lines with a Polish name).
		const float confidence = predictions.front().first;
		return confidence >= 0.5f && (polishLetter || confidence >= 0.9f);
	}
}
