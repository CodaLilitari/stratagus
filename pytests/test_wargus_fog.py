from __future__ import annotations

import gzip
import os
import subprocess
from pathlib import Path

import pytest

from helpers import write_wargus_preferences


@pytest.mark.gui
@pytest.mark.slow
def test_fog_after_loading(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """A scout leaving a building behind must put it back under fog, including after loading."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "fog.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Fog after loading", 2, 64, 64, 1)\n'
    )
    (maps / "fog.sms").write_text(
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
SetAiType(1, "test-fog")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
CreateUnit("unit-peasant", 0, {10, 10})
CreateUnit("unit-pig-farm", 1, {30, 30})
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_fog.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    env["STRATAGUS_TEST_MAP"] = (maps / "fog.smp").as_posix()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def farm(name: str, slot: int):
        data = gzip.decompress((user_dir / "wc2" / "save" / name).read_bytes())
        start = f"\nUnit({slot}, ".encode()
        assert start + b'{"type", "unit-pig-farm"' in data
        return data.split(start, 1)[1].split(b'\nUnit(', 1)[0].split(b'\nDefineViewports', 1)[0]

    assert b'"refs", 1,' in farm("autosave.sav.gz", 3)
    live = farm("live.sav.gz", 3)
    restored = farm("reload.sav.gz", 3)
    assert b'"refs", 2,' in live
    assert b'"seen-tile", {30, 30}' in live
    assert b'"refs", 2,' in restored, "A loaded building stayed visible after the scout left"
    assert b'"seen-tile", {30, 30}' in restored

    # A building placed while already in view must also return to fog on both paths.
    for name in ("live.sav.gz", "reload.sav.gz"):
        assert b'"refs", 2,' in farm(name, 4)
        assert b'"seen-tile", {26, 31}' in farm(name, 4)
