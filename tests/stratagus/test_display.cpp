// SPDX-License-Identifier: GPL-2.0-or-later

#include <doctest.h>

#include "display.h"

TEST_CASE("Integer zoom never crops a smaller window")
{
	using namespace display;
	CHECK(Presentation(640, 480, 1920, 1080, true) == SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
	CHECK(Presentation(640, 480, 1920, 1080, false) == SDL_LOGICAL_PRESENTATION_LETTERBOX);
	CHECK(Presentation(640, 480, 640, 480, true) == SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
	CHECK(Presentation(640, 480, 639, 900, true) == SDL_LOGICAL_PRESENTATION_LETTERBOX);
	CHECK(Presentation(640, 480, 1280, 479, true) == SDL_LOGICAL_PRESENTATION_LETTERBOX);
	CHECK(Presentation(640, 480, 0, 0, true) == SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

TEST_CASE("Display filter choices are explicit")
{
	using namespace display;
	CHECK(ScaleMode("nearest") == SDL_SCALEMODE_NEAREST);
	CHECK(ScaleMode("pixelart") == SDL_SCALEMODE_PIXELART);
	CHECK(ScaleMode("linear") == SDL_SCALEMODE_LINEAR);
	CHECK(ScaleMode("unknown") == SDL_SCALEMODE_INVALID);
}

TEST_CASE("Cinematic fit respects the movie pixels and the game's vertical stretch")
{
	using display::FitMovie;
	auto rect = FitMovie(1920, 1080, 1.0, 640, 288, 3, 5);
	CHECK(rect.x == 240);
	CHECK(rect.y == 0);
	CHECK(rect.w == 1440);
	CHECK(rect.h == 1080);

	rect = FitMovie(640, 480, 1.0, 640, 308, 77, 120);
	CHECK(rect.w == 640);
	CHECK(rect.h == 480);
	CHECK(rect.x == 0);
	CHECK(rect.y == 0);

	rect = FitMovie(640, 480, 1.0, 640, 288, 0, 0);
	CHECK(rect.w == 640);
	CHECK(rect.h == 288);
	CHECK(rect.y == 96);

	rect = FitMovie(640, 400, 1.2, 640, 480, 1, 1);
	CHECK(rect.h == 480);
	CHECK(rect.w == 640);
	CHECK(rect.y == 0);

	rect = FitMovie(2560, 1080, 1.0, 1280, 720, 1, 1);
	CHECK(rect.w == 1920);
	CHECK(rect.x == 320);
	CHECK(FitMovie(0, 1080, 1.0, 640, 480, 1, 1).w == 0);
	CHECK(FitMovie(640, 480, 1.0, 0, 0, 1, 1).w == 0);
}

TEST_CASE("Presentation colors leave the pixel art, transparency and black fog intact")
{
	using namespace display;
	CHECK(ParseTone("bogus") == Tone::Invalid);
	CHECK(ParseTone("original") == Tone::Original);
	CHECK(ParseTone("rich") == Tone::Rich);
	CHECK(ParseTone("lift") == Tone::Lift);
	CHECK(ParseTone("contrast") == Tone::Contrast);
	for (const auto tone : {Tone::Original, Tone::Rich, Tone::Lift, Tone::Contrast}) {
		CHECK(Color(0x6f000000u, tone) == 0x6f000000u);
		CHECK(Color(0xaaffffffu, tone) == 0xaaffffffu);
		CHECK((Color(0xc78343f7u, tone) >> 24) == 0xc7u);
	}
	CHECK(Color(0x00a16403u, Tone::Original) == 0x00a16403u);
	CHECK(Color(0x00808080u, Tone::Rich) == 0x00808080u);
	CHECK((Color(0x00906030u, Tone::Rich) >> 16) > 0x90u);
	CHECK(Color(0x00202020u, Tone::Lift) > 0x00202020u);
	CHECK(Color(0x00303030u, Tone::Contrast) < 0x00303030u);
	CHECK(Color(0x00ccccccu, Tone::Contrast) > 0x00ccccccu);
	// Never mistake row padding for part of the next line.
	const Uint32 src[] = {0x403020u, 0xa2a3a4u, 0, 0x302010u, 0xb2b3b4u, 0};
	Uint32 dst[8]{};
	Adjust(src, 12, dst, 16, 2, 2, Tone::Lift);
	CHECK(dst[0] == Color(src[0], Tone::Lift));
	CHECK(dst[2] == 0);
	CHECK(dst[4] == Color(src[3], Tone::Lift));
	CHECK(dst[5] == Color(src[4], Tone::Lift));
	CHECK(src[3] == 0x302010u);
}

TEST_CASE("Scanlines need two actual output rows per game pixel")
{
	using namespace display;
	CHECK_FALSE(ShowScanlines(false, 480, 960));
	CHECK_FALSE(ShowScanlines(true, 480, 959));
	CHECK_FALSE(ShowScanlines(true, 0, 0));
	CHECK(ShowScanlines(true, 480, 960));
	CHECK(ShowScanlines(true, 480, 1440));
}

TEST_CASE("Window zoom respects the work area without changing the viewport")
{
	using namespace display;
	CHECK(WindowMultiplier(640, 480, 1920, 1040, 0) == 2);
	CHECK(WindowMultiplier(640, 480, 1920, 1040, 4) == 2);
	CHECK(WindowMultiplier(640, 480, 1920, 1040, 1) == 1);
	CHECK(WindowMultiplier(640, 480, 3840, 2080, 3) == 3);
	CHECK(WindowMultiplier(640, 480, 3840, 2080, 0) == 4);
	CHECK(WindowMultiplier(640, 480, 640, 480, 3) == 1);
	CHECK(WindowMultiplier(640, 480, 1280, 960, 2) == 1);
	CHECK(WindowMultiplier(640, 480, 0, 0, 2) == 1);
	CHECK(WindowMultiplier(0, 480, 1920, 1080, 0) == 1);
	CHECK(WindowMultiplier(640, 480, 1920, 1080, -1) == 1);
	CHECK(WindowMultiplier(640, 480, 1920, 1080, 5) == 1);
}
