// SPDX-License-Identifier: GPL-2.0-only

#include <doctest.h>

#include "stratagus.h"

#include "sound_server.h"
#include "ui.h"
#include "unit.h"

#include <tuple>

TEST_CASE("Only local effects outside every active viewport get quieter")
{
	auto &first = UI.Viewports[0];
	auto &second = UI.Viewports[1];
	auto state = std::tie(Preference.QuietOffscreenSounds, UI.NumViewports, first.MapPos, first.Offset,
	                      first.TopLeftPos, first.BottomRightPos, second.MapPos, second.Offset,
	                      second.TopLeftPos, second.BottomRightPos);
	const auto saved = std::apply([](auto... args) { return std::make_tuple(args...); }, state);

	first.TopLeftPos = {176, 8};
	first.BottomRightPos = {623, 359};
	first.MapPos = {0, 0};
	first.Offset = {17, 11};
	second.TopLeftPos = {176, 361};
	second.BottomRightPos = {623, 712};
	second.MapPos = {0, 0};
	second.Offset = {0, 0};
	const PixelSize size{16, 16};
	UI.NumViewports = 1;
	Preference.QuietOffscreenSounds = false;
	CHECK_FALSE(ShouldQuietSound({1, 11}, size, MAX_SOUND_RANGE));

	Preference.QuietOffscreenSounds = true;
	CHECK(ShouldQuietSound({1, 11}, size, MAX_SOUND_RANGE));
	CHECK_FALSE(ShouldQuietSound({2, 11}, size, MAX_SOUND_RANGE));
	CHECK_FALSE(ShouldQuietSound({464, 362}, size, MAX_SOUND_RANGE));
	CHECK(ShouldQuietSound({465, 362}, size, MAX_SOUND_RANGE));
	CHECK(ShouldQuietSound({17, 363}, size, MAX_SOUND_RANGE));
	CHECK(ShouldQuietSound({17, -5}, size, MAX_SOUND_RANGE));
	CHECK_FALSE(ShouldQuietSound({17, 11}, {0, 0}, MAX_SOUND_RANGE));
	CHECK_FALSE(ShouldQuietSound({1, 11}, size, INFINITE_SOUND_RANGE));

	UI.NumViewports = 2;
	CHECK_FALSE(ShouldQuietSound({1, 11}, size, MAX_SOUND_RANGE));
	CHECK(ShouldQuietSound({600, 11}, size, MAX_SOUND_RANGE));
	UI.NumViewports = 0;
	CHECK_FALSE(ShouldQuietSound({600, 11}, size, MAX_SOUND_RANGE));
	state = saved;
}
