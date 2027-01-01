# Building and testing Stratagus Coda Preview 6

[Engine binaries and hashes](https://github.com/CodaLilitari/stratagus/releases/tag/coda-preview-6) · [Wargus for players](https://github.com/CodaLilitari/wargus/releases/tag/coda-preview-6) · [Renderer reference](https://github.com/CodaLilitari/stratagus/blob/coda-preview-6/doc/SDL3.md)

## Choose the correct source

Both forks use the tag `coda-preview-6`. The default branches keep the upstream code baseline plus fork documentation. The release branches combine the focused gameplay changes with the SDL3 and presentation work. Use the tags below to reproduce the preview. If you use the source kit instead, apply its patches only to the upstream bases named in BUILD.md.

| Component | Tagged commit | Dependency submodule |
| --- | --- | --- |
| Stratagus | [e8e1de735cda](https://github.com/CodaLilitari/stratagus/commit/e8e1de735cda649f6be54050e6c7431ee3ea9012) | [f6d887606551](https://github.com/Wargus/dependencies/tree/f6d8876065510eeb713033e253e942d6785b8577) |
| Wargus | [8c2d1de7556d](https://github.com/CodaLilitari/wargus/commit/8c2d1de7556d79750ee2f14adee75026678cdb35) | [9088a689aabc](https://github.com/Wargus/dependencies/tree/9088a689aabc9c04bc68d58443302da7bd3fa2d6) |

## Build on Windows x64

Start in an empty workspace using an x64 developer PowerShell with Git, CMake and the C++ toolchain for Visual Studio 2026. The following commands put build outputs beside the repositories. Source ZIPs from GitHub omit submodules. Recursive clones initialize the pinned dependencies.

~~~powershell
git clone --branch coda-preview-6 --recursive https://github.com/CodaLilitari/stratagus.git stratagus
git clone --branch coda-preview-6 --recursive https://github.com/CodaLilitari/wargus.git wargus

cmake -S stratagus -B build-engine -G "Visual Studio 18 2026" -A x64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_VENDORED_SDL=ON -DBUILD_VENDORED_LUA=ON -DBUILD_VENDORED_MEDIA_LIBS=ON -DBUILD_TESTING=ON -DENABLE_STDIO_REDIRECT=ON
cmake --build build-engine --config Release --parallel 2 --target stratagus stratagus-pack stratagus_tests
ctest --test-dir build-engine -C Release --output-on-failure
~~~

The vendored build uses SDL 3.4.22, SDL_image 3.4.10 and SDL_mixer 3.2.6. [StratagusSDL3.cmake](https://github.com/CodaLilitari/stratagus/blob/coda-preview-6/cmake/StratagusSDL3.cmake) records their source URLs and SHA-256 hashes. For offline builds or installed SDKs, follow the [SDL3 instructions](https://github.com/CodaLilitari/stratagus/blob/coda-preview-6/doc/SDL3.md).

To compile the companion import and conversion tools, continue from the same workspace.

~~~powershell
cmake -S wargus -B build-game -G "Visual Studio 18 2026" -A x64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DENABLE_NSIS=OFF -DENABLE_VENDORED_LIBS=ON "-DSTRATAGUS=$PWD/build-engine/Release/stratagus.exe" "-DSTRATAGUS_INCLUDE_DIR=$PWD/stratagus/gameheaders"
cmake --build build-game --config Release --parallel 2 --target wartool pudconvert
~~~

For the release compiler path options and the exact source trees, see BUILD.md in the paired source kit. Toolchain or build path differences can change binary hashes.

## Run with compatible game data

Use your own extracted data with matching scripts. The [Wargus ZIP](https://github.com/CodaLilitari/wargus/releases/tag/coda-preview-6) includes both scripts and engine executables. Keep test profiles away from your usual saves. Replace these sample folders with your paths.

~~~powershell
$game = "C:\Games\Wargus-Preview6\data"
$profileRoot = "C:\Games\Wargus-Preview6\engine-test"
.\build-engine\Release\stratagus.exe -d $game -u $profileRoot -R direct3d11 -v 640x480 -W 1280x960
~~~

| Switch | What to check |
| --- | --- |
| `-R auto` | Let SDL pick a backend and check the renderer line in the log. |
| `-R direct3d11`, `-R direct3d12`, `-R vulkan`, `-R opengl` | Request one backend. Confirm what actually loaded on the current driver. Compatible GL shaders require OpenGL. |
| `-R software` | Compare the same map without a GPU presentation backend. |
| `-v 640x480 -W 1280x960` | Keep the logical screen at 640 × 480 and request a 2× window. This overrides the saved startup scale. |
| `-H off` | Disable local replacements for this run. Compare with a verified pack using `-H` and its directory. |

The CPU draws the logical map. SDL presents it through the selected backend. Changes to presentation leave the simulation grid and hit testing in game coordinates. Indexed detail can use a 2× layer while unsupported draws retain the original pixels. See the [media API](https://github.com/CodaLilitari/stratagus/blob/coda-preview-6/doc/LocalMedia.md) and [Wargus recipe](https://github.com/CodaLilitari/wargus/blob/coda-preview-6/recipes/README.md).

## What changed in Preview 6

- **Scouting and trees.** If you see a tree fall, its tile changes on the minimap. A clearing hidden by fog appears when you scout it. Opening the map from a save follows the same visibility rules.
- **Building clicks.** Small drags can select one building. An exact hit on a worker still wins over the narrow edge of an adjacent building. The engine reads the button position even if there was no previous mouse movement.
- **Skirmish AI.** With the paired Wargus scripts, a Castle requires Stables, a Blacksmith and an Elven Lumber Mill. A Fortress requires an Ogre Mound, a Blacksmith and a Troll Lumber Mill. The computer can retry an upgrade when the last requirement is ready. Campaigns keep their existing setup.
- **Loading a save.** The engine restores the match rules recorded in the save. Use a new skirmish to try the stricter checks. Existing upgrades stay in place.

## Construction and saves

In the paired Wargus game, start a fresh **Custom Game** and choose **Land Attack** on **Normal**. The plan aims for two halls including the starting base and two barracks. With two completed halls it can request a third barracks later. Upgraded halls count. Long harvesting routes can still trigger extra depots.

If a worker loses its build order before placing a foundation, the AI can retry. An old save can still contain a stalled order. Load a save from before the interruption or start a fresh game. Keep multiplayer peers on matching previews.

## Optional updates and rollback

For the standalone engine, drag a compatible data folder onto **Play Stratagus.cmd**. If you have the Wargus package, use its included updater for both components. Close the game and open **Manage Updates.cmd** in the installation folder.

| Menu choice | What happens |
| --- | --- |
| **1** | Enable automatic updates for this folder. The included launchers check GitHub for a newer Coda preview before play. |
| **2** | Turn automatic updates off. This is the default for new installations. |
| **3** | Check for a new version without installing it. |
| **4** | Update once. |
| **5** | Restore the last version saved by the updater and disable automatic updates. |

Running the engine directly skips the check. The helper verifies the ZIP signature and managed files, preserves profiles and media, and stops if a managed file has local edits. It needs .NET Framework 4.8 or newer and a writable local folder. The executables have no Authenticode signature.

[Update instructions and public key](https://github.com/CodaLilitari/wargus/blob/coda-preview-6/tools/coda-update/README.md) · [Previous release](https://github.com/CodaLilitari/stratagus/releases/tag/coda-preview-5)

## Scripted menu and AI tests

With the tagged Wargus checkout and an extracted data copy, the following commands exercise the game widgets without a manual playthrough. Use a fresh profile for each test. The engine loads the specified Lua startup script, so run only reviewed scripts from a trusted checkout. Run one command at a time and inspect its log before starting the next test.

~~~powershell
.\build-engine\Release\stratagus.exe -d $game -u "$PWD\test-display" -g -c "$PWD\wargus\tests\display_options.lua"
.\build-engine\Release\stratagus.exe -d $game -u "$PWD\test-media" -g -c "$PWD\wargus\tests\media_options.lua"
.\build-engine\Release\stratagus.exe -d $game -u "$PWD\test-land" -g -c "$PWD\wargus\tests\land_build_orders.lua"
~~~

Look for `DISPLAY_OPTIONS_PASSED`, `MEDIA_OPTIONS_PASSED` and `LAND_BUILD_ORDERS_OK` respectively in standard output or the redirected `stdout.txt`. A new profile without a pack reports zero for the three media counts. The first two tests check the dialogs. The third checks the Land Attack construction plan. Verify actual files separately with the pack builder and test presentation in a match.

The paired regression in `wargus/tests/ai_upgrade_requirements.lua` needs a Battle.net Edition extraction with Skirmish and Murky River. Run it with a new empty profile using the command in the file header. Look for `AI_UPGRADE_REQUIREMENTS_OK`. The test queues each upgrade with one missing building, supplies it later and checks that the pending request completes. The engine tests use synthetic surfaces and units for fog and click handling.

## Verification scope

The Windows release passed 108 engine tests and 11 Wargus checks. They included loading Preview 5 and Preview 6 saves, each of the six missing prerequisites and two 75,000-cycle matches. The Battle.net Edition test ran on five Windows renderers. Four short multiplayer starts used two local peers and AI. The updater passed 239 offline assertions. Both Preview 5 packages installed Preview 6 from the public release and rolled back in disposable folders.

These checks do not cover every GPU, an entire campaign, network latency or mixed builds. For a reproducible report, include the two commit IDs, game edition, map, requested and actual renderer, display mode, pack settings and the shortest failing sequence. Review any logs for private paths first.
