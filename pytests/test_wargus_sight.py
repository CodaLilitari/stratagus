from __future__ import annotations

import gzip
import os
import subprocess
from pathlib import Path

import pytest

from helpers import write_wargus_preferences


@pytest.mark.gui
@pytest.mark.slow
def test_sight_after_upgrade(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """A newly upgraded paladin should see a building one tile beyond a knight's sight."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "sight.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Sight after an upgrade", 2, 64, 64, 1)\n'
    )
    (maps / "sight.sms").write_text(
        """SetStartView(0, 12, 15)
SetStartView(1, 43, 43)
SetPlayerData(0, "RaceName", "human")
SetPlayerData(1, "RaceName", "orc")
SetPlayerData(0, "Resources", "gold", 5000)
SetPlayerData(0, "Resources", "wood", 5000)
SetPlayerData(0, "Resources", "oil", 5000)
SetPlayerData(15, "RaceName", "neutral")
LoadTileModels("scripts/tilesets/summer.lua")
for y = 0, 63 do
  for x = 0, 63 do SetTile(96, x, y, 0) end
end
if MapUnitsInit then MapUnitsInit() end
SetAiType(1, "test-sight")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
CreateUnit("unit-knight", 0, {25, 30})
CreateUnit("unit-pig-farm", 1, {30, 30})
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_sight.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    env["STRATAGUS_TEST_MAP"] = (maps / "sight.smp").as_posix()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def unit(name: str, slot: int):
        data = gzip.decompress((user_dir / "wc2" / "save" / name).read_bytes())
        start = f"\nUnit({slot}, ".encode()
        assert start in data
        return data.split(start, 1)[1].split(b'\nUnit(', 1)[0].split(b'\nDefineViewports', 1)[0]

    before = "before.sav.gz"
    after = "autosave.sav.gz"
    assert b'"type", "unit-knight"' in unit(before, 2)
    assert b'"type", "unit-paladin"' in unit(after, 2)
    assert b'"tile", {25, 30}' in unit(before, 2)
    assert b'"tile", {25, 30}' in unit(after, 2)
    assert b'"tile", {10, 10}' in unit("away.sav.gz", 2)
    assert b'"seen-by-player", "_X' in unit(before, 3)
    assert b'"seen-by-player", "XX' in unit(after, 3), "The upgraded unit did not reveal the farm"
    assert b'"refs", 1,' in unit(after, 3)
    assert b'"refs", 2,' in unit("away.sav.gz", 3)
    assert b'"seen-tile", {30, 30}' in unit("away.sav.gz", 3)
