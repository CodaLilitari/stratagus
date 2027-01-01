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
def test_units_inside_container_on_load(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """Miners of the same size should remain in their saved order inside the mine."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "cargo.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Inside the mine", 2, 64, 64, 1)\n'
    )
    (maps / "cargo.sms").write_text(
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
SetAiType(1, "test-cargo")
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
    driver = repo_root / "pytests" / "lua" / "wargus_cargo.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def occupants(name: str):
        data = gzip.decompress((user_dir / "wc2" / "save" / name).read_bytes())
        return re.findall(rb'"units-contained", \{([^}]+)\}', data)

    original = occupants("autosave.sav.gz")
    assert any(group.count(b'"U') >= 2 for group in original)
    assert occupants("resumed.sav.gz") == original, "Container order changed on load"
