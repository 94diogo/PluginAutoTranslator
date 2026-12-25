#include "PCH.h"

#include "Plugins.h"

#include "Text.h"

#include <zlib.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>

namespace pat::plugins
{
	namespace
	{
		constexpr std::uint32_t kFlagLocalized = 0x00000080;
		constexpr std::uint32_t kFlagLight = 0x00000200;
		constexpr std::uint32_t kFlagCompressed = 0x00040000;

		// Record types whose FULL (name) and DESC (description) are shown in game.
		constexpr std::string_view kTypes[] = {
			"ARMO", "WEAP", "AMMO", "ALCH", "INGR", "MISC", "BOOK", "SCRL", "SLGM", "KEYM",
			"SPEL", "SHOU", "PERK", "ENCH", "MGEF", "NPC_", "QUST", "MESG", "ACTI", "CONT",
			"FLOR", "TREE",
		};

		bool WantedType(std::string_view a_type)
		{
			return std::ranges::find(kTypes, a_type) != std::end(kTypes);
		}

		std::uint16_t U16(const std::uint8_t* a_p) { return static_cast<std::uint16_t>(a_p[0] | (a_p[1] << 8)); }
		std::uint32_t U32(const std::uint8_t* a_p) { return a_p[0] | (a_p[1] << 8) | (a_p[2] << 16) | (static_cast<std::uint32_t>(a_p[3]) << 24); }

		std::string Tag(const std::uint8_t* a_p) { return { reinterpret_cast<const char*>(a_p), 4 }; }

		std::string ReadFile(const std::filesystem::path& a_path, std::error_code& a_ec, std::uintmax_t& a_size)
		{
			a_size = std::filesystem::file_size(a_path, a_ec);
			if (a_ec) {
				return {};
			}
			std::ifstream in(a_path, std::ios::binary);
			if (!in) {
				a_ec = std::make_error_code(std::errc::no_such_file_or_directory);
				return {};
			}
			std::string data;
			data.resize(static_cast<std::size_t>(a_size));
			in.read(data.data(), static_cast<std::streamsize>(data.size()));
			if (!in) {
				a_ec = std::make_error_code(std::errc::io_error);
			}
			return data;
		}

		// Text as the plugin stores it: UTF-8 or Windows-1252, zero-terminated.
		std::string DecodeText(const std::uint8_t* a_p, std::size_t a_n)
		{
			while (a_n > 0 && a_p[a_n - 1] == 0) {
				--a_n;
			}
			std::string raw(reinterpret_cast<const char*>(a_p), a_n);
			if (mcmat::text::ValidUtf8(raw)) {
				return raw;
			}
			const int wide = ::MultiByteToWideChar(1252, 0, raw.data(), static_cast<int>(raw.size()), nullptr, 0);
			std::wstring w(static_cast<std::size_t>(std::max(wide, 0)), L'\0');
			if (wide > 0) {
				::MultiByteToWideChar(1252, 0, raw.data(), static_cast<int>(raw.size()), w.data(), wide);
			}
			return mcmat::text::Narrow(w);
		}

		bool Inflate(const std::uint8_t* a_src, std::size_t a_srcSize, std::uint32_t a_outSize, std::string& a_out)
		{
			a_out.resize(a_outSize);
			uLongf outLen = a_outSize;
			if (uncompress(reinterpret_cast<Bytef*>(a_out.data()), &outLen, a_src, static_cast<uLong>(a_srcSize)) != Z_OK) {
				return false;
			}
			a_out.resize(outLen);
			return true;
		}

		struct Walker
		{
			const std::uint8_t*  data = nullptr;
			std::size_t          size = 0;
			std::uint32_t        ownIndex = 0;
			std::vector<Field>*  out = nullptr;
			std::string          ownName;                          // this plugin's file name
			const std::vector<std::string>* masters = nullptr;     // its master list: index = FormID high byte
			bool                 ok = true;
			int                  depth = 0;

			void Records(std::size_t a_begin, std::size_t a_end)
			{
				std::size_t at = a_begin;
				while (ok && at + 24 <= a_end) {
					const std::string type = Tag(data + at);
					const std::uint32_t dataSize = U32(data + at + 4);
					if (type == "GRUP") {
						const std::size_t next = at + dataSize;
						if (dataSize < 24 || next > a_end || ++depth > 32) {
							ok = false;
							return;
						}
						Records(at + 24, next);
						--depth;
						at = next;
						continue;
					}
					const std::size_t next = at + 24 + dataSize;
					if (next > a_end) {
						ok = false;
						return;
					}
					if (WantedType(type)) {
						Record(type, at, dataSize);
					}
					at = next;
				}
			}

			void Record(const std::string& a_type, std::size_t a_at, std::uint32_t a_dataSize)
			{
				const std::uint32_t flags = U32(data + a_at + 8);
				const std::uint32_t formId = U32(data + a_at + 12);
				// The high byte is the index of the plugin that defines the record: this one, or a master it overrides.
				// An override is keyed by the master, as DSD expects ("00019FEA|Skyrim.esm"), with the master's local id.
				const std::uint32_t index = formId >> 24;
				std::string         origin = ownName;
				std::uint32_t       localId = formId;
				if (index != ownIndex) {
					if (index >= ownIndex || !masters || index >= masters->size()) {
						return;  // not a record of this plugin or of one of its masters
					}
					origin = (*masters)[index];
					if (origin.empty()) {
						return;  // an empty master name would give a key with no plugin
					}
					localId = formId & 0x00FFFFFFu;
				}
				const std::uint8_t* body = data + a_at + 24;
				std::string         inflated;
				if (flags & kFlagCompressed) {
					if (a_dataSize < 4 || !Inflate(body + 4, a_dataSize - 4, U32(body), inflated)) {
						return;  // a broken record is skipped, not the plugin
					}
					body = reinterpret_cast<const std::uint8_t*>(inflated.data());
				}
				const std::size_t n = (flags & kFlagCompressed) ? inflated.size() : a_dataSize;
				std::size_t       p = 0;
				std::size_t       overrideSize = 0;
				char              hex[9];
				std::snprintf(hex, sizeof(hex), "%08X", localId);
				while (p + 6 <= n) {
					const std::string sub = Tag(body + p);
					std::size_t       len = U16(body + p + 4);
					std::size_t       head = 6;
					if (sub == "XXXX" && len == 4 && p + 10 <= n) {
						overrideSize = U32(body + p + 6);
						p += 10;
						continue;
					}
					if (overrideSize) {
						len = overrideSize;
						overrideSize = 0;
					}
					if (p + head + len > n) {
						return;
					}
					if (sub == "FULL" || sub == "DESC") {
						const std::string text = DecodeText(body + p + head, len);
						if (!text.empty()) {
							out->push_back({ hex, origin, a_type + " " + sub, text });
						}
					}
					p += head + len;
				}
			}
		};

		// Plugin's own index (its number of masters) from the header.
		bool ParseHeader(const std::uint8_t* a_data, std::size_t a_size, Info& a_out)
		{
			if (a_size < 24 || Tag(a_data) != "TES4") {
				return false;
			}
			const std::uint32_t dataSize = U32(a_data + 4);
			const std::uint32_t flags = U32(a_data + 8);
			a_out.localized = (flags & kFlagLocalized) != 0;
			a_out.light = (flags & kFlagLight) != 0;
			const std::size_t end = std::min<std::size_t>(a_size, 24 + dataSize);
			std::size_t       p = 24;
			std::size_t       extended = 0;  // real size of the next subrecord, from a preceding XXXX
			while (p + 6 <= end) {
				const std::string sub = Tag(a_data + p);
				// A subrecord longer than 65535 bytes (the header's ONAM list of the Unofficial Patch, for one)
				// is preceded by an XXXX subrecord that holds its real size.
				if (sub == "XXXX" && U16(a_data + p + 4) == 4 && p + 10 <= end) {
					extended = U32(a_data + p + 6);
					p += 10;
					continue;
				}
				const std::size_t len = extended != 0 ? extended : U16(a_data + p + 4);
				extended = 0;
				if (p + 6 + len > end) {
					return false;
				}
				if (sub == "MAST") {
					std::string m(reinterpret_cast<const char*>(a_data + p + 6), len);
					while (!m.empty() && m.back() == '\0') {
						m.pop_back();
					}
					a_out.masters.push_back(std::move(m));
				}
				p += 6 + len;
			}
			return true;
		}
	}

	std::vector<std::string> ActivePlugins(const std::filesystem::path& a_pluginsTxt)
	{
		std::vector<std::string> out;
		std::ifstream            in(a_pluginsTxt);
		std::string              line;
		while (std::getline(in, line)) {
			while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
				line.pop_back();
			}
			if (line.size() > 1 && line[0] == '*') {
				out.push_back(line.substr(1));
			}
		}
		return out;
	}

	bool ReadInfo(const std::filesystem::path& a_path, Info& a_out)
	{
		std::error_code ec;
		const auto      size = std::filesystem::file_size(a_path, ec);
		if (ec) {
			return false;
		}
		std::ifstream in(a_path, std::ios::binary);
		std::vector<std::uint8_t> head(static_cast<std::size_t>(std::min<std::uintmax_t>(size, 1u << 20)));
		in.read(reinterpret_cast<char*>(head.data()), static_cast<std::streamsize>(head.size()));
		if (!in && !in.eof()) {
			return false;
		}
		a_out.path = a_path;
		a_out.name = a_path.filename().string();
		a_out.size = size;
		a_out.mtime = std::filesystem::last_write_time(a_path, ec).time_since_epoch().count();
		a_out.masters.clear();
		return ParseHeader(head.data(), head.size(), a_out);
	}

	bool ReadTexts(const Info& a_info, std::vector<Field>& a_out)
	{
		std::error_code ec;
		std::uintmax_t  size = 0;
		const auto      file = ReadFile(a_info.path, ec, size);
		if (ec) {
			return false;
		}
		Info header;
		if (!ParseHeader(reinterpret_cast<const std::uint8_t*>(file.data()), file.size(), header)) {
			return false;
		}
		const std::uint32_t ownIndex = static_cast<std::uint32_t>(header.masters.size());
		const std::uint32_t tesSize = U32(reinterpret_cast<const std::uint8_t*>(file.data()) + 4);

		Walker w;
		w.data = reinterpret_cast<const std::uint8_t*>(file.data());
		w.size = file.size();
		w.ownIndex = ownIndex;
		w.ownName = a_info.name;
		w.masters = &header.masters;
		w.out = &a_out;
		// The TES4 record first, then the groups and records after it.
		w.Records(24 + tesSize, file.size());
		return w.ok;
	}

	bool IsOfficial(std::string_view a_name)
	{
		static const std::set<std::string, std::less<>> official = {
			"skyrim.esm", "update.esm", "dawnguard.esm", "hearthfires.esm", "dragonborn.esm",
		};
		std::string lower = mcmat::text::LowerAscii(a_name);
		if (official.contains(lower)) {
			return true;
		}
		// Creation Club files shipped with the game: ccXXXSSE###-Name.esl / .esm (e.g. ccBGSSSE001-Fish.esm).
		// The pattern is checked strictly, so a user plugin that only starts with "cc" is still read.
		const auto digit = [&](std::size_t a_i) { return lower[a_i] >= '0' && lower[a_i] <= '9'; };
		return lower.size() > 12 && lower.starts_with("cc") && lower.substr(5, 3) == "sse" && digit(8) && digit(9) &&
		       digit(10) && lower[11] == '-' && (lower.ends_with(".esl") || lower.ends_with(".esm"));
	}
}
