from __future__ import annotations

import os
import subprocess
from pathlib import Path

import pytest

from helpers import write_wargus_preferences


@pytest.mark.gui
@pytest.mark.slow
def test_attack_move_acquires_tower_at_siege_range(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """A range-eight ballista can stop outside cannon range on attack-move."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    # Keep the imported game data untouched and both bases out of sight.
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "siege-range.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Attack move range", 2, 64, 64, 1)\n'
    )
    (maps / "siege-range.sms").write_text(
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
    driver = repo_root / "pytests" / "lua" / "wargus_attack_move.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    proc = subprocess.run(cmd, cwd=tmp_path, env=env, capture_output=True, timeout=30)
    log = (proc.stdout + proc.stderr).decode(errors="replace")
    if os.name == "nt":
        # Windows builds can redirect output before parsing the user directory.
        for name in ("stdout.txt", "stderr.txt"):
            for file in tmp_path.rglob(name):
                log += file.read_text(errors="replace")
    assert proc.returncode == 0, log
    assert "PYTEST_SIEGE_RANGE_OK" in log, log
