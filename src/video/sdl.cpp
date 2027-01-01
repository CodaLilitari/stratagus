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
/**@name sdl.cpp - SDL video support. */
//
//      (c) Copyright 1999-2011 by Lutz Sammer, Jimmy Salmon, Nehal Mistry and
//                                 Pali Rohár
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

/*----------------------------------------------------------------------------
-- Includes
----------------------------------------------------------------------------*/

#include "stratagus.h"

#include "cursor.h"
#include "display.h"
#include "media_detail.h"
#include "media_pack.h"
#include "game.h"
#include "interface.h"
#include "network.h"
#include "online_service.h"
#include "parameters.h"
#include "sound_server.h"
#include "translate.h"
#include "ui.h"
#include "unit.h"
#include "video.h"
#include "widgets.h"

#include <climits>
#include <cmath>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#ifdef USE_BEOS
#include <sys/socket.h>
#endif

#ifndef USE_WIN32
# ifdef DEBUG
#  include <signal.h>
# endif
# include <sys/stat.h>
# include <sys/types.h>
#endif

/*----------------------------------------------------------------------------
--  Declarations
----------------------------------------------------------------------------*/

/*----------------------------------------------------------------------------
--  Variables
----------------------------------------------------------------------------*/

SDL_Window *TheWindow; /// Internal screen
SDL_Renderer *TheRenderer = nullptr; /// Internal screen
SDL_Texture *TheTexture; /// Internal screen
SDL_Surface *TheScreen; /// Internal screen

static SDL_Texture *DetailTexture = nullptr; // owned by TheRenderer
static SDL_Texture *ScanlineTexture = nullptr; // owned by TheRenderer
static SDL_Rect Rects[100];
static int NumRects;

static std::map<int, std::string> Key2Str;
static std::map<std::string, int> Str2Key;

/// Frame length in ms
static double FrameTicks;

/// Target refresh rate for renderer
int RefreshRate = 0;

const EventCallback *Callbacks;

bool IsSDLWindowVisible = true;

/// Just a counter to cache window data on in other places when the size changes
uint8_t SizeChangeCounter = 0;

uint32_t SDL_CUSTOM_KEY_UP;

/**
**  Clean up SDL video resources properly
*/
static void CleanUpVideoSdl()
{
	if (TheWindow) {
		SDL_StopTextInput(TheWindow);
		SDL_SetCursor(SDL_GetDefaultCursor());
		Video.blankCursor.reset();
	}
	if (TheScreen) {
		SDL_DestroySurface(TheScreen);
		TheScreen = nullptr;
	}
	if (TheRenderer) {
		SDL_DestroyRenderer(TheRenderer);
		TheTexture = nullptr; // owned by the renderer
		ScanlineTexture = nullptr;
		DetailTexture = nullptr;
		media::Detail = {};
		TheRenderer = nullptr;
	}
	if (TheWindow) {
		SDL_DestroyWindow(TheWindow);
		TheWindow = nullptr;
	}
	SDL_Quit();
}

/*----------------------------------------------------------------------------
--  Sync
----------------------------------------------------------------------------*/

static int GetRefreshRate()
{
	if (!RefreshRate) {
		const auto display = TheWindow ? SDL_GetDisplayForWindow(TheWindow) : SDL_GetPrimaryDisplay();
		if (const auto *mode = SDL_GetCurrentDisplayMode(display)) {
			RefreshRate = static_cast<int>(mode->refresh_rate + 0.5f);
		}
		if (!RefreshRate) {
			RefreshRate = 60;
		}
	}
	return RefreshRate;
}

/**
**  Initialise video sync.
**  Calculate the length of video frame and any simulation skips.
**
**  @see CyclesPerSecond @see SkipCycles @see SkipFrames @see FrameTicks
*/
void SetVideoSync()
{
	int fps = GetRefreshRate();
	int nativeFps = fps;
	if (fps < CyclesPerSecond) {
		fprintf(stdout, "WARNING: Game speed is faster than monitor refresh rate.\n");
		FrameTicks = 1000.0 / CyclesPerSecond;
	} else {
		FrameTicks = 1000.0 / fps;
	}
	if (TheRenderer) {
		// Keep the timer-based frame limiter when the driver cannot switch vsync.
		SDL_SetRenderVSync(TheRenderer, Video.VSync && !Parameters::Instance.benchmark && fps >= CyclesPerSecond);
	}
	SkipCycles = (static_cast<double>(fps) / CyclesPerSecond) - 1;

	DebugPrint("native fps: %d, render frame skip: %d, game cycle skip: %f\n",
	           nativeFps,
	           Preference.FrameSkip,
	           SkipCycles);
}

/*----------------------------------------------------------------------------
--  Video
----------------------------------------------------------------------------*/

/**
**  Initialize SDLKey to string map
*/
static void InitKey2Str()
{
	Str2Key[_("esc")] = SDLK_ESCAPE;

	if (!Key2Str.empty()) {
		return;
	}

	Key2Str[SDLK_BACKSPACE] = "backspace";
	Key2Str[SDLK_TAB] = "tab";
	Key2Str[SDLK_CLEAR] = "clear";
	Key2Str[SDLK_RETURN] = "return";
	Key2Str[SDLK_PAUSE] = "pause";
	Key2Str[SDLK_ESCAPE] = "escape";
	Key2Str[SDLK_SPACE] = " ";
	Key2Str[SDLK_EXCLAIM] = "!";
	Key2Str[SDLK_DBLAPOSTROPHE] = "\"";
	Key2Str[SDLK_HASH] = "#";
	Key2Str[SDLK_DOLLAR] = "$";
	Key2Str[SDLK_AMPERSAND] = "&";
	Key2Str[SDLK_APOSTROPHE] = "'";
	Key2Str[SDLK_LEFTPAREN] = "(";
	Key2Str[SDLK_RIGHTPAREN] = ")";
	Key2Str[SDLK_ASTERISK] = "*";
	Key2Str[SDLK_PLUS] = "+";
	Key2Str[SDLK_COMMA] = ",";
	Key2Str[SDLK_MINUS] = "-";
	Key2Str[SDLK_PERIOD] = ".";
	Key2Str[SDLK_SLASH] = "/";

	for (int i = SDLK_0; i <= SDLK_9; ++i) {
		Key2Str[i] = std::string(1, static_cast<char>(i));
	}

	Key2Str[SDLK_COLON] = ":";
	Key2Str[SDLK_SEMICOLON] = ";";
	Key2Str[SDLK_LESS] = "<";
	Key2Str[SDLK_EQUALS] = "=";
	Key2Str[SDLK_GREATER] = ">";
	Key2Str[SDLK_QUESTION] = "?";
	Key2Str[SDLK_AT] = "@";
	Key2Str[SDLK_LEFTBRACKET] = "[";
	Key2Str[SDLK_BACKSLASH] = "\\";
	Key2Str[SDLK_RIGHTBRACKET] = "]";
	Key2Str[SDLK_GRAVE] = "`";

	for (int i = SDLK_A; i <= SDLK_Z; ++i) {
		Key2Str[i] = std::string(1, static_cast<char>(i));
	}

	Key2Str[SDLK_DELETE] = "delete";

	for (int i = SDLK_KP_0; i <= SDLK_KP_9; ++i) {
		Key2Str[i] = "kp_" + std::to_string(i - SDLK_KP_0);
	}

	Key2Str[SDLK_KP_PERIOD] = "kp_period";
	Key2Str[SDLK_KP_DIVIDE] = "kp_divide";
	Key2Str[SDLK_KP_MULTIPLY] = "kp_multiply";
	Key2Str[SDLK_KP_MINUS] = "kp_minus";
	Key2Str[SDLK_KP_PLUS] = "kp_plus";
	Key2Str[SDLK_KP_ENTER] = "kp_enter";
	Key2Str[SDLK_KP_EQUALS] = "kp_equals";
	Key2Str[SDLK_UP] = "up";
	Key2Str[SDLK_DOWN] = "down";
	Key2Str[SDLK_RIGHT] = "right";
	Key2Str[SDLK_LEFT] = "left";
	Key2Str[SDLK_INSERT] = "insert";
	Key2Str[SDLK_HOME] = "home";
	Key2Str[SDLK_END] = "end";
	Key2Str[SDLK_PAGEUP] = "pageup";
	Key2Str[SDLK_PAGEDOWN] = "pagedown";

	for (int i = SDLK_F1; i <= SDLK_F15; ++i) {
		Key2Str[i] = "f" + std::to_string(i - SDLK_F1 + 1);
		Str2Key["F" + std::to_string(i - SDLK_F1 + 1)] = i;
	}

	Key2Str[SDLK_HELP] = "help";
	Key2Str[SDLK_PRINTSCREEN] = "print";
	Key2Str[SDLK_SYSREQ] = "sysreq";
	Key2Str[SDLK_PAUSE] = "break";
	Key2Str[SDLK_MENU] = "menu";
	Key2Str[SDLK_POWER] = "power";
	//Key2Str[SDLK_EURO] = "euro";
	Key2Str[SDLK_UNDO] = "undo";
}

/**
**  Initialize the video part for SDL.
*/
void InitVideoSdl()
{
	SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_RESIZABLE;

	if (SDL_WasInit(SDL_INIT_VIDEO) == 0) {
		if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
			ErrorPrint("Couldn't initialize SDL: %s\n", SDL_GetError());
			exit(1);
		}

		SDL_CUSTOM_KEY_UP = SDL_RegisterEvents(1);

		// Clean up on exit
		atexit(CleanUpVideoSdl);

		// If debug is enabled, Stratagus disable SDL Parachute.
		// So we need gracefully handle segfaults and aborts.
#if defined(DEBUG) && !defined(USE_WIN32)
		const auto cleanExit = [](int) {
			// Clean SDL
			CleanUpVideoSdl();
			// Reestablish normal behaviour for next abort call
			signal(SIGABRT, SIG_DFL);
			// Generates a core dump
			abort();
		};
		signal(SIGSEGV, +cleanExit);
		signal(SIGABRT, +cleanExit);
#endif
	}

	if (Video.FullScreen) {
		flags |= SDL_WINDOW_FULLSCREEN;
	}

	if (!Video.Width || !Video.Height) {
		Video.Width = 640;
		Video.Height = 480;
	}
	if (!Video.Depth) {
		Video.Depth = 32;
	}

	const char *win_title = "Stratagus";
	// Set WindowManager Title
	if (!FullGameName.empty()) {
		win_title = FullGameName.c_str();
	} else if (!Parameters::Instance.applicationName.empty()) {
		win_title = Parameters::Instance.applicationName.c_str();
	}

	const char *window_pos = SDL_GetHint("SDL_VIDEO_WINDOW_POS");
	int x = SDL_WINDOWPOS_UNDEFINED;
	int y = SDL_WINDOWPOS_UNDEFINED;
	if (window_pos) {
		std::stringstream ss(window_pos);
		ss >> x;     // X
		ss.ignore(); // skip ","
		ss >> y;     // Y
		printf("[Window Pos] %d,%d\n", x, y);
	}
	// Explicit -W and SetWindowSize overrides win over saved zoom.
	if (!Video.WindowWidth || !Video.WindowHeight) {
		int zoom = 1;
		if (Video.WindowScale != 1) {
			const SDL_Point point{x, y};
			const auto preferred = window_pos ? SDL_GetDisplayForPoint(&point) : 0;
			SDL_Rect work{};
			if (SDL_GetDisplayUsableBounds(preferred ? preferred : SDL_GetPrimaryDisplay(), &work)) {
				zoom = display::WindowMultiplier(Video.Width, Video.Height, work.w, work.h, Video.WindowScale);
			}
		}
		Video.WindowWidth = Video.Width * zoom;
		Video.WindowHeight = Video.Height * zoom;
	}
	TheWindow = SDL_CreateWindow(win_title, Video.WindowWidth, Video.WindowHeight, flags);
	if (TheWindow == nullptr) {
		ErrorPrint("Couldn't set %dx%dx%d video mode: %s\n",
		           Video.Width,
		           Video.Height,
		           Video.Depth,
		           SDL_GetError());
		exit(1);
	}
	if (window_pos) {
		SDL_SetWindowPosition(TheWindow, x, y);
	}
	SDL_StartTextInput(TheWindow);

	// A command line or environment override takes precedence, including
	// an explicit "-R auto". A saved preference may outlive the hardware.
	const char *driver = SDL_GetHint(SDL_HINT_RENDER_DRIVER);
	if (!driver && !Video.PreferredRenderer.empty()) {
		TheRenderer = SDL_CreateRenderer(TheWindow, Video.PreferredRenderer.c_str());
		if (!TheRenderer) {
			fprintf(stderr, "Saved renderer '%s' unavailable: %s. Trying automatic selection.\n",
			        Video.PreferredRenderer.c_str(), SDL_GetError());
		}
	}
	if (!TheRenderer) {
		TheRenderer = SDL_CreateRenderer(TheWindow, driver && *driver ? driver : nullptr);
	}
	if (!TheRenderer) {
		ErrorPrint("Couldn't create renderer '%s': %s\n", driver && *driver ? driver : "auto", SDL_GetError());
		fprintf(stderr, "Available SDL render drivers:");
		for (int i = 0; i < SDL_GetNumRenderDrivers(); ++i) {
			fprintf(stderr, " %s", SDL_GetRenderDriver(i));
		}
		fprintf(stderr, "\n");
		exit(1);
	}
	const char *name = SDL_GetRendererName(TheRenderer);
	printf("[Renderer] %s\n", name);
	SDL_SetRenderDrawColor(TheRenderer, 0, 0, 0, 255);
	if (!Video.ResizeScreen(Video.Width, Video.Height)) {
		ErrorPrint("Couldn't create video surface: %s\n", SDL_GetError());
		exit(1);
	}
	if (SDL_strcmp(name, "opengl") == 0 && SDL_GL_GetCurrentContext()) {
		LoadShaderExtensions();
	}

#if !defined(USE_WIN32) && !defined(USE_MAEMO)
		std::string FullGameNameL = FullGameName;
		for (size_t i = 0; i < FullGameNameL.size(); ++i) {
			FullGameNameL[i] = tolower(FullGameNameL[i]);
		}

		std::string ApplicationName = Parameters::Instance.applicationName;
		std::string ApplicationNameL = ApplicationName;
		for (auto& c : ApplicationNameL) {
			c = tolower(c);
		}

		std::vector<fs::path> pixmaps
		{
			fs::path(PIXMAPS) / (FullGameName + ".png"),
			fs::path(PIXMAPS) / (FullGameNameL + ".png"),
			fs::path("/usr/share/pixmaps") / (FullGameName + ".png"),
			fs::path("/usr/share/pixmaps") / (FullGameNameL + ".png"),
			fs::path(PIXMAPS) / (ApplicationName + ".png"),
			fs::path(PIXMAPS) / (ApplicationNameL + ".png"),
			fs::path("/usr/share/pixmaps") / (ApplicationName + ".png"),
			fs::path("/usr/share/pixmaps") / (ApplicationNameL + ".png"),
			fs::path(PIXMAPS) / "Stratagus.png",
			fs::path(PIXMAPS) / "stratagus.png",
			fs::path("/usr/share/pixmaps/Stratagus.png"),
			fs::path("/usr/share/pixmaps/stratagus.png")
		};

		std::shared_ptr<CGraphic> g;
		SDL_Surface *icon = nullptr;

		for (const auto &p : pixmaps) {
			if (fs::exists(p)) {
				g = CGraphic::New(p.u8string());
				g->Load();
				icon = g->getSurface();
				if (icon) { break; }
			}
		}
		if (icon) {
			SDL_SetWindowIcon(TheWindow, icon);
		}
#endif
	Video.FullScreen = (SDL_GetWindowFlags(TheWindow) & SDL_WINDOW_FULLSCREEN) != 0;

	// SDL cursors require a whole number of bytes per row.
	const Uint8 emptyCursor[] = {0};
	Video.blankCursor.reset(SDL_CreateCursor(emptyCursor, emptyCursor, 8, 1, 0, 0));
	if (Video.blankCursor) {
		SDL_SetCursor(Video.blankCursor.get());
	}

	InitKey2Str();

	ColorBlack = Video.MapRGB(TheScreen->format, 0, 0, 0);
	ColorDarkGreen = Video.MapRGB(TheScreen->format, 48, 100, 4);
	ColorLightBlue = Video.MapRGB(TheScreen->format, 52, 113, 166);
	ColorBlue = Video.MapRGB(TheScreen->format, 0, 0, 252);
	ColorOrange = Video.MapRGB(TheScreen->format, 248, 140, 20);
	ColorWhite = Video.MapRGB(TheScreen->format, 252, 248, 240);
	ColorLightGray = Video.MapRGB(TheScreen->format, 192, 192, 192);
	ColorGray = Video.MapRGB(TheScreen->format, 128, 128, 128);
	ColorDarkGray = Video.MapRGB(TheScreen->format, 64, 64, 64);
	ColorRed = Video.MapRGB(TheScreen->format, 252, 0, 0);
	ColorGreen = Video.MapRGB(TheScreen->format, 0, 252, 0);
	ColorYellow = Video.MapRGB(TheScreen->format, 252, 252, 0);

	UI.MouseWarpPos.x = UI.MouseWarpPos.y = -1;
}

/**
**  Invalidate some area
**
**  @param x  screen pixel X position.
**  @param y  screen pixel Y position.
**  @param w  width of rectangle in pixels.
**  @param h  height of rectangle in pixels.
*/
void InvalidateArea(int x, int y, int w, int h)
{
	Assert(NumRects != sizeof(Rects) / sizeof(*Rects));
	Assert(x >= 0 && y >= 0 && x + w <= Video.Width && y + h <= Video.Height);
	Rects[NumRects].x = x;
	Rects[NumRects].y = y;
	Rects[NumRects].w = w;
	Rects[NumRects].h = h;
	++NumRects;
}

/**
**  Invalidate whole window
*/
void Invalidate()
{
	Rects[0].x = 0;
	Rects[0].y = 0;
	Rects[0].w = Video.Width;
	Rects[0].h = Video.Height;
	NumRects = 1;
}

static bool isTextInput(int key) {
	return key >= 32 && key <= 128 && !(KeyModifiers & (ModifierAlt | ModifierControl | ModifierSuper));
}

/**
**  Handle interactive input event.
**
**  @param callbacks  Callback structure for events.
**  @param event      SDL event structure pointer.
*/
static void SdlDoEvent(const EventCallback &callbacks, SDL_Event &event)
{
	unsigned int keysym = 0;

	// SDL3 no longer maps mouse events to the renderer's logical coordinates.
	if (event.type >= SDL_EVENT_MOUSE_MOTION && event.type <= SDL_EVENT_MOUSE_WHEEL) {
		SDL_ConvertEventToRenderCoordinates(TheRenderer, &event);
	}

	switch (event.type) {
		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP: {
			const auto ticks = SDL_GetTicks();
			event.button.y = static_cast<int>(std::floor(event.button.y / Video.VerticalPixelSize + 0.5));
			// SDL can deliver a button event without a preceding motion event.
			// Use the same logical coordinates as motion before hit testing.
			const PixelPos pos(static_cast<int>(event.button.x), static_cast<int>(event.button.y));
			if (callbacks.MouseMoved == HandleMouseMove && pos != CursorScreenPos) {
				InputMouseMove(callbacks, ticks, pos.x, pos.y);
			}
			if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
				InputMouseButtonPress(callbacks, ticks, event.button.button);
			} else {
				InputMouseButtonRelease(callbacks, ticks, event.button.button);
			}
			break;
		}
		case SDL_EVENT_MOUSE_MOTION:
			event.motion.y = static_cast<int>(std::floor(event.motion.y / Video.VerticalPixelSize + 0.5));
			InputMouseMove(callbacks, SDL_GetTicks(), static_cast<int>(event.motion.x), static_cast<int>(event.motion.y));
			break;

		case SDL_EVENT_MOUSE_WHEEL:
			{   // similar to Squeak, we fabricate Ctrl+Alt+PageUp/Down for wheel events
				SDL_Keycode key = event.wheel.y > 0 ? SDLK_PAGEUP : SDLK_PAGEDOWN;
				SDL_Event event;
				SDL_zero(event);
				event.type = SDL_EVENT_KEY_DOWN;
				event.key.key = SDLK_LCTRL;
				SDL_PushEvent(&event);
				SDL_zero(event);
				event.type = SDL_EVENT_KEY_DOWN;
				event.key.key = SDLK_LALT;
				SDL_PushEvent(&event);
				SDL_zero(event);
				event.type = SDL_EVENT_KEY_DOWN;
				event.key.key = key;
				SDL_PushEvent(&event);
				SDL_zero(event);
				event.type = SDL_EVENT_KEY_UP;
				event.key.key = key;
				SDL_PushEvent(&event);
				SDL_zero(event);
				event.type = SDL_EVENT_KEY_UP;
				event.key.key = SDLK_LALT;
				SDL_PushEvent(&event);
				SDL_zero(event);
				event.type = SDL_EVENT_KEY_UP;
				event.key.key = SDLK_LCTRL;
				SDL_PushEvent(&event);
			}
			break;

		case SDL_EVENT_WINDOW_RESIZED:
		case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
			if (Video.IntegerScaling) {
				Video.RefreshPresentation();
			}
			++SizeChangeCounter;
			Invalidate();
			break;

		case SDL_EVENT_WINDOW_MOUSE_ENTER:
		case SDL_EVENT_WINDOW_MOUSE_LEAVE: {
			static bool inMainWindow = true;
			if (inMainWindow && event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE) {
				InputMouseExit(callbacks, SDL_GetTicks());
			}
			inMainWindow = event.type == SDL_EVENT_WINDOW_MOUSE_ENTER;
			break;
		}

		case SDL_EVENT_WINDOW_FOCUS_GAINED:
		case SDL_EVENT_WINDOW_FOCUS_LOST: {
			if (!IsNetworkGame() && Preference.PauseOnLeave) {
				static bool resumeOnFocus = false;
				if (IsSDLWindowVisible && event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
					IsSDLWindowVisible = false;
					resumeOnFocus = !GamePaused;
					GamePaused = true;
				} else if (!IsSDLWindowVisible && event.type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
					IsSDLWindowVisible = true;
					if (resumeOnFocus) {
						GamePaused = false;
						resumeOnFocus = false;
					}
				}
			}
			break;
		}

		case SDL_EVENT_TEXT_INPUT:
		{
			const char *text = event.text.text;
			if (text && isTextInput((uint8_t) text[0])) {
				// we only accept US-ascii chars for now
				char lastKey = text[0];
				InputKeyButtonPress(callbacks, SDL_GetTicks(), lastKey, lastKey);
				// fabricate a keyup event for later
				SDL_Event event;
				SDL_zero(event);
				event.type = SDL_CUSTOM_KEY_UP;
				event.user.code = lastKey;
				SDL_PushEvent(&event);
			}
			break;
		}

		case SDL_EVENT_KEY_DOWN:
			keysym = event.key.key;
			if (!isTextInput(keysym)) {
				// only report non-printing keys here, the characters will be reported with the textinput event
				InputKeyButtonPress(callbacks, SDL_GetTicks(), keysym, keysym < 128 ? keysym : 0);
			}
			break;

		case SDL_EVENT_KEY_UP:
			keysym = event.key.key;
			if (!isTextInput(keysym)) {
				// only report non-printing keys here, the characters will be reported with the textinput event
				InputKeyButtonRelease(callbacks, SDL_GetTicks(), keysym, keysym < 128 ? keysym : 0);
			}
			break;

		case SDL_EVENT_QUIT:
			Exit(0);
			break;

		default:
			if (event.type == SDL_CUSTOM_KEY_UP) {
				char key = static_cast<char>(event.user.code);
				InputKeyButtonRelease(callbacks, SDL_GetTicks(), key, key);
			}
			break;
	}

	if (&callbacks == GetCallbacks()) {
		handleInput(&event);
	}
}

/**
**  Set the current callbacks
*/
void SetCallbacks(const EventCallback *callbacks)
{
	Callbacks = callbacks;
}

/**
**  Get the current callbacks
*/
const EventCallback *GetCallbacks()
{
	return Callbacks;
}

/**
**  Wait for interactive input event for one frame.
**
**  Handles system events, joystick, keyboard, mouse.
**  Handles the network messages.
**  Handles the sound queue.
**
**  All events available are fetched. Sound and network only if available.
**  Returns if the time for one frame is over.
*/
void WaitEventsOneFrame()
{
	DispatchSoundCallbacks();
	Uint32 ticks = SDL_GetTicks();
	if (ticks > NextFrameTicks) { // We are too slow :(
		++SlowFrameCounter;
	}

	InputMouseTimeout(*GetCallbacks(), ticks);
	InputKeyTimeout(*GetCallbacks(), ticks);
	CursorAnimate(ticks);

	int interrupts = Parameters::Instance.benchmark;

	for (;;) {
		// Time of frame over? This makes the CPU happy. :(
		ticks = SDL_GetTicks();
		if (!interrupts && ticks < NextFrameTicks) {
			SDL_Delay(NextFrameTicks - ticks);
			ticks = SDL_GetTicks();
		}
		while (ticks >= (unsigned long)(NextFrameTicks)) {
			++interrupts;
			NextFrameTicks += FrameTicks;
		}

		SDL_Event event[1];
		const int i = SDL_PollEvent(event);
		if (i) { // Handle SDL event
			SdlDoEvent(*GetCallbacks(), *event);
		}

		// Network
		int s = 0;
		if (IsNetworkGame()) {
			s = NetworkFildes.HasDataToRead(0);
			if (s > 0) {
				if (GetCallbacks()->NetworkEvent) {
					GetCallbacks()->NetworkEvent();
				}
			}
		}

		// Online session
		OnlineContextHandler->doOneStep();

		// No more input and time for frame over: return
		if (!i && s <= 0 && interrupts) {
			break;
		}
	}
	handleInput(nullptr);

	if (SkipGameCycle < 0) {
		SkipGameCycle += SkipCycles;
	} else {
		SkipGameCycle--;
	}
}

/**
**  Realize video memory.
*/

static Uint32 LastTick = 0;

static void RenderBenchmarkOverlay()
{
	int RefreshRate = GetRefreshRate();
	// show a bar representing fps, where the entire bar is the max refresh rate of attached displays
	Uint32 nextTick = SDL_GetTicks();
	Uint32 frameTime = nextTick - LastTick;
	int fps = std::min(RefreshRate, static_cast<int>(frameTime > 0 ? (1000.0 / frameTime) : 0));
	LastTick = nextTick;

	// draw the full bar
	SDL_SetRenderDrawColor(TheRenderer, 255, 0, 0, 255);
	SDL_FRect frame = {Video.Width - 10.f, 2, 8, static_cast<float>(RefreshRate)};
	SDL_RenderRect(TheRenderer, &frame);

	// draw the inner fps gage
	SDL_SetRenderDrawColor(TheRenderer, 0, 255, 0, 255);
	SDL_FRect bar = {Video.Width - 8.f, 2.f + RefreshRate - fps, 4, static_cast<float>(fps)};
	SDL_RenderFillRect(TheRenderer, &bar);

	SDL_SetRenderDrawColor(TheRenderer, 0, 0, 0, 255);
}

// Allocate the extra plane only when a pack is active and the display
// can show more samples than the logical framebuffer. Re-evaluate after
// presentation to follow window size and fullscreen changes.
void BeginDetailFrame()
{
	SDL_FRect rect{};
	const bool high = media::LocalPack.enabled(media::Kind::Textures) && TheRenderer && TheScreen
	                  && SDL_GetRenderLogicalPresentationRect(TheRenderer, &rect)
	                  && rect.w > TheScreen->w && rect.h > TheScreen->h;
	media::Detail.begin(high ? TheScreen : nullptr);
}

static SDL_Texture *UploadDetail()
{
	if (!media::Detail.watches(TheScreen)) return nullptr;
	const int width = 2 * TheScreen->w;
	const int height = 2 * TheScreen->h;
	if (!DetailTexture || DetailTexture->w != width || DetailTexture->h != height) {
		if (DetailTexture) SDL_DestroyTexture(DetailTexture);
		DetailTexture = SDL_CreateTexture(TheRenderer, TheScreen->format, SDL_TEXTUREACCESS_STREAMING, width, height);
	}
	if (!DetailTexture || !SDL_SetTextureScaleMode(DetailTexture, display::ScaleMode(Video.ScaleQuality))
	    || !SDL_SetTextureBlendMode(DetailTexture, SDL_BLENDMODE_NONE)) {
		return nullptr;
	}
	void *pixels = nullptr;
	int stride = 0;
	if (!SDL_LockTexture(DetailTexture, nullptr, &pixels, &stride)) return nullptr;
	media::Detail.compose(pixels, stride, display::ParseTone(Video.ToneName));
	SDL_UnlockTexture(DetailTexture);
	return DetailTexture;
}

// Tone adjustments operate on a copy at upload, including in software mode.
static bool UploadPixels(SDL_Texture *texture, const void *pixels, int pitch)
{
	if (Video.ToneName == "original") {
		return SDL_UpdateTexture(texture, nullptr, pixels, pitch);
	}
	void *dst = nullptr;
	int stride = 0;
	if (!SDL_LockTexture(texture, nullptr, &dst, &stride)) {
		return SDL_UpdateTexture(texture, nullptr, pixels, pitch);
	}
	display::Adjust(pixels, pitch, dst, stride, texture->w, texture->h, display::ParseTone(Video.ToneName));
	SDL_UnlockTexture(texture);
	return true;
}

// A single translucent stripe per logical row, drawn after scaling. Avoid
// moire and dimming at 1x or below, including during live window resizes.
static void DrawScanlines()
{
	SDL_FRect rect{};
	if (!Video.Scanlines || !SDL_GetRenderLogicalPresentationRect(TheRenderer, &rect)
	    || !display::ShowScanlines(true, Video.Height, rect.h)) {
		return;
	}
	const int height = Video.Height * 2;
	if (!ScanlineTexture || ScanlineTexture->h != height) {
		sdl::TexturePtr lines{SDL_CreateTexture(TheRenderer, SDL_PIXELFORMAT_ARGB8888,
		                                      SDL_TEXTUREACCESS_STATIC, 1, height)};
		if (!lines || !SDL_SetTextureScaleMode(lines.get(), SDL_SCALEMODE_NEAREST)
		    || !SDL_SetTextureBlendMode(lines.get(), SDL_BLENDMODE_BLEND)) {
			return;
		}
		std::vector<Uint32> pixels(height);
		for (int y = 1; y < height; y += 2) {
			pixels[y] = 0x30000000u;
		}
		if (!SDL_UpdateTexture(lines.get(), nullptr, pixels.data(), sizeof(Uint32))) {
			return;
		}
		if (ScanlineTexture) {
			SDL_DestroyTexture(ScanlineTexture);
		}
		ScanlineTexture = lines.release();
	}
	SDL_RenderTexture(TheRenderer, ScanlineTexture, nullptr, nullptr);
}

void RealizeVideoMemory()
{
	++FrameCounter;
	if (Preference.FrameSkip && (FrameCounter & Preference.FrameSkip)) {
		BeginDetailFrame();
		return;
	}
	if (NumRects) {
		auto *frame = UploadDetail();
		if (!frame && !UploadPixels(TheTexture, TheScreen->pixels, TheScreen->pitch)) {
			ErrorPrint("Video upload failed: %s\n", SDL_GetError());
		}
		if (!frame) frame = TheTexture;
		if (!RenderWithShader(TheRenderer, TheWindow, frame)) {
			SDL_RenderClear(TheRenderer);
			SDL_RenderTexture(TheRenderer, frame, nullptr, nullptr);
		}
		DrawScanlines();
		if (Parameters::Instance.benchmark) {
			RenderBenchmarkOverlay();
		}
		SDL_RenderPresent(TheRenderer);
		NumRects = 0;
		BeginDetailFrame();
	}
	if (!Preference.HardwareCursor) {
		HideCursor();
	}
}

/**
**  Lock the screen for write access.
*/
void SdlLockScreen()
{
	if (SDL_MUSTLOCK(TheScreen)) {
		SDL_LockSurface(TheScreen);
	}
}

/**
**  Unlock the screen for write access.
*/
void SdlUnlockScreen()
{
	if (SDL_MUSTLOCK(TheScreen)) {
		SDL_UnlockSurface(TheScreen);
	}
}

/**
**  Convert a SDLKey to a string
*/
const char *SdlKey2Str(int key)
{
	return Key2Str[key].c_str();
}

/**
**  Convert a string to SDLKey
*/
int Str2SdlKey(const char *str)
{
	InitKey2Str();

	for (auto &[sdlkey, s] : Key2Str) {
		if (!strcasecmp(str, s.c_str())) {
			return sdlkey;
		}
	}
	for (auto &[s, sdlkey] : Str2Key) {
		if (!strcasecmp(str, s.c_str())) {
			return sdlkey;
		}
	}
	return 0;
}

/**
**  Check if the mouse is grabbed
*/
bool SdlGetGrabMouse()
{
	return SDL_GetWindowMouseGrab(TheWindow);
}

/**
**  Toggle grab mouse.
**
**  @param mode  Wanted mode, 1 grab, -1 not grab, 0 toggle.
*/
void ToggleGrabMouse(int mode)
{
	bool grabbed = SdlGetGrabMouse();

	if (mode <= 0 && grabbed) {
		SDL_SetWindowMouseGrab(TheWindow, false);
	} else if (mode >= 0 && !grabbed) {
		SDL_SetWindowMouseGrab(TheWindow, true);
	}
}

/**
**  Toggle full screen mode.
*/
void ToggleFullScreen()
{
	if (!TheWindow) { // don't bother if there's no surface.
		return;
	}
	const bool fullScreen = (SDL_GetWindowFlags(TheWindow) & SDL_WINDOW_FULLSCREEN) != 0;
	if (SDL_SetWindowFullscreen(TheWindow, !fullScreen)) {
		SDL_SyncWindow(TheWindow);
		Video.FullScreen = (SDL_GetWindowFlags(TheWindow) & SDL_WINDOW_FULLSCREEN) != 0;
		Video.RefreshPresentation();
		Invalidate();
	}
}

//@}
