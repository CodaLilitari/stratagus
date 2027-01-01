# Building and testing Stratagus Coda Preview 4

[Engine binaries and hashes](https://github.com/CodaLilitari/stratagus/releases/tag/coda-preview-4) · [Wargus for players](https://github.com/CodaLilitari/wargus/releases/tag/coda-preview-4) · [Renderer reference](https://github.com/CodaLilitari/stratagus/blob/coda-preview-4/doc/SDL3.md)

## Choose the correct source

Both forks use the tag `coda-preview-4`. The default branches keep the upstream code baseline plus fork documentation. The release branches combine the focused gameplay changes with the SDL3 and presentation work. Use the tags below to reproduce the preview. If you use the source kit instead, apply its patches only to the upstream bases named in BUILD.md.

| Component | Tagged commit | Dependency submodule |
| --- | --- | --- |
| Stratagus | [cf08ffe2d651](https://github.com/CodaLilitari/stratagus/commit/cf08ffe2d651e5b3305b962198ce97a2d5ef2c42) | [f6d887606551](https://github.com/Wargus/dependencies/tree/f6d8876065510eeb713033e253e942d6785b8577) |
| Wargus | [385a4bf9107d](https://github.com/CodaLilitari/wargus/commit/385a4bf9107dc555b9929fb03adea4707a9e1b79) | [9088a689aabc](https://github.com/Wargus/dependencies/tree/9088a689aabc9c04bc68d58443302da7bd3fa2d6) |

## Build on Windows x64

Start in an empty workspace using an x64 developer PowerShell with Git, CMake and the C++ toolchain for Visual Studio 2026. The following commands put build outputs beside the repositories. Source ZIPs from GitHub omit submodules. Recursive clones initialize the pinned dependencies.

~~~powershell
git clone --branch coda-preview-4 --recursive https://github.com/CodaLilitari/stratagus.git stratagus
git clone --branch coda-preview-4 --recursive https://github.com/CodaLilitari/wargus.git wargus

cmake -S stratagus -B build-engine -G "Visual Studio 18 2026" -A x64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_VENDORED_SDL=ON -DBUILD_VENDORED_LUA=ON -DBUILD_VENDORED_MEDIA_LIBS=ON -DBUILD_TESTING=ON -DENABLE_STDIO_REDIRECT=ON
cmake --build build-engine --config Release --parallel 2 --target stratagus stratagus-pack stratagus_tests
ctest --test-dir build-engine -C Release --output-on-failure
~~~

The vendored build uses SDL 3.4.22, SDL_image 3.4.10 and SDL_mixer 3.2.6. [StratagusSDL3.cmake](https://github.com/CodaLilitari/stratagus/blob/coda-preview-4/cmake/StratagusSDL3.cmake) records their source URLs and SHA-256 hashes. For offline builds or installed SDKs, follow the [SDL3 instructions](https://github.com/CodaLilitari/stratagus/blob/coda-preview-4/doc/SDL3.md).

To compile the companion import and conversion tools, continue from the same workspace.

~~~powershell
cmake -S wargus -B build-game -G "Visual Studio 18 2026" -A x64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DENABLE_NSIS=OFF -DENABLE_VENDORED_LIBS=ON "-DSTRATAGUS=$PWD/build-engine/Release/stratagus.exe" "-DSTRATAGUS_INCLUDE_DIR=$PWD/stratagus/gameheaders"
cmake --build build-game --config Release --parallel 2 --target wartool pudconvert
~~~

For the release compiler path options and the exact source trees, see BUILD.md in the paired source kit. Toolchain or build path differences can change binary hashes.

## Run with compatible game data

Use your own extracted data with matching scripts. The [Wargus ZIP](https://github.com/CodaLilitari/wargus/releases/tag/coda-preview-4) includes both scripts and engine executables. Keep test profiles away from your usual saves. Replace these sample folders with your paths.

~~~powershell
$game = "C:\Games\Wargus-Preview4\data"
$profileRoot = "C:\Games\Wargus-Preview4\engine-test"
.\build-engine\Release\stratagus.exe -d $game -u $profileRoot -R direct3d11 -v 640x480 -W 1280x960
~~~

| Switch | What to check |
| --- | --- |
| `-R auto` | Let SDL pick a backend and check the renderer line in the log. |
| `-R direct3d11`, `-R direct3d12`, `-R vulkan`, `-R opengl` | Request one backend. Confirm what actually loaded on the current driver. Compatible GL shaders require OpenGL. |
| `-R software` | Compare the same map without a GPU presentation backend. |
| `-v 640x480 -W 1280x960` | Keep the logical screen at 640 × 480 and request a 2× window. This overrides the saved startup scale. |
| `-H off` | Disable local replacements for this run. Compare with a verified pack using `-H` and its directory. |

The CPU draws the logical map. SDL presents it through the selected backend. Changes to presentation leave the simulation grid and hit testing in game coordinates. Indexed detail can use a 2× layer while unsupported draws retain the original pixels. See the [media API](https://github.com/CodaLilitari/stratagus/blob/coda-preview-4/doc/LocalMedia.md) and [Wargus recipe](https://github.com/CodaLilitari/wargus/blob/coda-preview-4/recipes/README.md).

## Scripted menu tests

With the tagged Wargus checkout and an extracted data copy, the following commands exercise the game widgets without a manual playthrough. Use a fresh profile for each test. The engine loads the specified Lua startup script, so run only reviewed scripts from a trusted checkout. Run the second command after the first process exits and inspect each log before the next run.

~~~powershell
.\build-engine\Release\stratagus.exe -d $game -u "$PWD\test-display" -g -c "$PWD\wargus\tests\display_options.lua"
.\build-engine\Release\stratagus.exe -d $game -u "$PWD\test-media" -g -c "$PWD\wargus\tests\media_options.lua"
~~~

Look for `DISPLAY_OPTIONS_PASSED` and `MEDIA_OPTIONS_PASSED` respectively in standard output or the redirected `stdout.txt`. A new profile without a pack reports zero for the three media counts. Those tests check the dialogs. Verify actual files separately with the pack builder and test presentation in a match.

## Verification scope

The Windows release passed 105 engine tests. A Battle.net Edition match ran on all five explicit Windows renderers on the test machine. A converted movie played on Vulkan. The integrated test build passed 32 game and interface checks and 44 Python tests. One War1gus fixture was unavailable. A separate five-client run on an earlier integrated candidate agreed at 408 checkpoints through 122,400 simulation cycles on Stir Crazy.

These checks do not cover every GPU, an entire campaign, network latency or mixed builds. For a reproducible report, include the two commit IDs, game edition, map, requested and actual renderer, display mode, pack settings and the shortest failing sequence. Review any logs for private paths first.
