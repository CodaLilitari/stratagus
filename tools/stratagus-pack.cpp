// SPDX-License-Identifier: GPL-2.0-or-later

#include "media_recipe.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
namespace fs = std::filesystem;
using namespace media;

struct Settings {
	fs::path data, output, recipe, ffmpeg;
	std::array<bool, 3> groups{};
	bool verify = false;
};

static void Usage()
{
	std::cout << "stratagus-pack --data DIR --output NEW-DIR --recipe FILE [--ffmpeg FILE]\n"
	             "               [--textures] [--sounds] [--movies]\n"
	             "stratagus-pack --data DIR --output PACK-DIR --verify\n"
	             "Build locally from extracted game data. All recipe groups are enabled by default.\n"
	             "Only movies need a local FFmpeg executable with libtheora.\n";
}

static Settings Parse(int argc, char **argv)
{
	Settings s;
	for (int i = 1; i < argc; ++i) {
		std::string_view arg = argv[i];
		if (arg == "--textures") s.groups[0] = true;
		else if (arg == "--sounds") s.groups[1] = true;
		else if (arg == "--movies") s.groups[2] = true;
		else if (arg == "--verify") s.verify = true;
		else if (arg == "--data" || arg == "--output" || arg == "--recipe" || arg == "--ffmpeg") {
			if (++i == argc || !*argv[i]) throw std::runtime_error("Missing path for " + std::string(arg));
			const auto path = fs::u8path(argv[i]);
			if (arg == "--data") s.data = path;
			if (arg == "--output") s.output = path;
			if (arg == "--recipe") s.recipe = path;
			if (arg == "--ffmpeg") s.ffmpeg = path;
		} else {
			throw std::runtime_error("Unknown option " + std::string(arg));
		}
	}
	if (s.data.empty() || s.output.empty() || (!s.verify && s.recipe.empty())) {
		throw std::runtime_error("Missing required path");
	}
	s.data = fs::canonical(s.data);
	if (!fs::is_directory(s.data)) throw std::runtime_error("Invalid game data directory");
	if (!s.verify && fs::exists(fs::symlink_status(s.output))) {
		throw std::runtime_error("The pack destination already exists. Choose a new directory or use --verify.");
	}
	s.output = fs::weakly_canonical(fs::absolute(s.output)).lexically_normal();
	const auto tail = s.output.lexically_relative(s.data);
	if (!tail.empty() && *tail.begin() != "..") throw std::runtime_error("Place the pack outside game data");
	const bool selected = std::any_of(s.groups.begin(), s.groups.end(), [](bool value) { return value; });
	if (s.verify && (selected || !s.recipe.empty() || !s.ffmpeg.empty())) {
		throw std::runtime_error("Verification always checks the complete pack. Use --data and --output only.");
	}
	if (!selected) s.groups.fill(true);
	return s;
}

static void ReadRecipe(const fs::path &file)
{
	std::ifstream in(file);
	if (!in) throw std::runtime_error("Cannot open the recipe");
	const std::map<std::string, std::string> supported = {
		{"version", "1"}, {"textures", "scale2x-indexed"}, {"sounds", "sinc-48000-s16"}, {"movies", "lanczos2x-theora"}
	};
	std::map<std::string, std::string> fields;
	std::string line;
	while (std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
		if (line.empty() || line[0] == '#') continue;
		auto sep = line.find('=');
		if (sep == std::string::npos || !fields.emplace(line.substr(0, sep), line.substr(sep + 1)).second) {
			throw std::runtime_error("Bad or duplicate recipe field");
		}
	}
	if (!in.eof() || fields != supported) throw std::runtime_error("Unknown or incomplete local media recipe");
}

static void Summary(const Counts &counts)
{
	std::cout << counts[0] << " images, " << counts[1] << " sound effects and voices, "
	          << counts[2] << " movies\n";
}

static void Verify(const fs::path &data, const fs::path &folder)
{
	Pack pack;
	pack.open(data, folder);
	pack.enable(true, true, true);
	std::ifstream index(folder / IndexFile);
	for (const auto &item : ReadManifest(index)) {
		if (pack.find(data / fs::u8path(item.first), Classify(item.first)).empty()) {
			throw std::runtime_error("Mismatched or missing file for " + item.first);
		}
	}
	if (pack.available() != pack.selected()) throw std::runtime_error("Incomplete media pack");
	std::cout << "Verified ";
	Summary(pack.selected());
}

static void Build(const Settings &s)
{
	ReadRecipe(s.recipe);
	Manifest files;
	Counts total{};
	const std::pair<const char *, Kind> sources[] = {
		{"graphics", Kind::Textures}, {"sounds", Kind::Sounds}, {"campaigns", Kind::Sounds}, {"videos", Kind::Movies}
	};
	for (const auto &[folder, kind] : sources) {
		const auto i = static_cast<unsigned>(kind);
		const auto root = s.data / folder;
		if (!s.groups[i] || !fs::exists(root)) continue;
		if (fs::is_symlink(root) || fs::canonical(root) != root) {
			throw std::runtime_error("Choose an extracted data directory without links");
		}
		for (const auto &item : fs::recursive_directory_iterator(root)) {
			if (item.is_symlink()) throw std::runtime_error("Linked input in " + root.u8string());
			if (!item.is_regular_file()) continue;
			const auto rel = item.path().lexically_relative(s.data);
			const auto key = rel.generic_u8string();
			if (Classify(key) != kind) continue;
			if (!IsLocalFile(s.data, rel)) throw std::runtime_error("Not a local source " + key);
			files.emplace(key, Entry{Measure(item.path()), {}});
			++total[i];
		}
	}
	if (files.empty()) throw std::runtime_error("No matching extracted assets");
	std::cout << "Selected ";
	Summary(total);
	fs::path ffmpeg;
	if (total[2]) {
		if (s.ffmpeg.empty() || !fs::is_regular_file(s.ffmpeg)) {
			throw std::runtime_error("Supply --ffmpeg FILE or select only --textures --sounds");
		}
		ffmpeg = fs::canonical(s.ffmpeg);
	}

	const auto suffix = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
	auto staging = s.output;
	staging += ".building-" + suffix;
	fs::create_directories(staging.parent_path());
	if (!fs::create_directory(staging)) throw std::runtime_error("Cannot create staging directory");
	std::cout << "Building " << staging.u8string() << std::endl;
	Counts done{};
	for (auto &[key, entry] : files) {
		const auto kind = Classify(key);
		const auto src = s.data / fs::u8path(key);
		const auto dst = staging / fs::u8path(Replacement(key));
		fs::create_directories(dst.parent_path());
		if (fs::exists(fs::symlink_status(dst))) throw std::runtime_error("Duplicate output for " + key);
		const auto n = static_cast<unsigned>(kind);
		if (done[n]++ % 100 == 0 || kind == Kind::Movies) {
			std::cout << Groups[n] << " " << done[n] << "/" << total[n] << " " << key << std::endl;
		}
		try {
			switch (kind) {
				case Kind::Textures: DoubleImage(src, dst); break;
				case Kind::Sounds: ConvertSample(src, dst); break;
				case Kind::Movies: DoubleVideo(src, dst, ffmpeg); break;
				default: throw std::runtime_error("Unknown media type");
			}
			entry.output = Measure(dst);
		} catch (const std::exception &err) {
			throw std::runtime_error(key + ": " + err.what());
		}
	}
	std::ofstream stream(staging / IndexFile, std::ios::binary);
	WriteManifest(stream, files);
	stream.close();
	if (!stream) throw std::runtime_error("Cannot finalize the index");
	Verify(s.data, staging);
	if (fs::exists(fs::symlink_status(s.output))) throw std::runtime_error("Output already exists");
	fs::rename(staging, s.output);
	std::cout << "Installed " << s.output.u8string() << std::endl;
}
} // namespace

int main(int argc, char **argv)
{
	if (argc == 1 || (argc == 2 && std::string_view(argv[1]) == "--help")) {
		Usage();
		return argc == 1 ? 1 : 0;
	}
	try {
		const auto settings = Parse(argc, argv);
		if (settings.verify) {
			Verify(settings.data, settings.output);
		} else {
			Build(settings);
		}
		return 0;
	} catch (const std::exception &error) {
		std::cerr << "stratagus-pack: " << error.what() << '\n';
		return 1;
	}
}
