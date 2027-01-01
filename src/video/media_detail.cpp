// SPDX-License-Identifier: GPL-2.0-or-later

#include "media_detail.h"

#include <algorithm>
#include <new>

namespace media
{

DetailLayer Detail;
static constexpr Uint32 Rgb = 0xffffffu;

void DetailLayer::begin(SDL_Surface *surface)
{
	screen = nullptr;
	if (!surface || surface->format != SDL_PIXELFORMAT_XRGB8888 || surface->w <= 0 || surface->h <= 0
	    || surface->w > (4 * 1024 * 1024) / surface->h) {
		return;
	}
	const auto count = static_cast<std::size_t>(surface->w) * surface->h;
	try {
		expected.assign(count, Empty);
		samples.resize(count);
		screen = surface;
	} catch (const std::bad_alloc &) {
		// Keep the standard texture available on a memory-constrained system.
		*this = {};
	}
}

static const Uint8 *Line(const SDL_Surface &surface, int y)
{
	return static_cast<const Uint8 *>(surface.pixels) + y * surface.pitch;
}

static Uint32 Color(const SDL_Color &color)
{
	return (Uint32(color.r) << 16) | (Uint32(color.g) << 8) | color.b;
}

// Called after an ordinary successful blit. SDL3 does not return its clipped
// destination, so intersect both surfaces and the current screen clip here.
void DetailLayer::record(SDL_Surface &source, const SDL_Surface *detail, const SDL_Rect &src,
                         const SDL_Rect &dst, int frameWidth, int frameHeight, bool flipped)
{
	if (!screen || source.format != SDL_PIXELFORMAT_INDEX8 || SDL_MUSTLOCK(&source)
	    || frameWidth <= 0 || frameHeight <= 0) {
		return;
	}
	SDL_Rect clip{};
	SDL_GetSurfaceClipRect(screen, &clip);
	const int left = std::max({0, -src.x, clip.x - dst.x});
	const int top = std::max({0, -src.y, clip.y - dst.y});
	const int right = std::min({src.w, source.w - src.x, clip.x + clip.w - dst.x});
	const int bottom = std::min({src.h, source.h - src.y, clip.y + clip.h - dst.y});
	if (left >= right || top >= bottom) return;

	const auto *palette = SDL_GetSurfacePalette(&source);
	if (!palette) return;
	Uint32 key = 256;
	if (SDL_SurfaceHasColorKey(&source)) SDL_GetSurfaceColorKey(&source, &key);
	Uint8 alpha = 255;
	SDL_GetSurfaceAlphaMod(&source, &alpha);
	const bool usable = detail && detail->format == SDL_PIXELFORMAT_INDEX8 && !SDL_MUSTLOCK(detail)
	                    && detail->w == 2 * source.w && detail->h == 2 * source.h && alpha == 255;

	for (int row = top; row < bottom; ++row) {
		const int sy = src.y + row;
		const int dy = dst.y + row;
		const auto *indices = Line(source, sy);
		const auto *base = reinterpret_cast<const Uint32 *>(Line(*screen, dy));
		const auto *above = usable ? Line(*detail, sy * 2) : nullptr;
		const auto *below = usable ? Line(*detail, sy * 2 + 1) : nullptr;
		const int fy = sy % frameHeight;
		for (int col = left; col < right; ++col) {
			const int sx = src.x + col;
			const int dx = dst.x + col;
			const auto center = indices[sx];
			if (center == key) continue;
			const int pos = dy * screen->w + dx;
			expected[pos] = Empty;
			if (!usable || center >= palette->ncolors) continue;
			// A sheet is upscaled as one image. At each frame boundary
			// disallow neighbors belonging to a different sprite or tile.
			const int fx = sx % frameWidth;
			if (!fx || fx + 1 == frameWidth || !fy || fy + 1 == frameHeight) continue;
			const int x = flipped ? detail->w - 1 - 2 * sx : 2 * sx;
			const int next = flipped ? x - 1 : x + 1;
			const std::array<Uint8, 4> block{above[x], above[next], below[x], below[next]};
			if (block[0] == center && block[1] == center && block[2] == center && block[3] == center) continue;
			const Uint32 pixel = base[dx] & Rgb;
			if (Color(palette->colors[center]) != pixel) continue;
			expected[pos] = pixel;
			for (int n = 0; n < 4; ++n) {
				const auto index = block[n];
				samples[pos][n] = index == key || index >= palette->ncolors || palette->colors[index].a != 255
				                     ? pixel : Color(palette->colors[index]);
			}
		}
	}
}

// Mirror the engine's integer blend exactly for a visible tile. Under
// any fog, show only the finished logical pixel, including on black art.
void DetailLayer::blend(int x, int y, Uint32 before, Uint32 after, Uint32 overlay)
{
	if (!screen || x < 0 || y < 0 || x >= screen->w || y >= screen->h) return;
	const int pos = y * screen->w + x;
	if (expected[pos] == Empty) return;
	if ((overlay >> 24) || expected[pos] != (before & Rgb)) {
		expected[pos] = Empty;
		return;
	}
	expected[pos] = after & Rgb;
	for (auto &pixel : samples[pos]) {
		const auto rb = (((pixel & 0xff00ffu) * 255u) >> 8) & 0xff00ffu;
		const auto g = (((pixel & 0x00ff00u) * 255u) >> 8) & 0x00ff00u;
		pixel = rb | g;
	}
}

void DetailLayer::compose(void *destination, int stride, display::Tone tone) const
{
	if (!screen || !destination || stride < 2 * screen->w * int(sizeof(Uint32))) return;
	auto *out = static_cast<Uint8 *>(destination);
	for (int y = 0; y < screen->h; ++y) {
		const auto *src = reinterpret_cast<const Uint32 *>(Line(*screen, y));
		auto *top = reinterpret_cast<Uint32 *>(out + 2 * y * stride);
		auto *bottom = reinterpret_cast<Uint32 *>(out + (2 * y + 1) * stride);
		for (int x = 0; x < screen->w; ++x) {
			const auto pos = y * screen->w + x;
			// Text, markers and other late draws always retain their final
			// color. Read no neighbor pixels out of the gameplay buffer.
			if (expected[pos] == (src[x] & Rgb)) {
				const auto &p = samples[pos];
				top[x * 2] = display::Color(p[0], tone);
				top[x * 2 + 1] = display::Color(p[1], tone);
				bottom[x * 2] = display::Color(p[2], tone);
				bottom[x * 2 + 1] = display::Color(p[3], tone);
			} else {
				const auto pixel = tone == display::Tone::Original ? src[x] : display::Color(src[x], tone);
				top[2 * x] = top[2 * x + 1] = bottom[2 * x] = bottom[2 * x + 1] = pixel;
			}
		}
	}
}

} // namespace media
