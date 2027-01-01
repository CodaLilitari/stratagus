// SPDX-License-Identifier: GPL-2.0-or-later

#include <doctest.h>
#include "media_detail.h"

#include <array>
#include <memory>

namespace {
using Image = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
}

TEST_CASE("Detail layer keeps the logical screen intact and follows the active palette")
{
	media::DetailLayer layer;
	Image screen{SDL_CreateSurface(4, 3, SDL_PIXELFORMAT_XRGB8888), SDL_DestroySurface};
	Image original{SDL_CreateSurface(4, 3, SDL_PIXELFORMAT_INDEX8), SDL_DestroySurface};
	Image detail{SDL_CreateSurface(8, 6, SDL_PIXELFORMAT_INDEX8), SDL_DestroySurface};
	REQUIRE(screen);
	REQUIRE(original);
	REQUIRE(detail);
	auto *palette = SDL_CreateSurfacePalette(original.get());
	REQUIRE(palette);
	const SDL_Color colors[] = {{0, 0, 0, 255}, {15, 28, 50, 255}, {161, 4, 143, 255}};
	REQUIRE(SDL_SetPaletteColors(palette, colors, 0, 3));
	REQUIRE(SDL_SetSurfaceColorKey(original.get(), true, 0));
	SDL_FillSurfaceRect(screen.get(), nullptr, 0);
	SDL_FillSurfaceRect(original.get(), nullptr, 1);
	SDL_FillSurfaceRect(detail.get(), nullptr, 1);
	const SDL_Rect topLeft{2, 2, 1, 1};
	SDL_FillSurfaceRect(detail.get(), &topLeft, 2);
	const SDL_Rect source{0, 0, 4, 3};
	const SDL_Rect pos{0, 0, 0, 0};
	const auto record = [&](bool flipped = false) {
		REQUIRE(SDL_BlitSurface(original.get(), &source, screen.get(), &pos));
		layer.record(*original, detail.get(), source, pos, 4, 3, flipped);
	};
	const auto read = [&] {
		std::array<Uint32, 60> out{};
		layer.compose(out.data(), 10 * sizeof(Uint32), display::Tone::Original);
		for (auto &pixel : out) pixel &= 0x00ffffffu;
		return out;
	};
	const auto base = [&] {
		return reinterpret_cast<const Uint32 *>(static_cast<Uint8 *>(screen->pixels) + screen->pitch)[1] & 0xffffffu;
	};
	CHECK_FALSE(layer.watches(screen.get()));
	layer.begin(screen.get());
	REQUIRE(layer.watches(screen.get()));
	record();
	auto out = read();
	CHECK(out[22] == 0xa1048fu);
	CHECK(out[23] == 0x0f1c32u);
	CHECK(out[32] == 0x0f1c32u);
	CHECK(out[29] == 0);
	CHECK(base() == 0x0f1c32u);

	SUBCASE("Team recoloring is read at blit time and flipped details swap subpixels") {
		const SDL_Color green{7, 255, 70, 255};
		REQUIRE(SDL_SetPaletteColors(palette, &green, 2, 1));
		record(true);
		out = read();
		CHECK(out[22] == 0x0f1c32u);
		CHECK(out[24] == 0x0f1c32u);
		CHECK(out[25] == 0x07ff46u);
	}
	SUBCASE("Overdraw and frame boundaries use the original image") {
		const SDL_Rect cover{1, 1, 1, 1};
		SDL_FillSurfaceRect(screen.get(), &cover, 0x123456);
		CHECK(read()[22] == 0x123456u);
		record();
		layer.record(*original, detail.get(), source, pos, 2, 3, false);
		CHECK(read()[22] == 0x0f1c32u);
		layer.begin(screen.get());
		CHECK(read()[22] == 0x0f1c32u);
	}
	SUBCASE("Fog cannot reveal a unit even where its base RGB matches the fog") {
		layer.blend(1, 1, base(), base(), 0xff000000u);
		CHECK(read()[22] == base());
	}
	SUBCASE("Transparent pixels and clipped destinations are respected") {
		SDL_FillSurfaceRect(detail.get(), &topLeft, 0);
		record();
		CHECK(read()[22] == base());
		SDL_FillSurfaceRect(detail.get(), &topLeft, 2);
		layer.record(*original, detail.get(), source, {-1, -1, 0, 0}, 4, 3, false);
		CHECK(read()[0] == 0xa1048fu);
		layer.begin(nullptr);
		CHECK_FALSE(layer.watches(screen.get()));
	}
}
