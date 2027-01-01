// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <SDL3/SDL.h>

#include <algorithm>
#include <string_view>

namespace display
{

enum class Tone { Original, Rich, Lift, Contrast, Invalid };

inline Tone ParseTone(std::string_view name)
{
	if (name == "original") return Tone::Original;
	if (name == "rich") return Tone::Rich;
	if (name == "lift") return Tone::Lift;
	if (name == "contrast") return Tone::Contrast;
	return Tone::Invalid;
}

// Work on XRGB8888 output only. Never touch indexed art, game palettes,
// the cursor's saved background, or the framebuffer used for minimap logic.
inline Uint32 Color(Uint32 pixel, Tone tone)
{
	const int r = (pixel >> 16) & 255;
	const int g = (pixel >> 8) & 255;
	const int b = pixel & 255;
	const int luma = (54 * r + 183 * g + 19 * b) >> 8;
	const auto channel = [tone, luma](int c) -> Uint32 {
		switch (tone) {
			case Tone::Rich: return std::clamp(c + (c - luma) / 4, 0, 255);
			case Tone::Lift: return c + (c * (255 - c) + 384) / 768;
			case Tone::Contrast: return std::clamp(c + (c - 128) / 6, 0, 255);
			default: return c;
		}
	};
	return (pixel & 0xff000000u) | (channel(r) << 16) | (channel(g) << 8) | channel(b);
}

inline void Adjust(const void *source, int pitch, void *target, int stride, int width, int height, Tone tone)
{
	for (int y = 0; y < height; ++y) {
		const auto *src = reinterpret_cast<const Uint32 *>(static_cast<const Uint8 *>(source) + y * pitch);
		auto *dst = reinterpret_cast<Uint32 *>(static_cast<Uint8 *>(target) + y * stride);
		for (int x = 0; x < width; ++x) {
			dst[x] = Color(src[x], tone);
		}
	}
}

inline bool ShowScanlines(bool enabled, int height, float outputHeight)
{
	return enabled && height > 0 && outputHeight >= 2.f * height;
}

inline SDL_ScaleMode ScaleMode(std::string_view filter)
{
	if (filter == "nearest") return SDL_SCALEMODE_NEAREST;
	if (filter == "pixelart") return SDL_SCALEMODE_PIXELART;
	if (filter == "linear") return SDL_SCALEMODE_LINEAR;
	return SDL_SCALEMODE_INVALID;
}

// Window units and display work areas are in the same coordinate space.
// Reserve room for the title bar and frame. Zero selects the largest whole
// multiplier up to 4x. The default leaves the existing window size alone.
inline int WindowMultiplier(int width, int height, int workWidth, int workHeight, int requested)
{
	if (width <= 0 || height <= 0 || workWidth <= 32 || workHeight <= 64
	    || requested < 0 || requested > 4) {
		return 1;
	}
	const int limit = requested ? requested : 4;
	return std::max(1, std::min({limit, (workWidth - 32) / width, (workHeight - 64) / height}));
}

inline SDL_RendererLogicalPresentation Presentation(int w, int h, int outputW, int outputH, bool integer)
{
	// SDL's integer mode can crop a display smaller than the logical size.
	// Fit the whole playfield until the window grows back to at least 1x.
	return integer && outputW >= w && outputH >= h
	         ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE
	         : SDL_LOGICAL_PRESENTATION_LETTERBOX;
}

inline SDL_FRect FitMovie(int width, int height, double verticalPixelSize, int frameWidth, int frameHeight,
                          Uint32 aspectNumerator, Uint32 aspectDenominator)
{
	if (width <= 0 || height <= 0 || verticalPixelSize <= 0 || frameWidth <= 0 || frameHeight <= 0) {
		return {};
	}
	const double screenHeight = static_cast<int>(height * verticalPixelSize);
	// Theora describes the aspect ratio of a pixel, not the entire picture.
	const double pixelAspect = aspectNumerator && aspectDenominator
	                             ? static_cast<double>(aspectNumerator) / aspectDenominator : 1.0;
	const double pictureWidth = frameWidth * pixelAspect;
	const double scale = std::min(width / pictureWidth, screenHeight / frameHeight);
	const float w = static_cast<float>(pictureWidth * scale);
	const float h = static_cast<float>(frameHeight * scale);
	return {(width - w) * 0.5f, (static_cast<float>(screenHeight) - h) * 0.5f, w, h};
}

} // namespace display
