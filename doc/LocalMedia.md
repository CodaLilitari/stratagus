# Local media packs

Build the `stratagus-pack` target alongside Stratagus. Use the game's
version 1 recipe and your own extracted data. The Wargus recipe is
`recipes/hd-v1.properties`. The engine and tool do not need network access.

```sh
cmake --build ../stratagus-build --config Release --parallel 2 --target stratagus-pack
stratagus-pack --data /games/wargus/data --recipe /games/wargus/data/recipes/hd-v1.properties --output /games/wargus/profile/packs/hd-v1 --ffmpeg /usr/bin/ffmpeg
stratagus-pack --data /games/wargus/data --output /games/wargus/profile/packs/hd-v1 --verify
stratagus -d /games/wargus/data -u /games/wargus/profile -v 640x480 -W 1280x960
```

Use a new directory outside the data tree. The builder works in a sibling
staging folder and verifies the manifest before installing the pack. To
build a subset pass one or more group flags. A group without matching files
is skipped. Without flags all available groups are built.

| Option | Local input | Output |
| --- | --- | --- |
| `--textures` | PNG files below `graphics` | Scale2x, retaining palette indices for team colors |
| `--sounds` | WAV and gzipped WAV below `sounds` or `campaigns` | Windowed sinc interpolation to 48 kHz, 16-bit PCM |
| `--movies` | Theora files below `videos` with the .ogv extension | Lanczos enlargement to twice the width and height with copied audio |

Only movies require an FFmpeg executable with libtheora and Ogg support in
the tool. Keep the generated files private. The processing preserves the
basic structure of the originals and cannot restore lost detail.

## Game integration

By default the engine looks for `packs/hd-v1/media-v1.tsv` under the user
directory. Pass `-H path` to select another folder or `-H off` to bypass
packs. A game must explicitly opt in to the individual groups before loading
assets. The Wargus **Video Options → Media** dialog saves the choice for the
next launch.

```lua
if SetMediaPackEnabled then
    SetMediaPackEnabled(true, true, false)  -- textures, sounds, movies
    local pack = GetMediaPackInfo()
    print(pack.textures.count, pack.sounds.active, pack.movies.verified, pack.skipped)
end
```

The manifest records byte sizes and CRC32 for the original and its
replacement. Treat packs as local build products. The engine checks each
pair on first use and caches the result for that session. A missing file
or changed checksum falls back to the original. Restart to test a replacement
pack after rebuilding it. Verification checks every listed pair.

The indexed sprite layer follows the ordinary game blit. It uses a 2×
presentation texture when a larger output is available and the logical
screen has at most 4,194,304 pixels. Alpha blends, unsupported formats
and sprites that the game has already resized can use the original pixels.
The engine keeps its normal hit boxes, palettes and logical map resolution.
Music, scripts, maps and saves do not participate in media lookup.
