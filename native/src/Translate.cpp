#include "PCH.h"

#include "Translate.h"

#include "Engine.h"
#include "Text.h"

#include <algorithm>
#include <map>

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

		// An answer still in the source's script is an echo, not English.
		bool Echo(const std::string& a_answer)
		{
			const auto e = mcmat::text::Count(a_answer);
			return e.cyrillic + e.kanaOnly + e.cjk + e.hangul > 0;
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

	Outcome Run(const std::vector<std::string>& a_sources, std::vector<std::string>& a_out, mcmat::text::Lang a_target, std::vector<bool>& a_retry)
	{
		a_out.assign(a_sources.size(), std::string{});
		a_retry.assign(a_sources.size(), false);

		// The plugin's texts together say which language it is written in: a short name
		// ("Summon Wolf") is judged with that evidence.
		mcmat::text::Tally context;
		for (const auto& src : a_sources) {
			context += mcmat::text::Count(src);
		}

		// Each text takes one route (a model, or two: source to English, then English to the
		// target), the one PickModel gives its first translatable piece. The same rule as
		// MCM Auto Translator. Pieces that want another route stay as they are.
		struct Item
		{
			std::size_t                     source;
			std::vector<mcmat::text::Piece> pieces;
		};
		std::map<std::string, std::vector<Item>> byRoute;
		for (std::size_t i = 0; i < a_sources.size(); ++i) {
			auto        pieces = SplitLong(mcmat::text::Split(a_sources[i]));
			std::string chosen;
			for (auto& piece : pieces) {
				if (!piece.translate) {
					continue;
				}
				const auto       core = mcmat::text::Trim(piece.text);
				const std::string route = CodeName(core) ? std::string{} : std::string(mcmat::text::PickModel(core, a_target, context));
				if (route.empty() || (!chosen.empty() && route != chosen)) {
					piece.translate = false;
				} else {
					chosen = route;
				}
			}
			if (!chosen.empty()) {
				byRoute[chosen].push_back({ i, std::move(pieces) });
			}
		}

		for (const auto& [route, items] : byRoute) {
			const auto [firstView, secondView] = mcmat::text::SplitRoute(route);
			const std::string first(firstView);
			const std::string second(secondView);
			// The first step's answers are English when it goes to English (ru-en, ja-en...).
			const bool firstIsEnglish = first.ends_with("-en");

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

				// Polish only: words the Polish model turns into the wrong thing are swapped before it reads them.
				if (first == "en-pl") {
					for (auto& input : inputs) {
						input = mcmat::text::PolishSafeEnglish(input);
					}
				}
				std::vector<std::string> answers;
				auto                     state = mcmat::engine::Translate(first, inputs, answers);
				if (state == mcmat::engine::Result::kUnavailable) {
					return Outcome::kUnavailable;
				}
				bool ok = state == mcmat::engine::Result::kOk && answers.size() == inputs.size();

				if (ok && firstIsEnglish) {
					for (auto& answer : answers) {
						if (Echo(answer)) {
							answer.clear();
						}
					}
				}
				// The English answers, kept for the game-term check of Portuguese.
				std::vector<std::string> english;
				if (ok && !second.empty()) {
					english = answers;
					std::vector<std::string> pivot;
					std::vector<std::size_t> at;
					for (std::size_t i = 0; i < answers.size(); ++i) {
						if (!mcmat::text::Trim(answers[i]).empty()) {
							pivot.emplace_back(mcmat::text::Trim(answers[i]));
							at.push_back(i);
						}
					}
					if (second == "en-pl") {
						for (auto& line : pivot) {
							line = mcmat::text::PolishSafeEnglish(line);
						}
					}
					std::vector<std::string> targetAnswers;
					state = mcmat::engine::Translate(second, pivot, targetAnswers);
					if (state == mcmat::engine::Result::kUnavailable) {
						return Outcome::kUnavailable;
					}
					if (state != mcmat::engine::Result::kOk || targetAnswers.size() != pivot.size()) {
						ok = false;
					} else {
						for (auto& answer : answers) {
							answer.clear();
						}
						for (std::size_t k = 0; k < at.size(); ++k) {
							answers[at[k]] = std::move(targetAnswers[k]);
						}
					}
				}

				if (!ok) {
					// Not cached: a missing model or a failed call is tried again on a later run (a missing model fails at once).
					for (std::size_t k = begin; k < end; ++k) {
						a_retry[items[k].source] = true;
					}
				} else {
					std::size_t next = 0;
					for (std::size_t k = begin; k < end; ++k) {
						const auto&       src = a_sources[items[k].source];
						const std::size_t start = next;
						std::string       result = mcmat::text::StripModelNoise(src, Assemble(items[k].pieces, answers, next), a_target);
						if (a_target == mcmat::text::Lang::kPortugueseBR) {
							std::size_t at = start;
							const auto  englishText = english.empty() ? std::string{} : Assemble(items[k].pieces, english, at);
							result = mcmat::text::GameTermsPt(englishText.empty() ? std::string_view(src) : std::string_view(englishText),
								mcmat::text::ToBrazilian(std::move(result)));
						}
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
		}
		return Outcome::kDone;
	}
}
