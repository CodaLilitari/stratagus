# SDL3 build and renderer selection

This branch uses SDL3 for presentation and input, SDL3_image for artwork and
SDL3_mixer for tracks and samples. Stratagus still draws its logical game
screen on the CPU. SDL uploads that screen to the selected backend. Backend
selection does not change map visibility, simulation speed or save data.

## Build from the repository root

Use a C++17 compiler, Git, CMake 3.25 or newer and an out-of-tree build
directory. Initialize the pinned dependencies submodule. The bundled build
fetches release archives for SDL 3.4.22, SDL_image 3.4.10 and SDL_mixer 3.2.6
and verifies their SHA-256 checksums. The Guisan adapter applies to a copy of
its SDL backend in the build directory. Leave the submodule unchanged.

```sh
git submodule update --init --recursive
cmake -S . -B ../stratagus-build -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_VENDORED_SDL=ON -DBUILD_VENDORED_LUA=ON -DBUILD_VENDORED_MEDIA_LIBS=ON -DBUILD_TESTING=ON
cmake --build ../stratagus-build --config Release --parallel 2 --target stratagus stratagus_tests
ctest --test-dir ../stratagus-build -C Release --output-on-failure
```

For Visual Studio, run these commands from an x64 developer shell. The
executable is in `../stratagus-build/Release` with the multi-config generator
or directly in `../stratagus-build` with a single-config generator. On Linux,
install the native display and audio development headers listed in
[the game build workflow](../.github/workflows/game-build.yml).

For a disconnected build with the archives already extracted, set
`FETCHCONTENT_SOURCE_DIR_SDL3`, `FETCHCONTENT_SOURCE_DIR_SDL3_IMAGE` and
`FETCHCONTENT_SOURCE_DIR_SDL3_MIXER` to the corresponding absolute source
directories at configure time. Use the versions pinned in
[StratagusSDL3.cmake](../cmake/StratagusSDL3.cmake).

For installed SDKs set `BUILD_VENDORED_SDL=OFF` and point
`CMAKE_PREFIX_PATH` to the CMake packages for SDL3 ≥ 3.4, SDL3_image ≥ 3.2
and SDL3_mixer ≥ 3.2. Keep matching runtime libraries next to the Windows
executable. SDK and bundled builds can expose different audio decoders.
MIDI playback depends on a synthesizer and suitable patches or the native
Windows helper. Check the decoder list in the startup log.

## Select a renderer

Pass a directory with extracted game data, including its scripts. Use a new
user directory when comparing builds. For example, from the binary directory
on Windows run

```powershell
.\stratagus.exe -d "C:\Games\Wargus\data" -u "C:\Games\Wargus\test-profile" -R direct3d11
```

| Argument | Behavior |
| --- | --- |
| `-R auto` | Ask SDL to choose for this system |
| `-R direct3d11`, `-R direct3d12` | Select the corresponding Direct3D renderer on Windows |
| `-R vulkan` | Use SDL's Vulkan renderer when the driver supports it |
| `-R opengl` | Use desktop OpenGL and allow compatible GL shaders |
| `-R software` or `-g` | Use the software renderer, including as a recovery option |

The last command-line selection wins over `SDL_RENDER_DRIVER`. With no
override, the game can supply a saved preference. If that driver is unavailable,
the engine logs a warning and asks SDL to choose. An explicitly requested driver that cannot
start reports an error and lists the compiled drivers. A compiled driver may
still be unavailable on the current display. Check the `[Renderer]` line for
the driver that actually ran. Only the OpenGL backend can run the bundled
GLSL effects.

The window size (`-W`) is independent of the logical resolution (`-v`).
For example, `-v 640x480 -W 1280x960` keeps the classic view at double
size. Changing the game resolution instead can show more of the map.

## Picture settings

The companion Wargus menus expose these options under **Video Options**.
During a match press **F5** and choose **Picture**. Preview changes the live
image. Cancel restores the previous picture. OK saves the selection. Choosing
a different renderer or window multiplier takes effect when the game starts again.

| Control | What changes |
| --- | --- |
| Window on next launch | Request 1× through 4× the game size, or the largest whole multiple up to 4× that fits the desktop. The game reserves space for window borders. An explicit `-W` takes priority. |
| Classic pixels | Nearest-neighbor sampling, the default |
| Crisp pixel art | SDL pixel-art sampling for nonintegral output sizes |
| Smooth | Linear interpolation |
| Integer scaling | Center a whole-number enlargement. Fit the entire screen if even 1× would crop it |
| Color profile | Original, more saturated colors, brighter midtones or higher contrast |
| Scanlines | Darken alternate rows of the enlarged view. The effect waits until at least two output rows are available per game row |
| Vertical sync | Request synchronization with the display. The driver can decline |
| Movie aspect correction | Use the movie's pixel aspect ratio and center it within the window |

For a 1920×1080 desktop, try a 640×480 game view with integer scaling for
a centered 1280×960 picture. Turn integer scaling off and select Crisp pixel
art to fill more of the display while keeping the same field of view.
Screen colors and scanlines are applied to the game presentation. The
underlying indexed art, palette animation, map and simulation are unchanged.

### Lua interface

- `GetVideoRenderDrivers()` lists compiled driver names.
- `SetPreferredRenderer(name)` stores the next preference for this process.
  Use `"auto"` for automatic selection. Game scripts persist their own choices.
- `SetPreferredWindowScale(factor)` requests a whole-number window size at
  startup. Use 1 to 4, or 0 for the largest that fits. The default is 1.
  Read the preference in `GetVideoPresentation().windowScale`.
- `SetVideoPresentation(filter, integer, vsync, movieAspect, tone, scanlines)`
  applies the picture settings and returns success. Filter names are
  `nearest`, `pixelart` and `linear`. Tone names are `original`, `rich`,
  `lift` and `contrast`.
- `GetVideoPresentation()` reports the requested settings, active `renderer`,
  `preferredRenderer`, `outputWidth`, `outputHeight`, `integerActive`,
  `vsyncActive` and `scanlinesActive`.

## Verification

For a headless test runner set `SDL_VIDEO_DRIVER=dummy`,
`SDL_AUDIO_DRIVER=dummy` and `SDL_RENDER_DRIVER=software`. The dummy driver
cannot demonstrate accelerated rendering or audible playback. Check an
actual game on a native display as well.

1. Verify the selected driver in the log, then resize the window and switch
   fullscreen. Confirm that clicks on controls at all four edges still line up.
2. Start a map and scroll. Check team colors, flipped sprites, fog, sound
   placement, music transitions and the movie skip controls.
3. On OpenGL, switch shaders and return to the unfiltered view. Recheck the
   same map with software rendering.
4. To compare with an older build, keep its game directory and profile separate.
