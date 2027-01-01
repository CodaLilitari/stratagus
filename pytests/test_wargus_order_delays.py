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
def test_restore_order_delays(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """Do not immediately repeat idle checks or drop an attack-move delay after loading."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    # Keep both bases clear of the test units.
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "order-delay.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Order timing", 2, 64, 64, 1)\n'
    )
    (maps / "order-delay.sms").write_text(
        """SetStartView(0, 12, 15)
SetStartView(1, 44, 43)
SetPlayerData(0, "RaceName", "human")
SetPlayerData(1, "RaceName", "orc")
SetPlayerData(15, "RaceName", "neutral")
LoadTileModels("scripts/tilesets/summer.lua")
for y = 0, 63 do
  for x = 0, 63 do SetTile(96, x, y, 0) end
end
if MapUnitsInit then MapUnitsInit() end
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {57, 57})
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_order_delays.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def delays(name: str):
        data = gzip.decompress((user_dir / "wc2" / "save" / name).read_bytes())
        return re.findall(rb'\{"action-([\w-]+)",[^\n]*?sleep = (\d+)', data)

    before = delays("orders.sav.gz")
    kinds = {kind for kind, ticks in before if int(ticks) > 0}
    assert kinds == {b"still", b"stand-ground", b"attack"}, "missing saved order delay"
    assert delays("resumed.sav.gz") == before
