// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "sdl_helper.h"

namespace sdl
{

// SDL_DuplicateSurface uses the conversion path. For INDEX8 that path
// rejects all-white palettes and can share the palette with the original.
// A skin or a mirrored sprite needs the exact indices and independent colors.
inline SurfacePtr CopyGraphic(SDL_Surface *src)
{
	if (src->format != SDL_PIXELFORMAT_INDEX8) {
		return SurfacePtr{SDL_DuplicateSurface(src)};
	}
	const SDL_Palette *palette = SDL_GetSurfacePalette(src);
	SurfacePtr dst{WithPalette(SDL_CreateSurface(src->w, src->h, src->format))};
	if (!dst || !palette
	    || !SDL_SetPaletteColors(SDL_GetSurfacePalette(dst.get()), palette->colors, 0, palette->ncolors)) {
		return {};
	}
	Uint32 key = 0;
	if (SDL_SurfaceHasColorKey(src)
	    && (!SDL_GetSurfaceColorKey(src, &key) || !SDL_SetSurfaceColorKey(dst.get(), true, key))) {
		return {};
	}

	if (!SDL_LockSurface(src)) {
		return {};
	}
	for (int y = 0; y < src->h; ++y) {
		SDL_memcpy(static_cast<Uint8 *>(dst->pixels) + y * dst->pitch,
		           static_cast<const Uint8 *>(src->pixels) + y * src->pitch, src->w);
	}
	SDL_UnlockSurface(src);
	return dst;
}

} // namespace sdl
