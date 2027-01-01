// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <map>
#include <string>
#include <string_view>

namespace media
{
namespace fs = std::filesystem;

enum class Kind { Textures, Sounds, Movies, None };
inline constexpr char IndexFile[] = "media-v1.tsv";
inline constexpr const char *Groups[] = {"graphics", "sounds", "videos"};

struct Stamp {
	std::uintmax_t size = 0;
	std::uint32_t crc = 0;
	bool operator==(const Stamp &other) const { return size == other.size && crc == other.crc; }
};

struct Entry {
	Stamp source;
	Stamp output;
};

using Manifest = std::map<std::string, Entry>;
using Counts = std::array<std::size_t, 3>;

Kind Classify(std::string_view relative);
std::string Replacement(const std::string &relative);
Stamp Measure(const fs::path &file);
void WriteManifest(std::ostream &out, const Manifest &files);
Manifest ReadManifest(std::istream &in);

/// Require a regular file under its declared root, with no linked components.
bool IsLocalFile(const fs::path &root, const fs::path &relative);

/// Local, optional art and audio only. Lua, maps and music keep their normal lookup.
class Pack
{
public:
	void open(const fs::path &data, const fs::path &folder);
	void enable(bool textures, bool sounds, bool movies);
	fs::path find(const fs::path &original, Kind kind);
	const Counts &available() const { return counts; }
	const Counts &selected() const { return hits; }
	std::size_t rejected() const { return skipped; }
	bool enabled(Kind kind) const;

private:
	fs::path dataDir;
	fs::path packDir;
	Manifest files;
	Counts counts{};
	Counts hits{};
	std::array<bool, 3> active{};
	std::map<std::string, fs::path> checked;
	std::size_t skipped = 0;
};

extern Pack LocalPack;

} // namespace media
