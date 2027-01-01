from __future__ import annotations

import gzip
import os
import re
import subprocess
from pathlib import Path

import pytest

from helpers import write_wargus_preferences


def _state(data: bytes):
    cycle = re.search(rb"^GameCycle = (\d+)", data, re.MULTILINE)
    seed = re.search(rb"\bSyncRandSeed = (-?\d+)", data)
    headings = dict(re.findall(rb'^Unit\((\d+),.*?"direction", (\d+)', data, re.MULTILINE | re.DOTALL))
    assert cycle and seed and headings
    return int(cycle[1]), headings, int(seed[1]) & 0xFFFFFFFF


@pytest.mark.slow
@pytest.mark.parametrize(
    "filename",
    ["stratagus-753-crash-after-camera-move.sav.gz", "wargus-176-buggy-holy-vision.sav.gz"],
)
def test_loading_preserves_random_state(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, tmp_path: Path, filename: str
):
    """Loading units with saved directions must not consume simulation randomness."""
    fixture = repo_root / "pytests" / "fixtures" / "savegames" / "wargus" / filename
    original = gzip.decompress(fixture.read_bytes())
    user = tmp_path / "user"
    write_wargus_preferences(user, {"MusicEnabled": False, "EffectsEnabled": False})
    saves = user / "wc2" / "save"
    saves.mkdir(parents=True, exist_ok=True)
    # Re-save before the first game tick. Only the temporary copy gets this hook.
    with gzip.open(saves / "input.sav.gz", "wb") as f:
        f.write(original)
        f.write(b"""
GameStarting = function()
  assert(SaveGame("output.sav") == 0)
  Exit(0)
end
""")
    driver = repo_root / "pytests" / "lua" / "savegame_driver.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user),
        "-W", "640x480", "-v", "640x480", "-b", "-c", str(driver), "-G", "~save/input.sav.gz",
    ]
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))
    subprocess.run(cmd, cwd=tmp_path, env=env, timeout=30, check=True)
    current = gzip.decompress((saves / "output.sav.gz").read_bytes())
    cycle, headings, seed = _state(original)
    after_cycle, after_headings, after_seed = _state(current)
    assert after_cycle == cycle
    assert after_headings == headings
    assert after_seed == seed, "loading consumed simulation randomness"
