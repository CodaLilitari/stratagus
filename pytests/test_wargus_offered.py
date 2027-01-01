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
def test_pending_attack_target_after_loading(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """The target held by a pending offer must be released on both timelines."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir, {"MusicEnabled": False, "EffectsEnabled": False})
    maps = tmp_path / "maps" / "test"
    maps.mkdir(parents=True)
    (maps / "offered.smp").write_text(
        'DefinePlayerTypes("person", "computer")\n'
        'PresentMap("Pending target", 2, 64, 64, 1)\n'
    )
    (maps / "offered.sms").write_text(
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
SetAiType(1, "test-offered")
CreateUnit("unit-town-hall", 0, {3, 3})
CreateUnit("unit-great-hall", 1, {40, 43})
"""
    )
    driver = repo_root / "pytests" / "lua" / "wargus_offered.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver),
    ]
    env = gui_env.copy()
    env["STRATAGUS_TEST_MAP"] = (maps / "offered.smp").as_posix()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)

    def saved(name: str):
        return gzip.decompress((user_dir / "wc2" / "save" / (name + ".sav.gz")).read_bytes())

    def refs(name: str) -> dict[int, int]:
        return {
            int(slot): int(count)
            for slot, count in re.findall(rb"^Unit\((\d+), [^\n]*\n[^\n]*\"refs\", (\d+)", saved(name), re.M)
        }

    assert refs("live-later") == refs("reload-later"), "Leaked the pending target reference"
    offer = re.compile(rb'"offered-target", "(U[0-9A-Fa-f]+)"')
    pending = offer.findall(saved("autosave"))
    assert len(pending) == 1, "No pending target at autosave"
    slot = int(pending[0][1:], 16)
    assert refs("autosave")[slot] == 2
    assert offer.findall(saved("live")) == pending == offer.findall(saved("reload"))
    for name in ("live-later", "reload-later"):
        assert not offer.findall(saved(name))
        assert refs(name)[slot] == 1
