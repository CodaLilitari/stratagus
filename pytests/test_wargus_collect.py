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
def test_worker_collect_reassignment(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """The AI can send other miners to harvest wood while a worker returns gold."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    # All workers start within reach of a mine and trees.
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "harvest.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Switch resources", 2, 64, 64, 1)\n'
    )
    (maps / "harvest.sms").write_text(
        """SetStartView(0, 12, 15)
SetStartView(1, 43, 43)
SetPlayerData(0, "RaceName", "human")
SetPlayerData(1, "RaceName", "orc")
SetPlayerData(15, "RaceName", "neutral")
LoadTileModels("scripts/tilesets/summer.lua")
for y = 0, 63 do
  for x = 0, 63 do SetTile(96, x, y, 0) end
end
for y = 43, 49 do
  for x = 35, 38 do SetTile(112, x, y, 100) end
end
if MapUnitsInit then MapUnitsInit() end
SetAiType(1, "test-collect")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
SetResourcesHeld(CreateUnit("unit-gold-mine", 15, {50, 43}), 20000)
CreateUnit("unit-pig-farm", 1, {40, 49})
CreateUnit("unit-pig-farm", 1, {43, 49})
for y = 42, 46 do CreateUnit("unit-peon", 1, {45, y}) end
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_collect.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def assignments(name: str):
        data = gzip.decompress((user_dir / "wc2" / "save" / name).read_bytes())
        peons = re.findall(
            rb'^Unit\((\d+), \{"type", "unit-peon", "player", 1,.*?'
            rb'"resources-held", (\d+),.*?"current-res", (\d+),',
            data,
            re.MULTILINE | re.DOTALL,
        )
        assert len(peons) == 5
        return {slot: (int(carried), int(task)) for slot, carried, task in peons}

    before = assignments("miners.sav.gz")
    after = assignments("workers.sav.gz")
    # Resource IDs 1 and 2 are gold and wood in Wargus.
    assert all(task == 1 for _, task in before.values())
    returning = [slot for slot, (carried, _) in before.items() if carried]
    assert returning and all(after[slot][1] == 1 for slot in returning)
    assert any(task == 2 for _, task in after.values()), "AI reassignment failed"
