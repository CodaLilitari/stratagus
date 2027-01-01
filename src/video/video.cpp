//       _________ __                 __
//      /   _____//  |_____________ _/  |______     ____  __ __  ______
//      \_____  \\   __\_  __ \__  \\   __\__  \   / ___\|  |  \/  ___/
//      /        \|  |  |  | \// __ \|  |  / __ \_/ /_/  >  |  /\___ |
//     /_______  /|__|  |__|  (____  /__| (____  /\___  /|____//____  >
//             \/                  \/          \//_____/            \/
//  ______________________                           ______________________
//                        T H E   W A R   B E G I N S
//         Stratagus - A free fantasy real time strategy game engine
//
/**@name video.cpp - The universal video functions. */
//
//      (c) Copyright 1999-2005 by Lutz Sammer, Nehal Mistry, and Jimmy Salmon
//
//      This program is free software; you can redistribute it and/or modify
//      it under the terms of the GNU General Public License as published by
//      the Free Software Foundation; only version 2 of the License.
//
//      This program is distributed in the hope that it will be useful,
//      but WITHOUT ANY WARRANTY; without even the implied warranty of
//      MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//      GNU General Public License for more details.
//
//      You should have received a copy of the GNU General Public License
//      along with this program; if not, write to the Free Software
//      Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
//      02111-1307, USA.
//

//@{

/**
**   @page VideoModule Module - Video
**
** There are lots of video functions available, therefore this
** page tries to summarize these separately.
**
** @note care must be taken what to use, how to use it and where
** put new source-code. So please read the following sections
** first.
**
**
**   @section VideoMain Video main initialization
**
**   The general setup of platform dependent video and basic video
** functionalities is done with function @see InitVideo
**
** We support (depending on the platform) resolutions:
** 640x480, 800x600, 1024x768, 1600x1200
** with colors 8,15,16,24,32 bit
**
** @see video.h @see video.cpp
**
**
**   @section VideoModuleHigh High Level - video dependent functions
**
** These are the video platforms that are supported, any platform
** dependent settings/functionality are located within each
** separate files:
**
** SDL : Simple Direct Media for Linux,
**   Win32 (Windows 95/98/2000), BeOs, MacOS
**   (visit http://www.libsdl.org)
**
** @see sdl.cpp
**
**
**   @section VideoModuleLow  Low Level - draw functions
**
** All direct drawing functions
**
** @note you might need to use Decorations (see above), to prevent
** drawing directly to screen in conflict with the video update.
**
**   @see linedraw.cpp
**   @see sprite.cpp
*/

/*----------------------------------------------------------------------------
-- Includes
----------------------------------------------------------------------------*/

#include "stratagus.h"

#include "video.h"
#include "intern_video.h"

#include "cursor.h"
#include "display.h"
#include "font.h"
#include "iolib.h"
#include "map.h"
#include "media_pack.h"
#include "media_detail.h"
#include "ui.h"
#include "widgets.h"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <memory>
#include <vector>

extern std::unique_ptr<gcn::Gui> Gui;


/*----------------------------------------------------------------------------
--  Declarations
----------------------------------------------------------------------------*/

/**
**  Structure of pushed clippings.
*/
struct Clip {
	int X1;                             /// pushed clipping top left
	int Y1;                             /// pushed clipping top left
	int X2;                             /// pushed clipping bottom right
	int Y2;                             /// pushed clipping bottom right
};

class CColorCycling
{
private:
	CColorCycling() {}

public:
	static CColorCycling &GetInstance()
	{
		static CColorCycling s_instance;
		return s_instance;
	}

public:
	std::vector<SDL_Surface *> PaletteList;        /// List of all used palettes.
	std::vector<ColorIndexRange> ColorIndexRanges; /// List of range of color index for cycling.
	bool ColorCycleAll = false;                    /// Flag Color Cycle with all palettes
	unsigned int cycleCount = 0;
};

/*----------------------------------------------------------------------------
--  Externals
----------------------------------------------------------------------------*/

extern void InitVideoSdl();         /// Init SDL video hardware driver

extern void SdlLockScreen();        /// Do SDL hardware lock
extern void SdlUnlockScreen();      /// Do SDL hardware unlock

/*----------------------------------------------------------------------------
--  Variables
----------------------------------------------------------------------------*/

CVideo Video;

char VideoForceFullScreen;           /// fullscreen set from commandline

double NextFrameTicks;               /// Ticks of begin of the next frame
unsigned long FrameCounter;          /// Current frame number
unsigned long SlowFrameCounter;      /// Profile, frames out of sync

int ClipX1;                          /// current clipping top left
int ClipY1;                          /// current clipping top left
int ClipX2;                          /// current clipping bottom right
int ClipY2;                          /// current clipping bottom right

static std::vector<Clip> Clips;

int CyclesPerSecond = CYCLES_PER_SECOND;
double SkipCycles;                      /// Skip this frames

Uint32 ColorBlack;
Uint32 ColorDarkGreen;
Uint32 ColorLightBlue;
Uint32 ColorBlue;
Uint32 ColorOrange;
Uint32 ColorWhite;
Uint32 ColorLightGray;
Uint32 ColorGray;
Uint32 ColorDarkGray;
Uint32 ColorRed;
Uint32 ColorGreen;
Uint32 ColorYellow;


/*----------------------------------------------------------------------------
--  Functions
----------------------------------------------------------------------------*/

/**
**  Set clipping for graphic routines.
**
**  @param left    Left X screen coordinate.
**  @param top     Top Y screen coordinate.
**  @param right   Right X screen coordinate.
**  @param bottom  Bottom Y screen coordinate.
*/
void SetClipping(int left, int top, int right, int bottom)
{
	Assert(left <= right && top <= bottom && left >= 0 && left < Video.Width
		   && top >= 0 && top < Video.Height && right >= 0
		   && right <= Video.Width && bottom >= 0 && bottom <= Video.Height);

	ClipX1 = left;
	ClipY1 = top;
	ClipX2 = right;
	ClipY2 = bottom;
}

/**
**  Push current clipping.
*/
void PushClipping()
{
	Clip clip = {ClipX1, ClipY1, ClipX2, ClipY2};
	Clips.push_back(clip);
}

/**
**  Pop current clipping.
*/
void PopClipping()
{
	Clip clip = Clips.back();
	ClipX1 = clip.X1;
	ClipY1 = clip.Y1;
	ClipX2 = clip.X2;
	ClipY2 = clip.Y2;
	Clips.pop_back();
}

/*----------------------------------------------------------------------------
--  Functions
----------------------------------------------------------------------------*/

/**
**  Lock the screen for write access.
*/
void CVideo::LockScreen()
{
	SdlLockScreen();
}

/**
**  Unlock the screen for write access.
*/
void CVideo::UnlockScreen()
{
	SdlUnlockScreen();
}

/**
**  Clear the video screen.
*/
void CVideo::ClearScreen()
{
	FillRectangle(ColorBlack, 0, 0, Video.Width, Video.Height);
}

static bool ApplyPresentation(int width, int height, bool integer)
{
	int outW = 0;
	int outH = 0;
	SDL_GetRenderOutputSize(TheRenderer, &outW, &outH);
	return SDL_SetRenderLogicalPresentation(TheRenderer, width, height,
	                                         display::Presentation(width, height, outW, outH, integer));
}

bool CVideo::RefreshPresentation() const
{
	return !TheRenderer || ApplyPresentation(Width, static_cast<int>(Height * VerticalPixelSize), IntegerScaling);
}

bool CVideo::SetPresentation(std::string_view filter, bool integer, bool vsync, bool movieAspect)
{
	const SDL_ScaleMode mode = display::ScaleMode(filter);
	if (mode == SDL_SCALEMODE_INVALID) {
		return SDL_SetError("Unknown presentation filter");
	}
	if (TheTexture && !SDL_SetTextureScaleMode(TheTexture, mode)) {
		return false;
	}
	if (TheRenderer && !ApplyPresentation(Width, static_cast<int>(Height * VerticalPixelSize), integer)) {
		if (TheTexture) {
			SDL_SetTextureScaleMode(TheTexture, display::ScaleMode(ScaleQuality));
		}
		return false;
	}
	ScaleQuality = filter;
	IntegerScaling = integer;
	MovieAspect = movieAspect;
	if (VSync != vsync) {
		VSync = vsync;
		if (TheRenderer) {
			SetVideoSync();
		}
	}
	if (TheScreen) {
		Invalidate();
	}
	return true;
}

/**
**  Resize the video screen.
**
**  @return  True if the resolution changed, false otherwise
*/
bool CVideo::ResizeScreen(int w, int h)
{
	if (w <= 0 || h <= 0) {
		return SDL_SetError("Invalid screen dimensions");
	}
	// Allocate both resources before retiring an existing display.
	const SDL_PixelFormat format = SDL_GetPixelFormatForMasks(32, RMASK, GMASK, BMASK, 0);
	sdl::SurfacePtr screen(SDL_CreateSurface(w, h, format));
	if (!screen) {
		return false;
	}
	sdl::TexturePtr texture(SDL_CreateTexture(TheRenderer, format, SDL_TEXTUREACCESS_STREAMING, w, h));
	if (!texture
	    || !SDL_SetTextureScaleMode(texture.get(), display::ScaleMode(ScaleQuality))
	    || !SDL_SetTextureBlendMode(texture.get(), SDL_BLENDMODE_NONE)
	    || !ApplyPresentation(w, static_cast<int>(h * VerticalPixelSize), IntegerScaling)) {
		return false;
	}

	if (TheWindow && !(SDL_GetWindowFlags(TheWindow) & SDL_WINDOW_FULLSCREEN)
		&& Width == WindowWidth
		&& Height == WindowHeight) {
		// if initially window was the same size as res, keep it that way, unless we've resized
		int ww, wh;
		SDL_GetWindowSize(TheWindow, &ww, &wh);
		if (ww == Width && wh == Height) {
			WindowWidth = w;
			WindowHeight = h;
			SDL_SetWindowSize(TheWindow, w, h);
		}
	}
	Width = w;
	Height = h;

	if (TheScreen) {
		SDL_DestroySurface(TheScreen);
	}
	TheScreen = screen.release();
	// The line drawer dispatches on storage size. XRGB8888 has 24 color
	// bits, but each pixel still occupies a full 32-bit word.
	Depth = 8 * SDL_BYTESPERPIXEL(TheScreen->format);
	if (TheTexture) {
		SDL_DestroyTexture(TheTexture);
	}
	TheTexture = texture.release();
	BeginDetailFrame();

	if (Gui) {
		if (auto graphics = dynamic_cast<gcn::SDLGraphics *>(Gui->getGraphics())) {
			graphics->setTarget(TheScreen);
		}
	}

	SetClipping(0, 0, w - 1, h - 1);

	return true;
}

/**
**  Return ticks in ms since start.
*/
unsigned long GetTicks()
{
	return SDL_GetTicks();
}

/**
**  Video initialize.
*/
void InitVideo()
{
	InitVideoSdl();
	InitLineDraw();
}

/**
**  Set the video sync speed
**
**  @param l  Lua state.
*/
static int CclSetVideoSyncSpeed(lua_State *l)
{
       LuaCheckArgs(l, 1);
       RefreshRate = LuaToNumber(l, 1);
	   SetVideoSync();
       return 0;
}

static int CclSetVideoScaleQuality(lua_State *l)
{
	LuaCheckArgs(l, 1);
	if (!Video.SetPresentation(LuaToString(l, 1), Video.IntegerScaling, Video.VSync, Video.MovieAspect)) {
		ErrorPrint("Cannot apply video filter: %s\n", SDL_GetError());
	}
	return 0;
}

static int CclSetVideoPresentation(lua_State *l)
{
	const int count = lua_gettop(l);
	if (count != 4 && count != 6) {
		LuaError(l, "Expected filter, integer scaling, vsync and movie aspect with optional tone and scanlines");
	}
	const std::string_view tone = count == 6 ? LuaToString(l, 5) : std::string_view(Video.ToneName);
	const bool scanlines = count == 6 ? LuaToBoolean(l, 6) : Video.Scanlines;
	const bool ok = display::ParseTone(tone) != display::Tone::Invalid
	                && Video.SetPresentation(LuaToString(l, 1), LuaToBoolean(l, 2),
	                                         LuaToBoolean(l, 3), LuaToBoolean(l, 4));
	if (ok && count == 6) {
		Video.ToneName = tone;
		Video.Scanlines = scanlines;
	}
	lua_pushboolean(l, ok);
	return 1;
}

static int CclGetVideoRenderDrivers(lua_State *l)
{
	LuaCheckArgs(l, 0);
	const int count = SDL_GetNumRenderDrivers();
	lua_createtable(l, count, 0);
	for (int i = 0; i < count; ++i) {
		lua_pushstring(l, SDL_GetRenderDriver(i));
		lua_rawseti(l, -2, i + 1);
	}
	return 1;
}

// The active renderer owns textures and possibly a GL context. Only apply
// this preference at startup, when InitVideoSdl creates the next renderer.
static int CclSetPreferredRenderer(lua_State *l)
{
	LuaCheckArgs(l, 1);
	const std::string_view name = LuaToString(l, 1);
	bool valid = name == "auto";
	for (int i = 0; !valid && i < SDL_GetNumRenderDrivers(); ++i) {
		valid = name == SDL_GetRenderDriver(i);
	}
	if (valid) {
		Video.PreferredRenderer = name == "auto" ? std::string_view{} : name;
	}
	lua_pushboolean(l, valid);
	return 1;
}

static int CclSetPreferredWindowScale(lua_State *l)
{
	LuaCheckArgs(l, 1);
	const auto factor = lua_tonumber(l, 1);
	const bool valid = lua_isnumber(l, 1) && factor >= 0 && factor <= 4 && factor == static_cast<int>(factor);
	if (valid) {
		Video.WindowScale = static_cast<int>(factor);
	}
	lua_pushboolean(l, valid);
	return 1;
}

static int CclGetVideoPresentation(lua_State *l)
{
	LuaCheckArgs(l, 0);
	int outW = 0, outH = 0, sync = 0;
	SDL_RendererLogicalPresentation active = SDL_LOGICAL_PRESENTATION_DISABLED;
	if (TheRenderer) {
		SDL_GetRenderOutputSize(TheRenderer, &outW, &outH);
		SDL_GetRenderLogicalPresentation(TheRenderer, nullptr, nullptr, &active);
		SDL_GetRenderVSync(TheRenderer, &sync);
	}
	lua_createtable(l, 0, 14);
	lua_pushinteger(l, Video.WindowScale);
	lua_setfield(l, -2, "windowScale");
	lua_pushstring(l, Video.ToneName.c_str());
	lua_setfield(l, -2, "tone");
	lua_pushboolean(l, Video.Scanlines);
	lua_setfield(l, -2, "scanlines");
	SDL_FRect rect{};
	const bool visible = TheRenderer && SDL_GetRenderLogicalPresentationRect(TheRenderer, &rect)
	                     && display::ShowScanlines(Video.Scanlines, Video.Height, rect.h);
	lua_pushboolean(l, visible);
	lua_setfield(l, -2, "scanlinesActive");
	lua_pushstring(l, Video.PreferredRenderer.empty() ? "auto" : Video.PreferredRenderer.c_str());
	lua_setfield(l, -2, "preferredRenderer");
	lua_pushstring(l, TheRenderer ? SDL_GetRendererName(TheRenderer) : "");
	lua_setfield(l, -2, "renderer");
	lua_pushstring(l, Video.ScaleQuality.c_str());
	lua_setfield(l, -2, "filter");
	lua_pushboolean(l, Video.IntegerScaling);
	lua_setfield(l, -2, "integer");
	lua_pushboolean(l, active == SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
	lua_setfield(l, -2, "integerActive");
	lua_pushboolean(l, Video.VSync);
	lua_setfield(l, -2, "vsync");
	lua_pushboolean(l, sync != 0);
	lua_setfield(l, -2, "vsyncActive");
	lua_pushboolean(l, Video.MovieAspect);
	lua_setfield(l, -2, "movieAspect");
	lua_pushinteger(l, outW);
	lua_setfield(l, -2, "outputWidth");
	lua_pushinteger(l, outH);
	lua_setfield(l, -2, "outputHeight");
	return 1;
}

// Consult packs once at startup. Game preferences select groups before
// resources are decoded. Runtime changes take effect on the next launch.
static int CclSetMediaPackEnabled(lua_State *l)
{
	LuaCheckArgs(l, 3);
	media::LocalPack.enable(LuaToBoolean(l, 1), LuaToBoolean(l, 2), LuaToBoolean(l, 3));
	return 0;
}

static int CclGetMediaPackInfo(lua_State *l)
{
	LuaCheckArgs(l, 0);
	const auto &pack = media::LocalPack;
	const auto group = [l, &pack](const char *key, media::Kind kind) {
		const auto index = static_cast<unsigned>(kind);
		lua_createtable(l, 0, 3);
		lua_pushinteger(l, pack.available()[index]);
		lua_setfield(l, -2, "count");
		lua_pushinteger(l, pack.selected()[index]);
		lua_setfield(l, -2, "verified");
		lua_pushboolean(l, pack.enabled(kind));
		lua_setfield(l, -2, "active");
		lua_setfield(l, -2, key);
	};
	lua_createtable(l, 0, 4);
	group("textures", media::Kind::Textures);
	group("sounds", media::Kind::Sounds);
	group("movies", media::Kind::Movies);
	lua_pushinteger(l, pack.rejected());
	lua_setfield(l, -2, "skipped");
	return 1;
}

void VideoCclRegister()
{
	lua_register(Lua, "SetVideoSyncSpeed", CclSetVideoSyncSpeed);
	lua_register(Lua, "SetVideoScaleQuality", CclSetVideoScaleQuality);
	lua_register(Lua, "SetMediaPackEnabled", CclSetMediaPackEnabled);
	lua_register(Lua, "GetMediaPackInfo", CclGetMediaPackInfo);
	lua_register(Lua, "GetVideoRenderDrivers", CclGetVideoRenderDrivers);
	lua_register(Lua, "SetPreferredRenderer", CclSetPreferredRenderer);
	lua_register(Lua, "SetPreferredWindowScale", CclSetPreferredWindowScale);
	lua_register(Lua, "SetVideoPresentation", CclSetVideoPresentation);
	lua_register(Lua, "GetVideoPresentation", CclGetVideoPresentation);
}

/*
**
**  Blit a surface into another with alpha blending
**
*/
void BlitSurfaceAlphaBlending_32bpp(const SDL_Surface *srcSurface, const SDL_Rect *srcRect,
										  SDL_Surface *dstSurface, const SDL_Rect *dstRect, const bool enableMT/* = true*/)
{
	/// This implementation of blitting doesn't scale
	Assert(srcRect->w == dstRect->w);
	Assert(srcRect->h == dstRect->h);
	Assert(srcRect->x >= 0 && srcRect->y >= 0 && dstRect->x >= 0 && dstRect->y >= 0);

	/// Crop rectangles if necessary
	SDL_Rect dstWrkRect = { dstRect->x, dstRect->y, dstRect->w, dstRect->h };
	SDL_Rect srcWrkRect = { srcRect->x, srcRect->y, srcRect->w, srcRect->h };
	const int16_t xDiff = dstRect->w - (dstSurface->w - dstRect->x);
	if (xDiff > 0) {
		dstWrkRect.w -= xDiff;
		srcWrkRect.w -= xDiff;
	}
	const int16_t yDiff = dstRect->h - (dstSurface->h - dstRect->y);
	if (yDiff > 0) {
		dstWrkRect.h -= yDiff;
		srcWrkRect.h -= yDiff;
	}


	/// Alpha blending of the src texture into the dst
	const uint32_t *const src = static_cast<uint32_t *>(srcSurface->pixels);
	uint32_t *const dst = static_cast<uint32_t *>(dstSurface->pixels);

	const bool detail = media::Detail.watches(dstSurface);
	#pragma omp parallel if(enableMT)
	{
		/// TODO: change numOfThreads for small rectangles to prevent False Sharing
		const uint16_t thisThread   = omp_get_thread_num();
		const uint16_t numOfThreads = omp_get_num_threads();
		const uint16_t lBound = (thisThread    ) * dstWrkRect.h / numOfThreads;
		const uint16_t uBound = (thisThread + 1) * dstWrkRect.h / numOfThreads;

		size_t srcIndex = (srcWrkRect.y + lBound) * srcSurface->w + srcWrkRect.x;
		size_t dstIndex = (dstWrkRect.y + lBound) * dstSurface->w + dstWrkRect.x;

		for (uint16_t y = lBound; y < uBound; y++) {
			for (uint16_t x = 0; x < dstWrkRect.w; x++) {

				uint32_t &dstPixel = dst[dstIndex + x];

				const uint8_t dstR = 0xFF & (dstPixel >> RSHIFT);
				const uint8_t dstG = 0xFF & (dstPixel >> GSHIFT);
				const uint8_t dstB = 0xFF & (dstPixel >> BSHIFT);

				const uint32_t srcPixel = src[srcIndex + x];

				const uint8_t alpha = 0xFF & (srcPixel >> ASHIFT);
				const uint8_t srcR  = 0xFF & (srcPixel >> RSHIFT);
				const uint8_t srcG  = 0xFF & (srcPixel >> GSHIFT);
				const uint8_t srcB  = 0xFF & (srcPixel >> BSHIFT);

				const uint32_t resR = ((srcR * alpha) + (dstR * (0xFF - alpha))) >> 8;
				const uint32_t resG = ((srcG * alpha) + (dstG * (0xFF - alpha))) >> 8;
				const uint32_t resB = ((srcB * alpha) + (dstB * (0xFF - alpha))) >> 8;

				const Uint32 before = dstPixel;
				dstPixel = (resR << RSHIFT) | (resG << GSHIFT) | (resB << BSHIFT);
				if (detail) media::Detail.blend(dstWrkRect.x + x, dstWrkRect.y + y, before, dstPixel, srcPixel);
			}
			srcIndex += srcSurface->w;
			dstIndex += dstSurface->w;
		}
	} /// pragma omp parallel
}

#if 1 // color cycling


/**
**  Add a surface to the palette list, used for color cycling
**
**  @param surface  The SDL surface to add to the list to cycle.
*/
void VideoPaletteListAdd(SDL_Surface *surface)
{
	if (surface == nullptr || surface->format == SDL_PIXELFORMAT_UNKNOWN || SDL_BYTESPERPIXEL(surface->format) != 1) {
		return;
	}
	CColorCycling &colorCycling = CColorCycling::GetInstance();

	if (ranges::contains(colorCycling.PaletteList, surface)) {
		return;
	}
	colorCycling.PaletteList.push_back(surface);
}

/**
**  Remove a surface to the palette list, used for color cycling
**
**  @param surface  The SDL surface to add to the list to cycle.
*/
void VideoPaletteListRemove(SDL_Surface *surface)
{
	ranges::erase(CColorCycling::GetInstance().PaletteList, surface);
}

void ClearAllColorCyclingRange()
{
	CColorCycling::GetInstance().ColorIndexRanges.clear();
}

void AddColorCyclingRange(unsigned int begin, unsigned int end)
{
	CColorCycling::GetInstance().ColorIndexRanges.push_back(ColorIndexRange(begin, end));
}

static unsigned int ColorCycleSpeed = CYCLES_PER_SECOND;

/**
 * Set the Color Cycle speed.
 * @return the previous speed
 */
unsigned int SetColorCycleSpeed(unsigned int speed)
{
	int prev = ColorCycleSpeed;
	ColorCycleSpeed = speed;
	return prev;
}

void SetColorCycleAll(bool value)
{
	CColorCycling::GetInstance().ColorCycleAll = value;
}

/**
**  Color Cycle for particular surface
*/
void ColorCycleSurface(SDL_Surface &surface)
{
	SDL_Color *palcolors = SDL_GetSurfacePalette(&surface)->colors;
	SDL_Color colors[256];
	CColorCycling &colorCycling = CColorCycling::GetInstance();

	memcpy(colors, palcolors, sizeof(colors));
	for (const ColorIndexRange &range : colorCycling.ColorIndexRanges) {
		memcpy(colors + range.begin, palcolors + range.begin + 1, (range.end - range.begin) * sizeof(SDL_Color));
		colors[range.end] = palcolors[range.begin];
	}
	SDL_SetPaletteColors(SDL_GetSurfacePalette(&surface), colors, 0, 256);
}

/**
**  Undo Color Cycle for particular surface
**  @note function may be optimized.
*/
static void ColorCycleSurface_Reverse(SDL_Surface &surface, unsigned int count)
{
	for (unsigned int i = 0; i != count; ++i) {
		SDL_Color *palcolors = SDL_GetSurfacePalette(&surface)->colors;
		SDL_Color colors[256];
		CColorCycling &colorCycling = CColorCycling::GetInstance();

		memcpy(colors, palcolors, sizeof(colors));
		for (const ColorIndexRange &range : colorCycling.ColorIndexRanges) {
			memcpy(colors + range.begin + 1, palcolors + range.begin, (range.end - range.begin) * sizeof(SDL_Color));
			colors[range.begin] = palcolors[range.end];
		}
		SDL_SetPaletteColors(SDL_GetSurfacePalette(&surface), colors, 0, 256);
	}
}

/**
**  Color cycle.
*/
// FIXME: cpu intensive to go through the whole PaletteList
void ColorCycle()
{
	/// MACRO defines speed of colorcycling FIXME: should be made configurable
	if ((FrameCounter % ColorCycleSpeed) != 0) {
		return;
	}
	CColorCycling &colorCycling = CColorCycling::GetInstance();
	if (colorCycling.ColorCycleAll) {
		++colorCycling.cycleCount;
		for (SDL_Surface *surface : colorCycling.PaletteList) {
			ColorCycleSurface(*surface);
		}
	} else if (SDL_BYTESPERPIXEL(Map.TileGraphic->getSurface()->format) == 1) {
		++colorCycling.cycleCount;
		ColorCycleSurface(*Map.TileGraphic->getSurface());
	}
}

void RestoreColorCyclingSurface()
{
	CColorCycling &colorCycling = CColorCycling::GetInstance();
	if (colorCycling.ColorCycleAll) {
		for (SDL_Surface *surface : colorCycling.PaletteList) {
			ColorCycleSurface_Reverse(*surface, colorCycling.cycleCount);
		}
	} else if (SDL_BYTESPERPIXEL(Map.TileGraphic->getSurface()->format) == 1) {
		ColorCycleSurface_Reverse(*Map.TileGraphic->getSurface(), colorCycling.cycleCount);
	}
	colorCycling.cycleCount = 0;
}


#endif

//@}
