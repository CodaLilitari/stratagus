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
/**@name sound_server.cpp - The sound server (hardware layer and so on) */
//
//      (c) Copyright 1998-2006 by Lutz Sammer, Fabrice Rossi, and
//                                 Jimmy Salmon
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
--  Includes
----------------------------------------------------------------------------*/

#include <algorithm>
#include <atomic>
#include <numeric>

#include "stratagus.h"

#include "sound_server.h"

#ifdef USE_FLUIDSYNTH
#include "fluidsynth.h"
#endif

#include "iolib.h"
#include "movie_audio.h"
#include "media_pack.h"
#include "unit.h"

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#ifdef USE_WIN32
#include <windows.h>
#endif
#ifdef _MSC_VER
# include <Shlobj.h>
#endif

/*----------------------------------------------------------------------------
--  Variables
----------------------------------------------------------------------------*/

static bool SoundInitialized;    /// is sound initialized
static bool MusicEnabled = true;
static bool EffectsEnabled = true;
static double VolumeScale = 1.0;
static int MusicVolume = 0;

#ifdef USE_WIN32
static std::atomic<bool> externalPlayerIsPlaying = false;

static HANDLE g_hStatusThread;
static HANDLE g_hDebugThread;
static HANDLE g_hChildStd_IN_Wr;
static PROCESS_INFORMATION pi;

static DWORD WINAPI StatusThreadFunction(LPVOID lpParam) {
	CHAR chStatus;
	DWORD dwRead = 1;
	while (1) {
		if (!ReadFile((HANDLE)lpParam, &chStatus, 1, &dwRead, nullptr) || dwRead == 0) {
			CloseHandle((HANDLE)lpParam);
			break;
		}
		// any write means we finished
		if (externalPlayerIsPlaying) {
			externalPlayerIsPlaying = false;
			CallbackMusicTrigger();
		}
	}
	return 0;
}

static DWORD WINAPI DebugThreadFunction(LPVOID lpParam) {
	DWORD dwRead = 1;
	while (1) {
		char chStatus[1024] = {'\0'};
		if (!ReadFile((HANDLE)lpParam, chStatus, 1024, &dwRead, nullptr) || dwRead == 0) {
			CloseHandle((HANDLE)lpParam);
			break;
		}
		DebugPrint("%s", chStatus);
	}
	return 0;
}

static void KillPlayingProcess() {
	externalPlayerIsPlaying = false;
	if (g_hChildStd_IN_Wr) {
		TerminateProcess(pi.hProcess, 0);
		CloseHandle(g_hChildStd_IN_Wr);
		g_hChildStd_IN_Wr = nullptr;
		WaitForSingleObject(g_hStatusThread, 0);
		WaitForSingleObject(g_hDebugThread, 0);
	}
}

static bool External_Play(const std::string &file) {
	const char *audioDriver = SDL_GetCurrentAudioDriver();
	bool hasTimidity = false;
	for (int i = 0; i < MIX_GetNumAudioDecoders(); ++i) {
		if (SDL_strcasecmp(MIX_GetAudioDecoder(i), "TIMIDITY") == 0) {
			hasTimidity = true;
			break;
		}
	}
	const bool useNativeMidi = (!hasTimidity || SDL_GetHintBoolean("SDL_NATIVE_MUSIC", false))
	                           && (!audioDriver || strcmp(audioDriver, "dummy"));
	if (!useNativeMidi) {
		return false;
	}
	if (fs::path(file).extension() == ".mid") {
		// midi file, use external player, since windows vista+ does not allow midi volume control independent of process volume
		fs::path full_filename = LibraryFileName(file);

		// try to communicate with the running midiplayer if we can
		if (g_hChildStd_IN_Wr != nullptr) {
			// already playing, just send the new song
			// XXX: timfel: disabled, since the midiplayer behaves weirdly when it receives the next file, just kill and restart
			KillPlayingProcess();
			/*
			// negative value signals a new filename
			int fileSize = full_filename.size() & 0xffff;
			char loSize = fileSize & 0xff;
			char hiSize = (fileSize >> 8) & 0xff;
			char buf[2] = {loSize, hiSize};
			externalPlayerIsPlaying = true;
			if (!WriteFile(g_hChildStd_IN_Wr, buf, 2, nullptr, nullptr)) {
				KillPlayingProcess();
			} else {
				// then write the filename
				if (!WriteFile(g_hChildStd_IN_Wr, full_filename.c_str(), fileSize, nullptr, nullptr)) {
					KillPlayingProcess();
				} else {
					return true;
				}
			}
			*/
		}
		// need to start an external player first

		// setup pipes to player
		HANDLE hChildStd_IN_Rd = nullptr;
		HANDLE hChildStd_OUT_Rd = nullptr;
		HANDLE hChildStd_OUT_Wr = nullptr;
		HANDLE hChildStd_ERR_Rd = nullptr;
		HANDLE hChildStd_ERR_Wr = nullptr;
		SECURITY_ATTRIBUTES saAttr;
		saAttr.nLength = sizeof(SECURITY_ATTRIBUTES);
		saAttr.bInheritHandle = TRUE;
		saAttr.lpSecurityDescriptor = nullptr;
		CreatePipe(&hChildStd_OUT_Rd, &hChildStd_OUT_Wr, &saAttr, 0);
		CreatePipe(&hChildStd_ERR_Rd, &hChildStd_ERR_Wr, &saAttr, 0);
		CreatePipe(&hChildStd_IN_Rd, &g_hChildStd_IN_Wr, &saAttr, 0);
		SetHandleInformation(g_hChildStd_IN_Wr, HANDLE_FLAG_INHERIT, 0);

		// start the process
#if defined(WIN32) && defined(UNICODE)
		auto volumeStr = std::to_wstring(std::min(MusicVolume, 127));
		auto full_filenameStr = full_filename.wstring();
#else
		auto volumeStr = std::to_string(std::min(MusicVolume, 127));
		auto full_filenameStr = full_filename.string();
#endif
		auto args = QuoteArguments({L("stratagus-midiplayer.exe"), volumeStr, full_filenameStr});
		auto cmd = std::accumulate(std::next(args.begin()), args.end(), args[0], [](const auto& lhs, const auto& rhs) { return lhs + L(" ") + rhs; });
		DebugPrint("Using external command to play midi on windows: %s\n", cmd.c_str());
		STARTUPINFO si;
		ZeroMemory(&si, sizeof(si));
		si.cb = sizeof(si);
		si.hStdError = hChildStd_ERR_Wr;
		si.hStdOutput = hChildStd_OUT_Wr;
		si.hStdInput = hChildStd_IN_Rd;
		si.dwFlags |= STARTF_USESTDHANDLES;
		ZeroMemory(&pi, sizeof(pi));
		bool result = true;
		TCHAR cmdline[4096]{};
		std::copy(cmd.begin(), cmd.end(), cmdline);
		if (CreateProcess(nullptr, cmdline, nullptr, nullptr, TRUE, /* Handles are inherited */ CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
			CloseHandle(hChildStd_OUT_Wr);
			CloseHandle(hChildStd_ERR_Wr);
			CloseHandle(hChildStd_IN_Rd);
			externalPlayerIsPlaying = true;
			g_hStatusThread = CreateThread(nullptr, 0, StatusThreadFunction, hChildStd_OUT_Rd, 0, nullptr);
			g_hDebugThread = CreateThread(nullptr, 0, DebugThreadFunction, hChildStd_ERR_Rd, 0, nullptr);
		} else {
			result = false;
			ErrorPrint("CreateProcess failed (%d).\n", GetLastError());
		}
		return result;
	}
	KillPlayingProcess();
	return false;
}

static bool External_IsPlaying() {
	return externalPlayerIsPlaying;
}

static bool External_Stop() {
	if (External_IsPlaying()) {
		KillPlayingProcess();
		return true;
	}
	return false;
}

static bool External_Volume(int volume, int oldVolume) {
	if (External_IsPlaying()) {
		char buf[2] = {0, volume & 0xFF};
		if (!WriteFile(g_hChildStd_IN_Wr, buf, 2, nullptr, nullptr)) {
			External_Stop();
			return false;
		}
		return true;
	}
	return false;
}
#else
static bool External_Play(const std::string & /*file*/) {
	return false;
}
static bool External_IsPlaying() {
	return false;
}
static bool External_Stop() {
	return false;
}
static bool External_Volume(int /*volume*/, int /*oldVolume*/) {
	return false;
}
#endif

/// Keep engine-owned metadata on the main thread. A MIX_Track holds its
/// own reference to the audio while the source sample may be released.
struct SoundSample
{
	std::string Path;
	MIX_Audio *Audio = nullptr;
};

struct SoundChannel
{
	MIX_Track *Track = nullptr;
	SoundSample *Sample = nullptr;
	unsigned UnitId = 0;
	void (*FinishedCallback)(int channel) = nullptr;
};

static constexpr int MaxChannels = 64;
// Retain the driver's historical gain curve. The engine passes 0..255,
// saturating at 128 after applying the user's effects-volume setting.
static constexpr int MaxGain = 128;
static SoundChannel Channels[MaxChannels];
static MIX_Mixer *Mixer = nullptr;
static MIX_Track *MusicTrack = nullptr;
static MIX_Audio *currentMusic = nullptr;

static MIX_Track *GetTrack(int channel)
{
	return channel >= 0 && channel < MaxChannels ? Channels[channel].Track : nullptr;
}

SoundSample *GetChannelSample(int channel)
{
	auto *track = GetTrack(channel);
	return track && MIX_TrackPlaying(track) ? Channels[channel].Sample : nullptr;
}

bool SampleIsPlaying(SoundSample *sample)
{
	if (!sample) {
		return false;
	}
	for (int i = 0; i < MaxChannels; ++i) {
		if (Channels[i].Sample == sample && GetChannelSample(i)) {
			return true;
		}
	}
	return false;
}

bool UnitSoundIsPlaying(const Origin &origin)
{
	if (origin.Id == 0) {
		return false;
	}
	for (int i = 0; i < MaxChannels; ++i) {
		if (Channels[i].UnitId == origin.Id && GetChannelSample(i)) {
			return true;
		}
	}
	return false;
}

// A finished PlayFile track stays reserved until its listener runs.
// Never invoke Lua or free a sample on the mixer's audio thread.
void DispatchSoundCallbacks()
{
	if (!SoundInitialized) {
		return;
	}
	for (int i = 0; i < MaxChannels; ++i) {
		auto &channel = Channels[i];
		if (channel.FinishedCallback && !MIX_TrackPlaying(channel.Track)) {
			auto callback = channel.FinishedCallback;
			channel.FinishedCallback = nullptr;
			callback(i);
		}
	}
	DispatchMusicFinished();
}

int SetChannelVolume(int channel, int volume, bool quiet)
{
	auto *track = GetTrack(channel);
	if (!track) {
		return -1;
	}
	const int previous = static_cast<int>(MIX_GetTrackGain(track) * MaxGain);
	if (volume >= 0) {
		// Apply offscreen attenuation after clamping to the mixer ceiling.
		const int gain = std::clamp(static_cast<int>(volume * VolumeScale), 0, MaxGain) / (quiet ? 2 : 1);
		if (!MIX_SetTrackGain(track, static_cast<float>(gain) / MaxGain)) {
			return -1;
		}
	}
	return previous;
}

void SetChannelStereo(int channel, int stereo)
{
	if (auto *track = GetTrack(channel)) {
		const int pan = Preference.StereoSound ? std::clamp(stereo, -128, 127) : 0;
		const MIX_StereoGains gains{1.f - std::max(pan, 0) / 255.f, 1.f + std::min(pan, 0) / 255.f};
		MIX_SetTrackStereo(track, &gains);
	}
}

void StopChannel(int channel)
{
	if (auto *track = GetTrack(channel)) {
		Channels[channel].FinishedCallback = nullptr;
		Channels[channel].Sample = nullptr;
		Channels[channel].UnitId = 0;
		MIX_StopTrack(track, 0);
		MIX_SetTrackAudio(track, nullptr);
	}
}

void StopAllChannels()
{
	for (int i = 0; i < MaxChannels; ++i) {
		StopChannel(i);
	}
}

// Predecode frequently reused effects. Music stays encoded until playback.
// CFile also handles compressed assets that cannot be opened by SDL directly.
static MIX_Audio *LoadAudio(const std::string &path, bool predecode)
{
	if (!Mixer) {
		return nullptr;
	}
#ifdef USE_VORBIS
	if (!predecode && path.size() >= 4 && !SDL_strcasecmp(path.c_str() + path.size() - 4, ".ogv")) {
		CFile movie;
		if (movie.open(path.c_str(), CL_OPEN_READ) == -1) {
			return nullptr;
		}
		const auto audio = cinematic::VorbisPages([&movie](char *bytes, int size) {
			return movie.read(bytes, size);
		});
		if (!audio.empty()) {
			// MIX_LoadAudio_IO copies the encoded stream before closing it.
			auto *stream = SDL_IOFromConstMem(audio.data(), audio.size());
			if (stream) return MIX_LoadAudio_IO(Mixer, stream, false, true);
		}
	}
#endif
	if (auto *audio = MIX_LoadAudio(Mixer, path.c_str(), predecode)) {
		return audio;
	}
	auto file = std::make_unique<CFile>();
	if (file->open(path.c_str(), CL_OPEN_READ) == -1) {
		return nullptr;
	}
	auto *stream = CFile::toSDLStream(std::move(file));
	return stream ? MIX_LoadAudio_IO(Mixer, stream, predecode, true) : nullptr;
}

MIX_Audio *LoadMusic(const std::string &name)
{
	StopMusic();
	if (currentMusic) {
		MIX_SetTrackAudio(MusicTrack, nullptr);
		MIX_DestroyAudio(currentMusic);
	}
	currentMusic = LoadAudio(LibraryFileName(name), false);
	if (!currentMusic) {
		ErrorPrint("Can't load the music '%s': %s\n", name.c_str(), SDL_GetError());
	}
	return currentMusic;
}

static MIX_Audio *LoadEffect(const std::string &source)
{
	const auto high = media::LocalPack.find(source, media::Kind::Sounds);
	if (!high.empty()) {
		if (auto *audio = LoadAudio(high.u8string(), true)) {
			return audio;
		}
		ErrorPrint("Could not decode local sample for '%s'. Using original.\n", source.c_str());
	}
	return LoadAudio(source, true);
}

sdl::ChunkPtr LoadSample(const std::string &name)
{
	sdl::ChunkPtr sample(new SoundSample);
	sample->Path = LibraryFileName(name);
#ifndef DYNAMIC_LOAD
	sample->Audio = LoadEffect(sample->Path);
	if (!sample->Audio) {
		ErrorPrint("Can't load the sound '%s': %s\n", name.c_str(), SDL_GetError());
		return nullptr;
	}
#endif
	return sample;
}

void FreeSample(SoundSample *sample)
{
	if (sample && Mixer && sample->Audio) {
		for (int i = 0; i < MaxChannels; ++i) {
			if (Channels[i].Sample == sample) {
				StopChannel(i);
			}
		}
		MIX_DestroyAudio(sample->Audio);
	}
	delete sample;
}

static int PlaySample(SoundSample *sample, Origin *origin, void (*callback)(int channel))
{
	if (!SoundEnabled() || !EffectsEnabled || !sample) {
		return -1;
	}
	if (!sample->Audio) {
		sample->Audio = LoadEffect(sample->Path);
		if (!sample->Audio) {
			return -1;
		}
	}
	for (int i = 0; i < MaxChannels; ++i) {
		auto &channel = Channels[i];
		if (channel.FinishedCallback || MIX_TrackPlaying(channel.Track)) {
			continue;
		}
		// A reused track must not inherit panning or gain from its last sound.
		SetChannelStereo(i, 0);
		SetChannelVolume(i, MaxSampleVolume);
		if (!MIX_SetTrackAudio(channel.Track, sample->Audio) || !MIX_PlayTrack(channel.Track, 0)) {
			return -1;
		}
		channel.Sample = sample;
		channel.UnitId = origin && origin->Base ? origin->Id : 0;
		channel.FinishedCallback = callback;
		return i;
	}
	return -1;
}

int PlaySample(SoundSample *sample, Origin *origin)
{
	return PlaySample(sample, origin, nullptr);
}

int PlaySample(SoundSample *sample, void (*callback)(int channel))
{
	return PlaySample(sample, nullptr, callback);
}

/**
**  Set the global sound volume.
**
**  @param volume  the sound volume 0-255
*/
void SetEffectsVolume(int volume)
{
	VolumeScale = (volume * 1.0) / 255.0;
}

/**
**  Get effects volume
*/
int GetEffectsVolume()
{
	return VolumeScale * 255;
}

/**
**  Set effects enabled
*/
void SetEffectsEnabled(bool enabled)
{
	EffectsEnabled = enabled;
}

/**
**  Check if effects are enabled
*/
bool IsEffectsEnabled()
{
	return EffectsEnabled;
}

/*----------------------------------------------------------------------------
--  Music
----------------------------------------------------------------------------*/

/**
**  Play a music file. This also enables the music finished callback.
**
**  @param file  Name of music file, format is automatically detected.
**
**  @return      0 if music is playing, -1 if not.
*/
int PlayMusic(const std::string &file)
{
	if (!SoundEnabled() || !IsMusicEnabled()) {
		return -1;
	}
	DebugPrint("play music %s\n", file.c_str());
	StopMusic();

	if (External_Play(file)) {
		return 0;
	}

	auto *music = LoadMusic(file);
	if (music && MIX_SetTrackAudio(MusicTrack, music) && MIX_PlayTrack(MusicTrack, 0)) {
		return 0;
	} else {
		ErrorPrint("Could not play '%s'\n", file.c_str());
		return -1;
	}
}

/**
**  Stop the current playing music. This does not trigger the music finished callback.
*/
void StopMusic()
{
	CallbackMusicDisable();
	External_Stop();
	if (MusicTrack) {
		MIX_StopTrack(MusicTrack, 0);
	}
	CallbackMusicEnable();
}

/**
**  Set the music volume.
**
**  @param volume  the music volume 0-255
*/
void SetMusicVolume(int volume)
{
	// due to left-right separation, sound effect volume is effectively halfed,
	// so we adjust the music
	int oldVolume = MusicVolume;
	MusicVolume = volume;
	if (MusicTrack) {
		MIX_SetTrackGain(MusicTrack, static_cast<float>(std::clamp(volume, 0, MaxGain)) / MaxGain);
	}
	External_Volume(MusicVolume, oldVolume);
}

/**
**  Get music volume
*/
int GetMusicVolume()
{
	return MusicVolume;
}

/**
**  Set music enabled
*/
void SetMusicEnabled(bool enabled)
{
	if (enabled) {
		MusicEnabled = true;
	} else {
		MusicEnabled = false;
		StopMusic();
	}
}

/**
**  Check if music is enabled
*/
bool IsMusicEnabled()
{
	return MusicEnabled;
}

/**
**  Check if music is playing
*/
bool IsMusicPlaying()
{
	return (MusicTrack && MIX_TrackPlaying(MusicTrack)) || External_IsPlaying();
}

/*----------------------------------------------------------------------------
--  Init
----------------------------------------------------------------------------*/

/**
**  Check if sound is enabled
*/
bool SoundEnabled()
{
	return SoundInitialized;
}

static void SDLCALL MusicStopped(void *, MIX_Track *)
{
	CallbackMusicTrigger();
}

bool InitSound()
{
	if (SoundInitialized) {
		return true;
	}
	if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
		ErrorPrint("Couldn't initialize audio: %s\n", SDL_GetError());
		return false;
	}
	if (!SDL_getenv("TIMIDITY_CFG")) {
		fs::path cfg = fs::path(StratagusLibPath) / "timidity" / "timidity.cfg";
		if (!fs::exists(cfg)) {
			cfg = GetExecutablePath().parent_path() / "freepats" / "crude.cfg";
		}
		if (fs::exists(cfg)) {
			SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "TIMIDITY_CFG", cfg.generic_u8string().c_str(), false);
		}
	}
	if (!MIX_Init()) {
		ErrorPrint("Couldn't initialize SDL_mixer: %s\n", SDL_GetError());
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		return false;
	}
	Mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
	if (!Mixer) {
		ErrorPrint("Couldn't open audio: %s\n", SDL_GetError());
		MIX_Quit();
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		return false;
	}
	MusicTrack = MIX_CreateTrack(Mixer);
	if (!MusicTrack || !MIX_SetTrackStoppedCallback(MusicTrack, MusicStopped, nullptr)) {
		ErrorPrint("Couldn't initialize music: %s\n", SDL_GetError());
		QuitSound();
		return false;
	}
	for (auto &channel : Channels) {
		channel.Track = MIX_CreateTrack(Mixer);
		if (!channel.Track) {
			ErrorPrint("Couldn't allocate effect track: %s\n", SDL_GetError());
			QuitSound();
			return false;
		}
	}
	printf("Supported audio decoders:");
	for (int i = 0; i < MIX_GetNumAudioDecoders(); ++i) {
		printf(" %s", MIX_GetAudioDecoder(i));
	}
	printf("\n");
	SoundInitialized = true;
	return true;
}

void QuitSound()
{
	if (!Mixer) {
		return;
	}
	SoundInitialized = false;
	CallbackMusicDisable();
	External_Stop();
	// Destroying the mixer stops and releases all its tracks.
	MIX_DestroyMixer(Mixer);
	Mixer = nullptr;
	MusicTrack = nullptr;
	for (auto &channel : Channels) {
		channel = {};
	}
	if (currentMusic) {
		MIX_DestroyAudio(currentMusic);
		currentMusic = nullptr;
	}
	MIX_Quit();
	SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

//@}
