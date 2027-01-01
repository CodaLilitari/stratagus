// SPDX-License-Identifier: GPL-2.0-or-later

#include <doctest.h>

#include "stratagus.h"
#include "video.h"
#include "widgets.h"
#include "movie_audio.h"

#include <utility>

namespace {

// Keep the renderer tests independent of a desktop session, installed
// graphics drivers and game data.
struct ScopedDisplay
{
	CVideo saved = std::exchange(Video, CVideo{});
	SDL_Renderer *renderer = std::exchange(TheRenderer, nullptr);
	SDL_Surface *screen = std::exchange(TheScreen, nullptr);
	SDL_Texture *texture = std::exchange(TheTexture, nullptr);

	ScopedDisplay() { PushClipping(); }

	~ScopedDisplay()
	{
		if (TheRenderer) {
			SDL_DestroyRenderer(TheRenderer);
		}
		if (TheScreen) {
			SDL_DestroySurface(TheScreen);
		}
		TheScreen = screen;
		TheTexture = texture;
		TheRenderer = renderer;
		Video = std::move(saved);
		PopClipping();
	}
};

} // namespace

TEST_CASE("SDL3 keeps four-byte screen storage for translucent minimap outlines")
{
	sdl::SurfacePtr output{SDL_CreateSurface(100, 60, SDL_PIXELFORMAT_XRGB8888)};
	REQUIRE(output);
	ScopedDisplay state;
	TheRenderer = SDL_CreateSoftwareRenderer(output.get());
	REQUIRE(TheRenderer);
	REQUIRE(Video.ResizeScreen(64, 48));
	REQUIRE(SDL_BYTESPERPIXEL(TheScreen->format) == 4);
	REQUIRE(Video.Depth == 32);
	InitLineDraw();

	// Exercise the same line drawing dispatch as CMinimap::DrawViewportArea.
	REQUIRE(SDL_FillSurfaceRect(TheScreen, nullptr, 0));
	Video.DrawTransRectangle(SDL_MapSurfaceRGB(TheScreen, 255, 255, 255), 4, 6, 16, 12, 128);
	Uint8 red, green, blue;
	REQUIRE(SDL_ReadSurfacePixel(TheScreen, 8, 6, &red, &green, &blue, nullptr));
	CHECK(red > 0);
	CHECK(red < 255);
	CHECK(green == red);
	CHECK(blue == red);
	REQUIRE(SDL_ReadSurfacePixel(TheScreen, 8, 7, &red, &green, &blue, nullptr));
	CHECK(red == 0);
}

TEST_CASE("SDL3 resizes the presentation and applies the selected sampling mode")
{
	sdl::SurfacePtr output{SDL_CreateSurface(100, 60, SDL_PIXELFORMAT_XRGB8888)};
	REQUIRE(output);
	ScopedDisplay state;
	TheRenderer = SDL_CreateSoftwareRenderer(output.get());
	REQUIRE(TheRenderer);
	REQUIRE(Video.ResizeScreen(64, 48));
	SDL_FRect rect;
	REQUIRE(SDL_GetRenderLogicalPresentationRect(TheRenderer, &rect));
	CHECK(rect.x == 10);
	CHECK(rect.y == 0);
	CHECK(rect.w == 80);
	CHECK(rect.h == 60);
	SDL_ScaleMode mode;
	REQUIRE(SDL_GetTextureScaleMode(TheTexture, &mode));
	CHECK(mode == SDL_SCALEMODE_NEAREST);

	Video.VerticalPixelSize = 1.25;
	Video.ScaleQuality = "linear";
	REQUIRE(Video.ResizeScreen(80, 48));
	int w, h;
	SDL_RendererLogicalPresentation presentation;
	REQUIRE(SDL_GetRenderLogicalPresentation(TheRenderer, &w, &h, &presentation));
	CHECK(w == 80);
	CHECK(h == 60);
	CHECK(presentation == SDL_LOGICAL_PRESENTATION_LETTERBOX);
	REQUIRE(SDL_GetTextureScaleMode(TheTexture, &mode));
	CHECK(mode == SDL_SCALEMODE_LINEAR);

	// A failed reallocation must leave the working display intact.
	auto *screen = TheScreen;
	auto *texture = TheTexture;
	CHECK_FALSE(Video.ResizeScreen(-1, 0));
	CHECK(TheScreen == screen);
	CHECK(TheTexture == texture);
	CHECK(Video.Width == 80);
	CHECK(Video.Height == 48);
}

TEST_CASE("SDL3 indexed sprites keep the transparent index and independent team colors")
{
	sdl::SurfacePtr sprite{sdl::WithPalette(SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_INDEX8))};
	REQUIRE(sprite);
	auto *palette = SDL_GetSurfacePalette(sprite.get());
	REQUIRE(palette);
	const SDL_Color red{255, 0, 0, 255};
	const SDL_Color blue{0, 0, 255, 255};
	REQUIRE(SDL_SetPaletteColors(palette, &red, 3, 1));
	REQUIRE(SDL_SetSurfaceColorKey(sprite.get(), true, 7));
	auto *pixels = static_cast<Uint8 *>(sprite->pixels);
	pixels[0] = 3;
	pixels[3] = 7;

	CGraphic graphic;
	graphic.Width = graphic.Height = 4;
	graphic.setSurface(sprite.release());
	graphic.Flip();
	REQUIRE(graphic.SurfaceFlip);
	const auto *mirrored = static_cast<Uint8 *>(graphic.SurfaceFlip->pixels);
	CHECK(mirrored[0] == 7);
	CHECK(mirrored[3] == 3);
	auto *copy = SDL_GetSurfacePalette(graphic.SurfaceFlip);
	REQUIRE(copy);
	CHECK(copy != palette);
	CHECK(copy->colors[3].r == 255);
	Uint32 key = 0;
	REQUIRE(SDL_GetSurfaceColorKey(graphic.SurfaceFlip, &key));
	CHECK(key == 7);
	REQUIRE(SDL_SetPaletteColors(copy, &blue, 3, 1));
	CHECK(palette->colors[3].r == 255);
	CHECK(copy->colors[3].b == 255);
}

TEST_CASE("SDL3 widget skins resize once without modifying the shared image")
{
	auto skin = std::make_shared<CGraphic>();
	skin->Width = skin->Height = 4;
	skin->setSurface(sdl::WithPalette(SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_INDEX8)));
	REQUIRE(skin->getSurface());
	REQUIRE(SDL_SetSurfaceColorKey(skin->getSurface(), true, 7));
	REQUIRE(SDL_FillSurfaceRect(skin->getSurface(), nullptr, 2));
	static_cast<Uint8 *>(skin->getSurface()->pixels)[0] = 7;

	WidgetImageCache cache;
	CHECK(cache.get(skin, 4, 4) == skin.get());
	const auto *resized = cache.get(skin, 8, 2);
	REQUIRE(resized);
	CHECK(cache.get(skin, 8, 2) == resized);
	CHECK(resized != skin.get());
	CHECK(resized->getWidth() == 8);
	CHECK(resized->getHeight() == 2);
	CHECK(skin->getWidth() == 4);
	CHECK(skin->getHeight() == 4);
	const auto *pixels = static_cast<const Uint8 *>(resized->getSurface()->pixels);
	CHECK(pixels[1] == 7);
	CHECK(pixels[2] == 2);
	Uint32 key = 0;
	REQUIRE(SDL_GetSurfaceColorKey(resized->getSurface(), &key));
	CHECK(key == 7);

	// Both inputs to the cache key must invalidate a previous resize.
	CHECK(cache.get(skin, 3, 2)->getWidth() == 3);
	auto replacement = std::make_shared<CGraphic>();
	replacement->Width = replacement->Height = 4;
	replacement->setSurface(sdl::WithPalette(SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_INDEX8)));
	REQUIRE(replacement->getSurface());
	REQUIRE(SDL_FillSurfaceRect(replacement->getSurface(), nullptr, 5));
	auto *changed = cache.get(replacement, 3, 2);
	CHECK(static_cast<const Uint8 *>(changed->getSurface()->pixels)[0] == 5);
}

TEST_CASE("A cinematic can pump input before the first menu is attached")
{
	extern std::unique_ptr<gcn::Gui> Gui;
	auto old = std::exchange(Gui, std::make_unique<gcn::Gui>());
	CHECK_NOTHROW(handleInput(nullptr));
	Gui = std::move(old);
}

#ifdef USE_VORBIS
TEST_CASE("Interleaved Theora pages stay out of the movie audio decoder")
{
	const auto stream = [](int id, const char *header) {
		ogg_stream_state mux{};
		ogg_stream_init(&mux, id);
		std::vector<unsigned char> data;
		for (int i = 0; i < 2; ++i) {
			ogg_packet packet{};
			packet.packet = reinterpret_cast<unsigned char *>(const_cast<char *>(i ? "payload" : header));
			packet.bytes = 7;
			packet.b_o_s = !i;
			packet.e_o_s = i;
			packet.granulepos = i * 441;
			ogg_stream_packetin(&mux, &packet);
			ogg_page page{};
			while (ogg_stream_flush(&mux, &page)) {
				data.insert(data.end(), page.header, page.header + page.header_len);
				data.insert(data.end(), page.body, page.body + page.body_len);
			}
		}
		ogg_stream_clear(&mux);
		return data;
	};
	const auto video = stream(42, "\x80theora");
	const auto audio = stream(99, "\x01vorbis");
	const auto split = [](const auto &input) {
		std::size_t offset = 0;
		return cinematic::VorbisPages([&](char *bytes, int size) {
			const auto n = std::min({input.size() - offset, std::size_t(size), std::size_t(17)});
			std::memcpy(bytes, input.data() + offset, n);
			offset += n;
			return static_cast<int>(n);
		});
	};
	auto interleaved = video;
	// A one-segment page with a seven-byte identification packet.
	interleaved.insert(interleaved.begin() + 35, audio.begin(), audio.begin() + 35);
	interleaved.insert(interleaved.end(), audio.begin() + 35, audio.end());
	CHECK(split(interleaved) == audio);
	CHECK(split(video).empty());
	interleaved.pop_back();
	CHECK(split(interleaved).empty());
}
#endif
