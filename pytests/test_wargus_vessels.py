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
def test_naval_upgrades_after_tileset_load(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """Changing the tileset image during a load must preserve naval upgrades."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "vessels.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Ship upgrades", 2, 64, 64, 1)\n'
    )
    (maps / "vessels.sms").write_text(
        """SetStartView(0, 12, 15)
SetStartView(1, 43, 43)
SetPlayerData(0, "RaceName", "human")
SetPlayerData(1, "RaceName", "orc")
SetPlayerData(15, "RaceName", "neutral")
LoadTileModels("scripts/tilesets/summer.lua")
for y = 0, 63 do
  for x = 0, 63 do SetTile(96, x, y, 0) end
end
for y = 8, 51 do
  for x = 16, 36 do SetTile(16, x, y, 0) end
end
if MapUnitsInit then MapUnitsInit() end
SetAiType(1, "test-vessels")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_vessels.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    env["STRATAGUS_TEST_MAP"] = (maps / "vessels.smp").as_posix()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def new_ships(name):
        path = user_dir / "wc2" / "save" / (name + ".sav.gz")
        data = gzip.decompress(path.read_bytes())
        values = re.search(rb'ShipUpgradeStats = "([0-9,]+)"', data)
        assert values
        return [int(v) for v in values[1].split(b",")]

    before = new_ships("live")
    assert before == [2, 5, 2, 5, 3, 10]
    assert new_ships("reload") == before, "New submarines lost their cannon upgrades"
