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
def test_resource_orders_on_load(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """A miner blocked on the route keeps its retry count when loading a save."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "traffic.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Busy mine", 2, 64, 64, 1)\n'
    )
    (maps / "traffic.sms").write_text(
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
SetAiType(1, "test-traffic")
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
    driver = repo_root / "pytests" / "lua" / "wargus_traffic.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def retries(name: str):
        data = gzip.decompress((user_dir / "wc2" / "save" / name).read_bytes())
        return dict(re.findall(
            rb'"action-resource",[^\n]*?"worker", "(U[0-9A-Fa-f]+)",[^\n]*?blocked_moves = (\d+)',
            data,
        ))

    before = retries("autosave.sav.gz")
    assert before and all(0 < int(n) < 5 for n in before.values()), "Missing blocked moves"
    assert retries("resumed.sav.gz") == before
