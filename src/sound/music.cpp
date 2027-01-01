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
/**@name music.cpp - Background music support */
//
//      (c) Copyright 2002-2006 by Lutz Sammer, Nehal Mistry, and Jimmy Salmon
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

#include "sound_server.h"
#include "script.h"

#include <SDL3/SDL.h>
#include <atomic>

/*----------------------------------------------------------------------------
-- Declaration
----------------------------------------------------------------------------*/

#define SoundFrequency 44100 // sample rate of dsp

/*----------------------------------------------------------------------------
-- Variables
----------------------------------------------------------------------------*/

// Only the main thread may call Lua. Both the SDL mixer and the Windows
// MIDI player can signal completion from a worker thread.
static std::atomic<bool> MusicFinishedEventQueued = false;
static std::atomic<bool> IsCallbackEnabled = false;

/*----------------------------------------------------------------------------
-- Functions
----------------------------------------------------------------------------*/

/**
**  Check if music is finished and play the next song
*/
void DispatchMusicFinished()
{
	if (MusicFinishedEventQueued.exchange(false) && SoundEnabled() && IsMusicEnabled() && !IsMusicPlaying()) {
		lua_getglobal(Lua, "MusicStopped");
		if (!lua_isfunction(Lua, -1)) {
			ErrorPrint("No MusicStopped function in Lua\n");
		} else {
			DebugPrint("Calling MusicStopped callback at %lu\n", static_cast<unsigned long>(SDL_GetTicks()));
			LuaCall(0, 1);
		}
	}
}

/**
**  Init music
*/
void InitMusic()
{
	CallbackMusicEnable();
#ifdef USE_FLUIDSYNTH
	InitFluidSynth();
#endif
}

void CallbackMusicEnable() {
	IsCallbackEnabled = true;
}

void CallbackMusicDisable() {
	IsCallbackEnabled = false;
	MusicFinishedEventQueued = false;
}

void CallbackMusicTrigger() {
	if (IsCallbackEnabled) {
		MusicFinishedEventQueued = true;
	}
}

//@}
