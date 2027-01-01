# Use installed packages by default. BUILD_VENDORED_SDL keeps the existing
# self-contained build path without modifying the SDL2 dependency submodule.
if(NOT BUILD_VENDORED_SDL)
    find_package(SDL3 3.4 CONFIG REQUIRED)
    find_package(SDL3_image 3.2 CONFIG REQUIRED)
    find_package(SDL3_mixer 3.2 CONFIG REQUIRED)
    return()
endif()

include(FetchContent)
block()
    set(BUILD_SHARED_LIBS OFF)
    set(SDL_SHARED OFF)
    set(SDL_STATIC ON)
    set(SDL_TEST_LIBRARY OFF)
    set(SDL_TESTS OFF)
    set(SDL_INSTALL OFF)
    set(SDL_EXAMPLES OFF)

    # SDL3 includes a PNG decoder. JPEG and Vorbis have built-in backends
    # in SDL_image and SDL_mixer. Keep the codec build independent of
    # host development packages and dynamically loaded optional DLLs.
    set(SDLIMAGE_VENDORED OFF)
    set(SDLIMAGE_SAMPLES OFF)
    set(SDLIMAGE_TESTS OFF)
    set(SDLIMAGE_INSTALL OFF)
    set(SDLIMAGE_PNG_LIBPNG OFF)
    set(SDLIMAGE_BACKEND_STB ON)
    set(SDLIMAGE_AVIF OFF)
    set(SDLIMAGE_JXL OFF)
    set(SDLIMAGE_TIF OFF)
    set(SDLIMAGE_WEBP OFF)
    set(SDLMIXER_VENDORED OFF)
    set(SDLMIXER_EXAMPLES OFF)
    set(SDLMIXER_TESTS OFF)
    set(SDLMIXER_INSTALL OFF)
    set(SDLMIXER_VORBIS_STB ON)
    set(SDLMIXER_VORBIS_VORBISFILE OFF)
    set(SDLMIXER_FLAC_LIBFLAC OFF)
    set(SDLMIXER_MP3_MPG123 OFF)
    set(SDLMIXER_MIDI_TIMIDITY ON)
    set(SDLMIXER_MIDI_FLUIDSYNTH OFF)
    set(SDLMIXER_GME OFF)
    set(SDLMIXER_MOD OFF)
    set(SDLMIXER_OPUS OFF)
    set(SDLMIXER_WAVPACK OFF)

    FetchContent_Declare(SDL3
        URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
        URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
    FetchContent_Declare(SDL3_image
        URL https://github.com/libsdl-org/SDL_image/releases/download/release-3.4.10/SDL3_image-3.4.10.tar.gz
        URL_HASH SHA256=081f583c499b34e0b573d84b7e13cdb6f74328eb35510e1a38504f22a20f7ebb
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
    FetchContent_Declare(SDL3_mixer
        URL https://github.com/libsdl-org/SDL_mixer/releases/download/release-3.2.6/SDL3_mixer-3.2.6.tar.gz
        URL_HASH SHA256=21ae2d101350e0aae075383c01a51aa5a66f18bf87181fd83df1707926b50569
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
    FetchContent_MakeAvailable(SDL3 SDL3_image SDL3_mixer)
endblock()
