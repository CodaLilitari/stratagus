from __future__ import annotations

import gzip
import os
import re
import subprocess
from pathlib import Path

import pytest

from helpers import write_wargus_preferences


@pytest.mark.gui
@pytest.mark.slow
def test_fresh_process_restores_camera(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """A fresh process has no previous viewport geometry to fall back on."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "camera.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Viewport save", 2, 64, 64, 1)\n'
    )
    (maps / "camera.sms").write_text(
        """SetStartView(0, 12, 15)
SetStartView(1, 43, 43)
SetPlayerData(0, "RaceName", "human")
SetPlayerData(1, "RaceName", "orc")
SetPlayerData(15, "RaceName", "neutral")
LoadTileModels("scripts/tilesets/summer.lua")
for y = 0, 63 do
  for x = 0, 63 do SetTile(96, x, y, 0) end
end
if MapUnitsInit then MapUnitsInit() end
SetAiType(1, "test-camera")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_camera.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    env["STRATAGUS_TEST_MAP"] = (maps / "camera.smp").as_posix()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))

    def launch():
        subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    saves = user_dir / "wc2" / "save"
    viewport = re.compile(rb"^DefineViewports\([^)]*\)", re.M)

    def view(name):
        record = gzip.decompress((saves / (name + ".sav.gz")).read_bytes())
        return viewport.search(record).group()

    env.pop("STRATAGUS_CAMERA_SAVE", None)
    launch()
    original = view("camera")
    assert b'"viewport", {0, 0,' not in original
    env["STRATAGUS_CAMERA_SAVE"] = "camera"
    launch()
    assert view("arrival") == original, "Loading reset the camera"
    assert view("continued") == original

    # Three-value legacy tuples omit the sub-tile offset. Exercise a split
    # layout as well, without depending on the resolution of the last run.
    legacy = b'DefineViewports("mode", 1,\n  "viewport", {5, 6, -1},\n  "viewport", {27, 28, -1})'
    raw = gzip.decompress((saves / "camera.sav.gz").read_bytes())
    (saves / "legacy.sav.gz").write_bytes(gzip.compress(raw.replace(original, legacy)))
    env["STRATAGUS_CAMERA_SAVE"] = "legacy"
    launch()
    assert view("arrival") == view("continued") == legacy
