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
/**@name movie.cpp - Movie playback functions. */
//
//      (c) Copyright 2005-2011 by Nehal Mistry, Jimmy Salmon and Pali Rohár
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

#if defined(USE_THEORA) && defined(USE_VORBIS)

/*----------------------------------------------------------------------------
-- Includes
----------------------------------------------------------------------------*/

#include <cstdlib>

#include <vorbis/codec.h>
#include <vorbis/vorbisfile.h>
#include <theora/theora.h>

#include "stratagus.h"

#include "movie.h"
#include "display.h"

#include "iolib.h"
#include "network.h"
#include "sound.h"
#include "sound_server.h"
#include "video.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_endian.h>

/*----------------------------------------------------------------------------
--  Defines
----------------------------------------------------------------------------*/

/*----------------------------------------------------------------------------
--  Variables
----------------------------------------------------------------------------*/

extern SDL_Surface *TheScreen;
static bool MovieStop;

/*----------------------------------------------------------------------------
--  Functions
----------------------------------------------------------------------------*/

static bool OggGetNextPage(ogg_page &page, ogg_sync_state &sync, CFile &f)
{
	while (ogg_sync_pageout(&sync, &page) != 1) {
		// need more bytes
		char *buf = ogg_sync_buffer(&sync, 4096);
		const int bytes = f.read(buf, 4096);
		if (!bytes || ogg_sync_wrote(&sync, bytes)) {
			return false;
		}
	}
	return true;
}

static bool OggInit(CFile &f, OggData &data)
{
	unsigned magic;
	f.read(&magic, sizeof(magic));
	if (SDL_Swap32LE(magic) != 0x5367674F) { // "OggS" in ASCII
		return false;
	}
	f.seek(0, SEEK_SET);

	ogg_sync_init(&data.sync);

	vorbis_info_init(&data.vinfo);
	vorbis_comment_init(&data.vcomment);

	theora_info_init(&data.tinfo);
	theora_comment_init(&data.tcomment);

	ogg_packet packet;
	int num_theora = 0;
	int num_vorbis = 0;
	while (true) {
		ogg_stream_state test;

		if (!OggGetNextPage(data.page, data.sync, f)) {
			return false;
		}

		if (!ogg_page_bos(&data.page)) {
			if (num_vorbis) {
				ogg_stream_pagein(&data.astream, &data.page);
			}
			if (num_theora) {
				ogg_stream_pagein(&data.vstream, &data.page);
			}
			break;
		}

		ogg_stream_init(&test, ogg_page_serialno(&data.page));
		ogg_stream_pagein(&test, &data.page);

		// initial codec headers
		while (ogg_stream_packetout(&test, &packet) == 1) {
			if (theora_decode_header(&data.tinfo, &data.tcomment, &packet) >= 0) {
				memcpy(&data.vstream, &test, sizeof(test));
				++num_theora;
			} else
				if (!vorbis_synthesis_headerin(&data.vinfo, &data.vcomment, &packet)) {
					memcpy(&data.astream, &test, sizeof(test));
					++num_vorbis;
				} else {
					ogg_stream_clear(&test);
				}
		}
	}

	data.audio = num_vorbis;
	data.video = num_theora;

	// remainint codec headers
	while ((num_vorbis && num_vorbis < 3)
		   || (num_theora && num_theora < 3)) {
		int ret = 0;
		// are we in the theora page ?
		while (num_theora && num_theora < 3 &&
			   (ret = ogg_stream_packetout(&data.vstream, &packet))) {
			if (ret < 0) {
				return false;
			}
			if (theora_decode_header(&data.tinfo, &data.tcomment, &packet)) {
				return false;
			}
			++num_theora;
		}

		// are we in the vorbis page ?
		while (num_vorbis && num_vorbis < 3 &&
			   (ret = ogg_stream_packetout(&data.astream, &packet))) {
			if (ret < 0) {
				return false;
			}
			if (vorbis_synthesis_headerin(&data.vinfo, &data.vcomment, &packet)) {
				return false;
			}
			++num_vorbis;
		}

		if (!OggGetNextPage(data.page, data.sync, f)) {
			break;
		}

		if (num_vorbis) {
			ogg_stream_pagein(&data.astream, &data.page);
		}
		if (num_theora) {
			ogg_stream_pagein(&data.vstream, &data.page);
		}
	}

	if (num_vorbis) {
		vorbis_synthesis_init(&data.vdsp, &data.vinfo);
		vorbis_block_init(&data.vdsp, &data.vblock);
	} else {
		vorbis_info_clear(&data.vinfo);
		vorbis_comment_clear(&data.vcomment);
	}

	if (num_theora) {
		theora_decode_init(&data.tstate, &data.tinfo);
		data.tstate.internal_encode = nullptr;  // needed for a bug in libtheora (fixed in next release)
	} else {
		theora_info_clear(&data.tinfo);
		theora_comment_clear(&data.tcomment);
	}

	return num_vorbis || num_theora;
}

static void OggFree(OggData *data)
{
	if (data == nullptr) {
		return;
	}
	if (data->audio) {
		ogg_stream_clear(&data->astream);
		vorbis_block_clear(&data->vblock);
		vorbis_dsp_clear(&data->vdsp);
		vorbis_comment_clear(&data->vcomment);
		vorbis_info_clear(&data->vinfo);
	}
	if (data->video) {
		ogg_stream_clear(&data->vstream);
		theora_comment_clear(&data->tcomment);
		theora_info_clear(&data->tinfo);
		theora_clear(&data->tstate);
	}
	ogg_sync_clear(&data->sync);
}

// The decoded planes include the encoder's macroblock padding. Upload only
// the visible rectangle, including the chroma offset for 4:2:0 video.
static bool UploadTheora(OggData &data, SDL_Texture &overlay)
{
	yuv_buffer frame{};
	const auto &info = data.tinfo;
	if (theora_decode_YUVout(&data.tstate, &frame) != 0 || info.pixelformat != OC_PF_420
	    || info.offset_x + info.frame_width > static_cast<unsigned>(frame.y_width)
	    || info.offset_y + info.frame_height > static_cast<unsigned>(frame.y_height)) {
		return SDL_SetError("Invalid or unsupported Theora frame");
	}
	const int x = static_cast<int>(info.offset_x);
	const int y = static_cast<int>(info.offset_y);
	const auto uv = (y / 2) * frame.uv_stride + x / 2;
	return SDL_UpdateYUVTexture(&overlay, nullptr,
	                            frame.y + y * frame.y_stride + x, frame.y_stride,
	                            frame.u + uv, frame.uv_stride, frame.v + uv, frame.uv_stride);
}

static void OutputTheora(OggData &data, SDL_Texture &overlay, const SDL_FRect &rect)
{
	if (!UploadTheora(data, overlay)) {
		return;
	}
	SDL_RenderClear(TheRenderer);
	SDL_RenderTexture(TheRenderer, &overlay, nullptr, &rect);
	SDL_RenderPresent(TheRenderer);
}

/**
**  Process Ogg data
*/
static bool TheoraProcessData(OggData &data)
{
	ogg_packet packet;

	while (true) {
		if (ogg_stream_packetout(&data.vstream, &packet) != 1) {
			if (!OggGetNextPage(data.page, data.sync, *data.File)) {
				// EOF
				return false;
			}
			ogg_stream_pagein(&data.vstream, &data.page);
		} else {
			theora_decode_packetin(&data.tstate, &packet);
			return true;
		}
	}
}


/**
**  Play a video file.
**
**  @param name   Filename of movie file.
**
**  @return       Non-zero if file isn't a supported movie.
*/
int PlayMovie(const std::string &name)
{
	const int videoWidth  = Video.Width;
	const int videoHeight = Video.Height;
	const std::string filename = LibraryFileName(name);

	CFile f;
	if (f.open(filename.c_str(), CL_OPEN_READ) == -1) {
		ErrorPrint("Can't open file '%s'\n", name.c_str());
		return 0;
	}

	OggData data{};
	if (!OggInit(f, data) || !data.video) {
		OggFree(&data);
		f.close();
		return -1;
	}

	data.File = &f;
	const auto &info = data.tinfo;
	const SDL_FRect rect = display::FitMovie(videoWidth, videoHeight, Video.VerticalPixelSize,
	                                        info.frame_width, info.frame_height,
	                                        Video.MovieAspect ? info.aspect_numerator : 1,
	                                        Video.MovieAspect ? info.aspect_denominator : 1);

	sdl::TexturePtr yuv_overlay{SDL_CreateTexture(TheRenderer,
	                                               SDL_PIXELFORMAT_YV12,
	                                               SDL_TEXTUREACCESS_STREAMING,
	                                               data.tinfo.frame_width,
	                                               data.tinfo.frame_height)};

	if (yuv_overlay == nullptr) {
		ErrorPrint("SDL_CreateTexture: %s\n", SDL_GetError());
		ErrorPrint(
			"SDL_CreateTexture: %dx%d\n", data.tinfo.frame_width, data.tinfo.frame_height);
		OggFree(&data);
		f.close();
		return -1;
	}

	// Present the first frame before starting sound and the playback clock.
	// Some backends compile the YUV pipeline on the first draw.
	Video.ClearScreen();
	Invalidate();
	SDL_SetRenderDrawColor(TheRenderer, 0, 0, 0, 255);
	if (!TheoraProcessData(data)) {
		OggFree(&data);
		f.close();
		return -1;
	}
	OutputTheora(data, *yuv_overlay, rect);

	StopMusic();
	const int prevMusicVolume = GetMusicVolume();
	SetMusicVolume(GetEffectsVolume());
	const bool playingAudio = data.audio && PlayMusic(filename) == 0;
	CallbackMusicDisable();

	EventCallback callbacks;

	callbacks.ButtonPressed = [](unsigned) { MovieStop = true; };
	callbacks.ButtonReleased = [](unsigned) {};
	callbacks.MouseMoved = [](const PixelPos &) {};
	callbacks.MouseExit = []() {};
	callbacks.KeyPressed = [](unsigned, unsigned) { MovieStop = true; };
	callbacks.KeyReleased = [](unsigned, unsigned) {};
	callbacks.KeyRepeated = [](unsigned, unsigned) {};
	callbacks.NetworkEvent = NetworkEvent;

	const EventCallback *old_callbacks = GetCallbacks();
	SetCallbacks(&callbacks);

	MovieStop = false;
	const Uint64 start_ticks = SDL_GetTicks();
	while (!MovieStop) {
		// Theora reports the end of the current frame. Hold that picture
		// until its next boundary, including the final frame of the film.
		const auto end = theora_granule_time(&data.tstate, data.tstate.granulepos) * 1000;
		while (!MovieStop && SDL_GetTicks() - start_ticks < end) {
			WaitEventsOneFrame();
		}
		if (MovieStop || !TheoraProcessData(data)) {
			break;
		}
		if (SDL_GetTicks() - start_ticks <= end + 100) {
			OutputTheora(data, *yuv_overlay, rect);
		}
	}

	// Some clips have a short audio tail after the last video frame.
	// Keep accepting skip input and bound the wait for a stalled mixer.
	const Uint64 tail = SDL_GetTicks();
	while (!MovieStop && playingAudio && IsMusicPlaying() && SDL_GetTicks() - tail < 1000) {
		WaitEventsOneFrame();
	}

	StopMusic();
	SetMusicVolume(prevMusicVolume);
	yuv_overlay.reset();
	CallbackMusicEnable();

	OggFree(&data);
	f.close();

	SetCallbacks(old_callbacks);

	return 0;
}

Movie::~Movie()
{
	if (mSurface != nullptr) {
		SDL_DestroySurface(mSurface);
	}
	if (data != nullptr) {
		OggFree(data.get());
	}
}

// Render embedded cinematics into a dedicated target. The main window can
// be letterboxed or resized while this fixed-size UI image is playing.
static void RenderToSurface(SDL_Surface &surface, SDL_Texture *overlay, SDL_Texture *target, OggData &data)
{
	SDL_Texture *previous = SDL_GetRenderTarget(TheRenderer);
	sdl::SurfacePtr frame;
	if (UploadTheora(data, *overlay) && SDL_SetRenderTarget(TheRenderer, target)) {
		if (SDL_RenderTexture(TheRenderer, overlay, nullptr, nullptr)) {
			frame.reset(SDL_RenderReadPixels(TheRenderer, nullptr));
		}
		SDL_SetRenderTarget(TheRenderer, previous);
	}
	if (!frame || !SDL_BlitSurface(frame.get(), nullptr, &surface, nullptr)) {
		ErrorPrint("Could not read video frame: %s\n", SDL_GetError());
		SDL_FillSurfaceRect(&surface, nullptr, 0);
	}
}

bool Movie::Load(const std::string &name, int w, int h)
{
	const std::string filename = LibraryFileName(name);

	f = std::make_unique<CFile>();
	if (f->open(filename.c_str(), CL_OPEN_READ) == -1) {
		ErrorPrint("Can't open file '%s'\n", name.c_str());
		return false;
	}

	frameTarget.reset(SDL_CreateTexture(TheRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h));
	mSurface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ARGB8888);
	if (!frameTarget || !mSurface) {
		ErrorPrint("Couldn't create video frame: %s\n", SDL_GetError());
		f->close();
		return false;
	}

	return true;
}

SDL_Surface *Movie::getSurface() const /* override */
{
	if (data == nullptr) {
		data = std::make_unique<OggData>();
		if (!OggInit(*f, *data) || !data->video) {
			OggFree(data.get());
			data.reset();
			f->close();
			ErrorPrint("Could not init OggData or not a video\n");
			return mSurface;
		}

		data->File = f.get();
		yuv_overlay.reset(SDL_CreateTexture(TheRenderer,
		                                    SDL_PIXELFORMAT_YV12,
		                                    SDL_TEXTUREACCESS_STREAMING,
		                                    data->tinfo.frame_width,
		                                    data->tinfo.frame_height));

		if (yuv_overlay == nullptr) {
			ErrorPrint("SDL_CreateYUVOverlay: %s\n", SDL_GetError());
			ErrorPrint(
				"SDL_CreateYUVOverlay: %dx%d\n", data->tinfo.frame_width, data->tinfo.frame_height);
			OggFree(data.get());
			data.reset();
			f->close();
			return mSurface;
		}

		start_time = SDL_GetTicks();
		need_data = true;
		TheoraProcessData(*data);
		RenderToSurface(*mSurface, yuv_overlay.get(), frameTarget.get(), *data);
	}
	if (need_data) {
		if (!TheoraProcessData(*data)) {
			return mSurface;
		}
		need_data = false;
	}

	const int diff =
		static_cast<int>(SDL_GetTicks() - start_time)
		- static_cast<int>(theora_granule_time(&data->tstate, data->tstate.granulepos) * 1000);

	if (diff > 0) {
		RenderToSurface(*mSurface, yuv_overlay.get(), frameTarget.get(), *data);
		need_data = true;
	}
	return mSurface;
}

#else

#include "stratagus.h"

#include <string>
#include <cstring>
#include <cstdio>

/**
**  Play a video file.
**
**  @param name   Filename of movie file.
**
**  @return       Non-zero if file isn't a supported movie.
*/
int PlayMovie(const std::string &name)
{
	if (strstr(name.c_str(), ".ogg") || strstr(name.c_str(), ".ogv")) {
		ErrorPrint(
			"PlayMovie() '%s' is not supported, please recompile stratagus with theora support\n",
			name.c_str());
		return 0;
	}
	return -1;
}

#endif

//@}
