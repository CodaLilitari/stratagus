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
def test_miner_sight_after_loading(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """Tiles around a mine must return to fog when its last worker leaves."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "inside.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Mine sight", 2, 64, 64, 1)\n'
    )
    (maps / "inside.sms").write_text(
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
SetAiType(1, "test-inside")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
SetResourcesHeld(CreateUnit("unit-gold-mine", 15, {22, 15}), 20000)
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_inside.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    env["STRATAGUS_TEST_MAP"] = (maps / "inside.smp").as_posix()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def saved(name: str):
        return gzip.decompress((user_dir / "wc2" / "save" / (name + ".sav.gz")).read_bytes())

    assert saved("autosave").count(b'"host-info"') == 1

    def explored(name):
        data = saved(name)
        assert b'"host-info"' not in data
        fields = data.split(b'"map-fields", {', 1)[1].split(b"SlotUsage(", 1)[0]
        tiles = re.findall(rb"\{\s*\d+,\s*\d+,\s*\d+,\s*\d+[^{}]*\}", fields)
        assert len(tiles) == 64 * 64
        # The map writes this flag only for previously seen tiles outside vision.
        return {i for i, tile in enumerate(tiles) if b'"explored", 0' in tile}

    live = explored("live")
    assert 15 * 64 + 22 in live
    assert explored("reload") == live, "A worker left sight behind at the mine"
