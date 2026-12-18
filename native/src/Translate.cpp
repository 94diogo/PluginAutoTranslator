#include "PCH.h"

#include "Translate.h"

#include "Engine.h"
#include "Text.h"

#include <algorithm>

namespace pat::translate
{
	namespace
	{
		constexpr std::size_t kBatchTexts = 48;
		constexpr std::size_t kBatchChars = 6000;
		constexpr std::size_t kMaxPiece = 1200;

		// Code names such as "AtronachStormFX" or "ndSpell_01": the model turns them into noise.
		bool CodeName(std::string_view a_text)
		{
			const auto t = mcmat::text::Trim(a_text);
			if (t.find(' ') != std::string_view::npos) {
				return false;
			}
			if (t.find('_') != std::string_view::npos) {
				return true;
			}
			for (std::size_t i = 1; i < t.size(); ++i) {
				if (t[i] >= 'A' && t[i] <= 'Z') {
					return true;  // a capital inside a single word
				}
			}
			return false;
		}

		// A piece longer than the model takes at once is cut at sentence ends (or at a space).
		std::vector<mcmat::text::Piece> SplitLong(std::vector<mcmat::text::Piece> a_pieces)
		{
			std::vector<mcmat::text::Piece> out;
			for (auto& piece : a_pieces) {
				if (!piece.translate || piece.text.size() <= kMaxPiece) {
					out.push_back(std::move(piece));
					continue;
				}
				std::string rest = piece.text;
				while (rest.size() > kMaxPiece) {
					std::size_t cut = rest.rfind(". ", kMaxPiece);
					if (cut == std::string::npos || cut < kMaxPiece / 2) {
						cut = rest.rfind(' ', kMaxPiece);
					}
					if (cut == std::string::npos || cut == 0) {
						cut = kMaxPiece;
					} else if (rest[cut] == '.') {
						cut += 1;
					}
					out.push_back({ rest.substr(0, cut), true });
					rest.erase(0, cut);
				}
				out.push_back({ rest, true });
			}
			return out;
		}

		// The engine's answer for each piece, put back between the tags and breaks of the source.
		std::string Assemble(const std::vector<mcmat::text::Piece>& a_pieces, const std::vector<std::string>& a_answers, std::size_t& a_next)
		{
			std::string out;
			bool        failed = false;
			for (const auto& piece : a_pieces) {
				if (!piece.translate) {
					out += piece.text;
					continue;
				}
				const std::string_view core = mcmat::text::Trim(piece.text);
				const auto             start = static_cast<std::size_t>(core.data() - piece.text.data());
				const auto&            answer = a_answers[a_next++];
				if (mcmat::text::Trim(answer).empty()) {
					failed = true;
					continue;
				}
				out.append(piece.text, 0, start);
				out += mcmat::text::Trim(answer);
				out.append(piece.text, start + core.size(), std::string::npos);
			}
			return failed ? std::string{} : out;
		}
	}

	Outcome Run(const std::vector<std::string>& a_sources, std::vector<std::string>& a_out)
	{
		a_out.assign(a_sources.size(), std::string{});

		// The plugin's texts together say which language it is written in: a short name
		// ("Summon Wolf") is judged with that evidence.
		mcmat::text::Tally context;
		for (const auto& src : a_sources) {
			context += mcmat::text::Count(src);
		}

		// Only the pieces the English model should take (same rule as MCM Auto Translator).
		struct Item
		{
			std::size_t                     source;
			std::vector<mcmat::text::Piece> pieces;
		};
		std::vector<Item> items;
		for (std::size_t i = 0; i < a_sources.size(); ++i) {
			auto pieces = SplitLong(mcmat::text::Split(a_sources[i]));
			bool any = false;
			for (auto& piece : pieces) {
				if (!piece.translate) {
					continue;
				}
				const auto core = mcmat::text::Trim(piece.text);
				if (CodeName(core) || mcmat::text::PickModel(core, mcmat::text::Lang::kPortugueseBR, context) != "en-pt") {
					piece.translate = false;
				} else {
					any = true;
				}
			}
			if (any) {
				items.push_back({ i, std::move(pieces) });
			}
		}

		std::size_t begin = 0;
		while (begin < items.size()) {
			std::size_t              end = begin, chars = 0;
			std::vector<std::string> inputs;
			while (end < items.size() && end - begin < kBatchTexts && chars < kBatchChars) {
				for (const auto& piece : items[end].pieces) {
					if (piece.translate) {
						inputs.emplace_back(mcmat::text::Trim(piece.text));
						chars += piece.text.size();
					}
				}
				++end;
			}

			std::vector<std::string> answers;
			const auto               state = mcmat::engine::Translate("en-pt", inputs, answers);
			if (state == mcmat::engine::Result::kUnavailable) {
				return Outcome::kUnavailable;
			}
			const bool ok = state == mcmat::engine::Result::kOk && answers.size() == inputs.size();
			if (ok) {
				std::size_t next = 0;
				for (std::size_t k = begin; k < end; ++k) {
					const auto& src = a_sources[items[k].source];
					std::string result = mcmat::text::StripModelNoise(src, Assemble(items[k].pieces, answers, next), mcmat::text::Lang::kPortugueseBR);
					result = mcmat::text::ToBrazilian(std::move(result));
					const bool sane = !result.empty() && mcmat::text::ValidUtf8(result) &&
					                  result.size() <= src.size() * 4 + 40 && mcmat::text::TokensKept(src, result) &&
					                  !(result.size() > src.size() && result.starts_with(src));
					if (sane) {
						a_out[items[k].source] = std::move(result);
					}
				}
			}
			begin = end;
		}
		return Outcome::kDone;
	}
}
