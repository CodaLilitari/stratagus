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
def test_dying_units_leave_tiles_open_after_loading(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """Rebuilding the map cache must keep a dying unit passable."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "wreck.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Death animation occupancy", 2, 64, 64, 1)\n'
    )
    (maps / "wreck.sms").write_text(
        """SetStartView(0, 12, 15)
SetStartView(1, 43, 43)
SetPlayerData(0, "RaceName", "human")
SetPlayerData(1, "RaceName", "orc")
SetPlayerData(15, "RaceName", "neutral")
LoadTileModels("scripts/tilesets/summer.lua")
for y = 0, 63 do
  for x = 0, 63 do SetTile(96, x, y, 0) end
end
for y = 12, 24 do
  for x = 12, 24 do SetTile(16, x, y, 0) end
end
if MapUnitsInit then MapUnitsInit() end
SetAiType(1, "test-wreck")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_wreck.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    env["STRATAGUS_TEST_MAP"] = (maps / "wreck.smp").as_posix()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def saved(name: str):
        return gzip.decompress((user_dir / "wc2" / "save" / (name + ".sav.gz")).read_bytes())

    def occupied(name: str):
        data = saved(name)
        assert data.count(b'"action-die"') >= 2
        fields = data.split(b'"map-fields", {', 1)[1].split(b"Unit(", 1)[0]
        tiles = re.findall(rb"\{\s*\d+,\s*\d+,\s*\d+,\s*\d+[^{}]*\}", fields)
        assert len(tiles) == 64 * 64
        sea = {divmod(i, 64) for i, tile in enumerate(tiles) if b'"sea"' in tile}
        land = {divmod(i, 64) for i, tile in enumerate(tiles) if b'"ground"' in tile}
        return sea, land

    # Only the surviving ship (two by two) and footman should block movement.
    expected = ({(16, 20), (16, 21), (17, 20), (17, 21)}, {(30, 20)})
    assert occupied("autosave") == occupied("live") == expected
    assert occupied("reload") == expected, "Dying units blocked their tiles on reload"
