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
def test_ai_depot_policy_after_loading(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """An AI script can turn off new depots for distant resources once."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "depots.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Manual depots", 2, 64, 64, 1)\n'
    )
    (maps / "depots.sms").write_text(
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
SetAiType(1, "test-depots")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {6, 47})
CreateUnit("unit-pig-farm", 1, {6, 52})
CreateUnit("unit-peon", 1, {47, 47})
SetResourcesHeld(CreateUnit("unit-gold-mine", 15, {55, 47}), 20000)
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_depots.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    env["STRATAGUS_TEST_MAP"] = (maps / "depots.smp").as_posix()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def saved(name: str):
        return gzip.decompress((user_dir / "wc2" / "save" / (name + ".sav.gz")).read_bytes())

    def queue(name):
        data = saved(name)
        return re.search(rb'^  "building", \{(.*)\}', data, re.M)[1]

    assert queue("live") == b""
    assert queue("reload") == queue("live"), "Reloading enabled AI depot requests"
    for name in ("autosave", "live", "reload"):
        assert b'"build-depots", false' in saved(name)
