// SPDX-License-Identifier: GPL-2.0-or-later

#include <doctest.h>

#include "media_pack.h"
#include "media_recipe.h"

#include <algorithm>
#include <cmath>
#include <sstream>

TEST_CASE("Pack keys refer only to game art, samples and movies")
{
	using namespace media;
	CHECK(Classify("graphics/icons/sword.png") == Kind::Textures);
	CHECK(Classify("sounds/ui/click.wav.gz") == Kind::Sounds);
	CHECK(Classify("sounds/story.wav") == Kind::Sounds);
	CHECK(Classify("campaigns/human/level01h-intro1.wav") == Kind::Sounds);
	CHECK(Classify("campaigns/custom/part-1/intro.wav.gz") == Kind::Sounds);
	CHECK(Classify("campaigns/story.sms") == Kind::None);
	CHECK(Classify("campaigns/human/script.lua") == Kind::None);
	CHECK(Classify("campaigns/human/intro.png") == Kind::None);
	CHECK(Classify("videos/intro.ogv") == Kind::Movies);
	CHECK(Replacement("sounds/ui/click.wav.gz") == "sounds/ui/click.wav.gz.wav");
	CHECK(Replacement("graphics/icons/sword.png") == "graphics/icons/sword.png");
	for (auto s : {"music/briefing.wav", "scripts/start.lua", "other.mp4", "../graphics/cursor.png",
	               "graphics/../patch.png", "graphics/c:\\ui.png", "graphics//title.png", "graphics/.hidden/a.png",
	               "/sounds/intro.wav", "sounds/..\\intro.wav", "sounds/missing.wav\t", "videos/cut.ogv/../a.ogv"}) {
		CHECK(Classify(s) == Kind::None);
	}
}

TEST_CASE("Pack manifest round trips, rejects duplicate keys and trailing fields")
{
	using namespace media;
	Manifest files;
	files.emplace("graphics/Frost tiles.png", Entry{{409, 122}, {832, 233}});
	files.emplace("videos/intro.ogv", Entry{{12004, 234}, {25499, 435}});
	std::stringstream stream;
	WriteManifest(stream, files);
	const auto saved = ReadManifest(stream);
	REQUIRE(saved.size() == 2);
	CHECK(saved.at("graphics/Frost tiles.png").source.size == 409);
	CHECK(saved.at("videos/intro.ogv").output.crc == 435);
	for (const auto &text : {std::string(""), std::string("old-version\n"), stream.str() + "bad\n",
	                         stream.str() + stream.str().substr(stream.str().find('\n') + 1)}) {
		std::istringstream bad(text);
		CHECK_THROWS(ReadManifest(bad));
	}
}

TEST_CASE("Edge doubling keeps indices and does not join opposite colors")
{
	using media::Scale2x;
	const std::vector<std::uint8_t> pixels{0, 5, 0,
	                                       5, 2, 3,
	                                       0, 4, 0};
	auto up = Scale2x(pixels, 3, 3);
	REQUIRE(up.size() == 36);
	CHECK(up[14] == 5);
	CHECK(up[15] == 2);
	CHECK(up[20] == 2);
	CHECK(up[21] == 2);
	CHECK(up[0] == 0);
	CHECK(up.back() == 0);
	CHECK(std::all_of(up.begin(), up.end(), [&](auto p) {
		return std::find(pixels.begin(), pixels.end(), p) != pixels.end();
	}));
	CHECK_THROWS(Scale2x(pixels, 3, 2));
	CHECK_THROWS(Scale2x(pixels, 0, 3));
}

TEST_CASE("Sample conversion preserves time, silence, pitch and stereo isolation")
{
	using namespace media;
	std::vector<float> samples(2205 * 2);
	for (int i = 0; i < 2205; ++i) {
		samples[i * 2] = static_cast<float>(0.5 * std::sin(6.283185307179586 * 500 * i / 22050));
	}
	const auto out = Resample(samples, 22050, 2);
	REQUIRE(out.size() == 4800 * 2);
	int transitions = 0;
	int bleed = 0;
	for (int i = 1; i < 4800; i++) {
		transitions += out[(i - 1) * 2] <= 0 && out[i * 2] > 0;
		bleed += out[2 * i + 1] != 0;
	}
	CHECK(bleed == 0);
	CHECK(transitions >= 49);
	CHECK(transitions <= 50);
	CHECK(*std::max_element(out.begin(), out.end()) == doctest::Approx(16384).epsilon(0.01));
	auto silence = Resample(std::vector<float>(11), 11025, 1);
	CHECK(silence.size() == 48);
	CHECK(std::all_of(silence.begin(), silence.end(), [](auto v) { return v == 0; }));
	auto dc = Resample(std::vector<float>(40, -0.25f), 8000, 1);
	CHECK(dc.size() == 240);
	CHECK(std::all_of(dc.begin(), dc.end(), [](auto v) { return v == -8192; }));
	CHECK_THROWS(Resample(samples, 0, 2));
	CHECK_THROWS(Resample(samples, 22050, 0));
}
