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
def test_saved_ai_forces(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """Scripted forces keep their assigned units and slots across the autosave."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "forces.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Two forces", 2, 64, 64, 1)\n'
    )
    (maps / "forces.sms").write_text(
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
SetAiType(1, "test-forces")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
CreateUnit("unit-grunt", 1, {44, 42})
CreateUnit("unit-axethrower", 1, {44, 46})
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_forces.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def forces(name: str):
        data = gzip.decompress((user_dir / "wc2" / "save" / name).read_bytes())
        groups = re.findall(
            rb'"force", \{(\d+),.*?"units", \{([^}]*)\},\s+"state", (-?\d+)',
            data,
            re.DOTALL,
        )
        return {int(i): (units, state) for i, units, state in groups if state != b"-1"}

    deployed = forces("deployed.sav.gz")
    assert b"unit-grunt" in deployed[25][0]
    assert b"unit-axethrower" in deployed[1][0]
    assert forces("reloaded.sav.gz") == deployed, "AI force assignment lost"
    released = forces("released.sav.gz")
    # Releasing the attack changes its state to waiting. The AI may
    # already have recruited the grunt again by the next tick.
    assert released[25][1] == b"0" and deployed[25][1] != b"0"
    assert released[1] == deployed[1]
    assert forces("after-release.sav.gz") == released
