// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "display.h"

#include <array>
#include <vector>

namespace media
{

// A presentation-only plane. Game logic, hit testing, scrolling, the
// minimap and the legacy framebuffer continue to see original coordinates.
class DetailLayer
{
public:
	void begin(SDL_Surface *surface);
	bool watches(const SDL_Surface *surface) const { return screen && screen == surface; }
	void record(SDL_Surface &source, const SDL_Surface *detail, const SDL_Rect &src, const SDL_Rect &dst,
	            int frameWidth, int frameHeight, bool flipped);
	void blend(int x, int y, Uint32 before, Uint32 after, Uint32 overlay);
	void compose(void *destination, int stride, display::Tone tone) const;

private:
	static constexpr Uint32 Empty = 0xffffffffu;
	SDL_Surface *screen = nullptr;
	std::vector<Uint32> expected;
	std::vector<std::array<Uint32, 4>> samples;
};

extern DetailLayer Detail;

} // namespace media
