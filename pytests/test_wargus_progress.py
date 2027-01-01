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
def test_saved_building_animations(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """Loading keeps the script positions of a researching smithy and upgrading hall."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "progress.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Building activity", 2, 64, 64, 1)\n'
    )
    (maps / "progress.sms").write_text(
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
SetAiType(1, "test-progress")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
CreateUnit("unit-orc-barracks", 1, {45, 41})
CreateUnit("unit-orc-blacksmith", 1, {45, 46})
SetPlayerData(1, "Resources", "gold", 10000)
SetPlayerData(1, "Resources", "wood", 10000)
SetPlayerData(1, "Resources", "oil", 10000)
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_progress.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def progress(name: str):
        data = gzip.decompress((user_dir / "wc2" / "save" / name).read_bytes())
        buildings = {}
        for part in data.split(b"\nUnit("):
            action = re.search(rb'"action-(upgrade-to|research)"', part)
            if action:
                buildings[action[1]] = re.search(rb'"anim-data", (\{[^}]*\})', part)[1]
        assert set(buildings) == {b"research", b"upgrade-to"}
        return buildings

    # The engine writes the autosave after the cycle's actions. Compare
    # both buildings after the first action cycle following that save.
    progress("autosave.sav.gz")
    assert progress("continuous.sav.gz") == progress("resumed.sav.gz"), "Animation progress lost"
