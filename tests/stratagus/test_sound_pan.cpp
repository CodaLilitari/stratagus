// SPDX-License-Identifier: GPL-2.0-only

#include <doctest.h>

#include "stratagus.h"

#include "sound.h"
#include "tile.h"
#include "viewport.h"

TEST_CASE("World sounds follow their position inside the viewport")
{
	CViewport viewport;
	viewport.TopLeftPos = {176, 8};
	viewport.BottomRightPos = {623, 359};
	viewport.MapWidth = 15;
	viewport.MapHeight = 12;
	viewport.Offset = {17, 0};

	for (int column : {0, 25, 57, 89}) {
		CAPTURE(column);
		viewport.MapPos = {static_cast<short>(column), 10};
		const int left = column * PixelTileSize.x + viewport.Offset.x;
		const int y = viewport.MapPos.y * PixelTileSize.y + 160;

		CHECK(CalculateSoundPan(viewport, {left - 100, y}) == -128);
		CHECK(CalculateSoundPan(viewport, {left, y}) == -128);
		CHECK(CalculateSoundPan(viewport, {left + 95, y}) < 0);
		CHECK(CalculateSoundPan(viewport, {left + 223, y}) == 0);
		CHECK(CalculateSoundPan(viewport, {left + 224, y}) == 0);
		CHECK(CalculateSoundPan(viewport, {left + 351, y}) > 0);
		CHECK(CalculateSoundPan(viewport, {left + 447, y}) == 127);
		CHECK(CalculateSoundPan(viewport, {left + 540, y}) == 127);
	}

	viewport.BottomRightPos.x = viewport.TopLeftPos.x;
	CHECK(CalculateSoundPan(viewport, {0, 0}) == 0);
}
