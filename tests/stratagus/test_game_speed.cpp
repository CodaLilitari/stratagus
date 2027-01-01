// SPDX-License-Identifier: GPL-2.0-only

#include <doctest.h>

#include "stratagus.h"

#include "interface.h"
#include "settings.h"
#include "video.h"

TEST_CASE("Saving and restoring the game speed preserves the simulation rate")
{
	const auto previousCycle = GameCycle;
	const int previousRate = CyclesPerSecond;
	GameCycle = 0;

	// Several speed settings map to the same whole number of cycles per second.
	for (int speed = 0; speed <= 100; ++speed) {
		SetGameSpeed(speed);
		const int rate = CyclesPerSecond;
		const int saved = GetGameSpeed();
		CAPTURE(speed);
		CAPTURE(saved);
		CHECK(saved >= 0);
		CHECK(saved <= 100);
		SetGameSpeed(30);
		SetGameSpeed(saved);
		CHECK(CyclesPerSecond == rate);
	}

	// Keyboard controls also change the rate directly, beyond the slider range.
	for (int rate = 1; rate <= 2 * CYCLES_PER_SECOND; ++rate) {
		CyclesPerSecond = rate;
		const int saved = GetGameSpeed();
		CAPTURE(rate);
		CAPTURE(saved);
		SetGameSpeed(saved);
		CHECK(CyclesPerSecond == rate);
	}
	GameCycle = previousCycle;
	CyclesPerSecond = previousRate;
	SetVideoSync();
}
