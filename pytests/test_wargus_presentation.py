from __future__ import annotations

import gzip
import os
import subprocess
from pathlib import Path

import pytest

from helpers import write_wargus_preferences


@pytest.mark.gui
@pytest.mark.slow
def test_saved_map_search_path(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """Loading a save should find the same custom map as starting the game."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "local-presentation.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("A local fixture", 2, 64, 64, 1)\n'
        'MapPresentationLoaded()\n'
    )
    (maps / "local-presentation.sms").write_text(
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
SetAiType(1, "test-presentation")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
"""
    )
    for suffix in [".smp", ".sms"]:
        source = maps / ("local-presentation" + suffix)
        (maps / ("local-presentation-long" + suffix)).write_bytes(source.read_bytes())
    driver = repo_root / "pytests" / "lua" / "wargus_presentation.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    saves = user_dir / "wc2" / "save"
    assert (saves / "autosave.sav.gz").exists()
    assert (saves / "found.sav.gz").exists(), "Local map presentation skipped on reload"
    saved = gzip.decompress((saves / "found.sav.gz").read_bytes())
    assert b'SaveFile = "maps/test/local-presentation.smp"' in saved
