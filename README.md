# Stratagus · Coda Preview 6

**Playing Warcraft II?** [Download the matching Wargus update](https://github.com/CodaLilitari/wargus/releases/tag/coda-preview-6). It already includes this engine and needs your own extracted game data.

**Building or testing the engine?** [Get the Windows x64 engine](https://github.com/CodaLilitari/stratagus/releases/tag/coda-preview-6) or follow the [source and verification guide](doc/CodaPreview6.md). The Windows ZIPs include separate signature files on the release page. The executables have no Authenticode signature.

This fork uses SDL3 for input, audio and presentation on the [Preview 6 tag](https://github.com/CodaLilitari/stratagus/tree/coda-preview-6). Windows choices include Direct3D 11, Direct3D 12, Vulkan, OpenGL and software rendering. The CPU still draws the logical playfield. A game can opt into locally prepared media and expose picture settings in its menus.

- [Build settings and renderer switches](https://github.com/CodaLilitari/stratagus/blob/coda-preview-6/doc/SDL3.md)
- [Local texture, voice and movie packs](https://github.com/CodaLilitari/stratagus/blob/coda-preview-6/doc/LocalMedia.md)
- [Matching Wargus source](https://github.com/CodaLilitari/wargus/tree/coda-preview-6)

The default branch keeps the upstream code baseline with these fork notes. Check out the tag to compile the preview.

**Preview 6** refreshes felled trees when scouted and fixes missed building clicks. In a new Wargus skirmish, the AI waits for the required buildings before starting an upgrade. Saved games keep their recorded rules.

**Already on Preview 5?** Close the game and choose **4** in **Manage Updates.cmd** for a one-time update. [Automatic checks](https://github.com/CodaLilitari/wargus/blob/coda-preview-6/tools/coda-update/README.md) are off by default.

---

## Upstream Stratagus

    _______________________________________________________________________
         _________ __                 __
        /   _____//  |_____________ _/  |______     ____  __ __  ______
        \_____  \\   __\_  __ \__  \\   __\__  \   / ___\|  |  \/  ___/
        /        \|  |  |  | \// __ \|  |  / __ \_/ /_/  >  |  /\___ |
       /_______  /|__|  |__|  (____  /__| (____  /\___  /|____//____  >
               \/                  \/          \//_____/            \/
    ______________________                           ______________________
                          T H E   W A R   B E G I N S
           Stratagus - A free fantasy real time strategy game engine

[![Join the chat at https://gitter.im/Wargus](https://badges.gitter.im/Join%20Chat.svg)](https://gitter.im/Wargus?utm_source=badge&utm_medium=badge&utm_campaign=pr-badge&utm_content=badge)

[![Discord](https://img.shields.io/discord/780082494447288340?style=flat-square&logo=discord&label=discord)](https://discord.gg/dQGxaw3QfB)

Windows: [![Build Status](https://github.com/Wargus/stratagus/actions/workflows/windows.yml/badge.svg?branch=master)](https://github.com/Wargus/stratagus/actions/workflows/windows.yml)

Linux: [![Build Status](https://github.com/Wargus/stratagus/actions/workflows/ubuntu.yml/badge.svg?branch=master)](https://github.com/Wargus/stratagus/actions/workflows/ubuntu.yml)

macOS: [![Build Status](https://github.com/Wargus/stratagus/actions/workflows/macos.yml/badge.svg?branch=master)](https://github.com/Wargus/stratagus/actions/workflows/macos.yml)

### Upstream game downloads

The original projects publish their own game packages and platform builds.

|Game                             |Latest stable                                    |Latest unstable                                             |
|---------------------------------|-------------------------------------------------|------------------------------------------------------------|
|Wargus (Warcraft II)             |https://github.com/Wargus/wargus/releases/latest |https://github.com/Wargus/wargus/releases/tag/master-builds |
|War1gus (Warcraft: Orcs & Humans)|https://github.com/Wargus/war1gus/releases/latest|https://github.com/Wargus/war1gus/releases/tag/master-builds|
|Stargus (StarCraft)              |https://github.com/Wargus/stargus/releases/latest|https://github.com/Wargus/stargus/releases/tag/master-builds|

### Contributing

If you want to contribute, there is a video that details how to set up a development environment on Windows using VSCode here: https://youtu.be/c1Zm7tt_QtQ

Read 'doc/index.html' for general information and license information.
Read 'doc/install.html' for Stratagus installation instructions.
Read 'doc/changelog.html' for the Stratagus changelog.

The Windows, macOS and Linux builds are all done on GitHub Actions, so check
those for steps that work.
