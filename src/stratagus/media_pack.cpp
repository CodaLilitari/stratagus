// SPDX-License-Identifier: GPL-2.0-or-later

#include "media_pack.h"

#include <zlib.h>

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace media
{

Pack LocalPack;

static bool EndsWith(std::string_view path, std::string_view suffix)
{
	return path.size() > suffix.size() && path.substr(path.size() - suffix.size()) == suffix;
}

Kind Classify(std::string_view relative)
{
	if (relative.empty() || relative.size() > 1024 || relative.front() == '/'
	    || relative.find_first_of("\\:*?\"<>|") != std::string_view::npos) {
		return Kind::None;
	}
	for (const unsigned char ch : relative) {
		if (ch < 32 || ch == 127) {
			return Kind::None;
		}
	}
	for (auto rest = relative; ; ) {
		const auto split = rest.find('/');
		const auto part = rest.substr(0, split);
		if (part.empty() || part.front() == '.' || part.back() == ' ' || part.back() == '.') {
			return Kind::None;
		}
		if (split == std::string_view::npos) break;
		rest.remove_prefix(split + 1);
	}
	if (relative.substr(0, 9) == "graphics/" && EndsWith(relative, ".png")) {
		return Kind::Textures;
	}
	// Briefing narration lives next to campaign scripts and maps. Only
	// decoded samples in that tree participate in the sound recipe.
	if ((relative.substr(0, 7) == "sounds/" || relative.substr(0, 10) == "campaigns/")
	    && (EndsWith(relative, ".wav") || EndsWith(relative, ".wav.gz"))) {
		return Kind::Sounds;
	}
	if (relative.substr(0, 7) == "videos/" && EndsWith(relative, ".ogv")) {
		return Kind::Movies;
	}
	return Kind::None;
}

std::string Replacement(const std::string &relative)
{
	if (Classify(relative) == Kind::None) {
		throw std::runtime_error("Unsupported media path");
	}
	// Keep distinct recordings distinct, even when both X.wav and X.wav.gz exist.
	return EndsWith(relative, ".wav.gz") ? relative + ".wav" : relative;
}

bool IsLocalFile(const fs::path &root, const fs::path &relative)
{
	if (relative.empty() || relative.has_root_path()) return false;
	fs::path path = root;
	std::error_code ec;
	for (const auto &part : relative) {
		if (part.empty() || part == "." || part == "..") return false;
		path /= part;
		const auto status = fs::symlink_status(path, ec);
		if (ec || fs::is_symlink(status)) return false;
	}
	if (!fs::is_regular_file(path, ec) || ec) return false;
	const auto resolved = fs::canonical(path, ec);
	return !ec && resolved == path;
}

Stamp Measure(const fs::path &file)
{
	std::ifstream in(file, std::ios::binary);
	if (!in) throw std::runtime_error("Cannot read " + file.u8string());
	std::array<unsigned char, 65536> bytes;
	Stamp result;
	while (in.read(reinterpret_cast<char *>(bytes.data()), bytes.size()) || in.gcount()) {
		result.crc = crc32(result.crc, bytes.data(), static_cast<uInt>(in.gcount()));
		result.size += in.gcount();
	}
	if (!in.eof() || !result.size) throw std::runtime_error("Empty or incomplete file " + file.u8string());
	return result;
}

static constexpr char Version[] = "stratagus-local-media-v1";
void WriteManifest(std::ostream &out, const Manifest &files)
{
	out << Version << '\n';
	for (const auto &[key, pair] : files) {
		if (Classify(key) == Kind::None) throw std::runtime_error("Invalid media key");
		out << pair.source.size << '\t' << pair.source.crc << '\t'
		    << pair.output.size << '\t' << pair.output.crc << '\t' << key << '\n';
	}
	if (files.empty() || !out) throw std::runtime_error("Cannot write media index");
}

template <typename T>
static void ReadNumber(std::string_view &line, T &number)
{
	const auto split = line.find('\t');
	if (split == std::string_view::npos) throw std::runtime_error("Missing media field");
	auto stop = line.data() + split;
	const auto res = std::from_chars(line.data(), stop, number);
	if (res.ec != std::errc{} || res.ptr != stop) throw std::runtime_error("Invalid media field");
	line.remove_prefix(split + 1);
}

Manifest ReadManifest(std::istream &in)
{
	Manifest files;
	std::string text;
	if (!std::getline(in, text) || text != Version) throw std::runtime_error("Unsupported media index");
	while (std::getline(in, text)) {
		std::string_view line(text);
		Entry pair;
		ReadNumber(line, pair.source.size);
		ReadNumber(line, pair.source.crc);
		ReadNumber(line, pair.output.size);
		ReadNumber(line, pair.output.crc);
		if (!pair.source.size || !pair.output.size || Classify(line) == Kind::None
		    || !files.emplace(std::string(line), pair).second) {
			throw std::runtime_error("Bad or duplicate media record");
		}
	}
	if (!in.eof() || files.empty()) throw std::runtime_error("Empty or unreadable media index");
	return files;
}

void Pack::open(const fs::path &data, const fs::path &folder)
{
	Pack next;
	next.dataDir = fs::canonical(data);
	next.packDir = fs::canonical(folder);
	if (!IsLocalFile(next.packDir, IndexFile) || fs::file_size(next.packDir / IndexFile) > 16 * 1024 * 1024) {
		throw std::runtime_error("Cannot read local media index");
	}
	std::ifstream in(next.packDir / IndexFile);
	next.files = ReadManifest(in);
	for (const auto &item : next.files) {
		++next.counts[static_cast<unsigned>(Classify(item.first))];
	}
	*this = std::move(next);
}

void Pack::enable(bool textures, bool sounds, bool movies)
{
	active = {textures, sounds, movies};
}

bool Pack::enabled(Kind kind) const
{
	const auto slot = static_cast<unsigned>(kind);
	return slot < active.size() && active[slot] && counts[slot] != 0;
}

fs::path Pack::find(const fs::path &original, Kind kind)
{
	if (!enabled(kind) || original.empty()) return {};
	try {
		const auto relative = fs::absolute(original).lexically_normal().lexically_relative(dataDir);
		const auto key = relative.generic_u8string();
		if (Classify(key) != kind) return {};
		const auto entry = files.find(key);
		if (entry == files.end()) return {};

		const auto [it, fresh] = checked.try_emplace(key);
		if (!fresh) return it->second;
		const auto other = fs::u8path(Replacement(key));
		const auto &pair = entry->second;
		if (IsLocalFile(dataDir, relative) && IsLocalFile(packDir, other)
		    && fs::file_size(original) == pair.source.size && fs::file_size(packDir / other) == pair.output.size
		    && Measure(original) == pair.source && Measure(packDir / other) == pair.output) {
			it->second = packDir / other;
			++hits[static_cast<unsigned>(kind)];
			return it->second;
		}
		std::cerr << "Skipping stale local media for " << key << '\n';
	} catch (const std::exception &error) {
		std::cerr << "Skipping local media: " << error.what() << '\n';
	}
	++skipped;
	return {};
}

} // namespace media
