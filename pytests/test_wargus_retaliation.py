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
def test_retaliation_after_loading(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """Loading must preserve how long a unit defers restoring its previous order."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "retaliation.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Retaliation cooldown", 2, 64, 64, 1)\n'
    )
    (maps / "retaliation.sms").write_text(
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
SetAiType(1, "test-retaliation")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_retaliation.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    env["STRATAGUS_TEST_MAP"] = (maps / "retaliation.smp").as_posix()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def saved(name: str):
        return gzip.decompress((user_dir / "wc2" / "save" / (name + ".sav.gz")).read_bytes())

    def counter(name: str) -> int:
        data = saved(name)
        match = re.search(rb'"under-attack", (\d+)', data)
        return int(match[1]) if match else 0

    assert counter("reload") > 0, "Loading dropped the unit retaliation counter"
    assert 0 < counter("live") < counter("autosave") <= 128
    assert counter("reload") == counter("live")
    for name in ("live-later", "reload-later"):
        assert counter(name) == 0
