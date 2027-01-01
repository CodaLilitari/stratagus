from __future__ import annotations

import gzip
import os
import subprocess
from pathlib import Path

import pytest

from helpers import write_wargus_preferences


@pytest.mark.gui
@pytest.mark.slow
def test_dead_worker_loses_suspended_order(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """A dead worker cannot resume mining or retain itself through the suspended order."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "fallen.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("A crowded mine", 2, 64, 64, 1)\n'
    )
    (maps / "fallen.sms").write_text(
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
SetAiType(1, "test-fallen")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
SetResourcesHeld(CreateUnit("unit-gold-mine", 15, {52, 43}), 100000)
CreateUnit("unit-pig-farm", 1, {40, 49})
CreateUnit("unit-pig-farm", 1, {43, 49})
CreateUnit("unit-pig-farm", 1, {40, 52})
CreateUnit("unit-pig-farm", 1, {43, 52})
for i = 0, 8 do
  CreateUnit("unit-peon", 1, {45 + math.floor(i / 5), 42 + i % 5})
end
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_fallen.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    env["STRATAGUS_TEST_MAP"] = (maps / "fallen.smp").as_posix()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def slot(name: str):
        data = gzip.decompress((user_dir / "wc2" / "save" / name).read_bytes())
        assert b'\nUnit(7, ' in data
        return data.split(b'\nUnit(7, ', 1)[1].split(b'\nUnit(', 1)[0]

    working = slot("autosave.sav.gz")
    assert b'"type", "unit-peon"' in working
    assert b'"action-resource"' in working
    corpse = slot("fallen.sav.gz")
    assert b'"action-die"' in corpse
    assert b'"saved-order"' not in corpse, "The fallen worker still has a suspended order"
