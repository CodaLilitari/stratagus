from __future__ import annotations

import os
import subprocess
from pathlib import Path

import pytest

from helpers import write_wargus_preferences


@pytest.mark.gui
@pytest.mark.slow
def test_sequential_single_player_loads_with_different_slots(
    repo_root: Path, stratagus_bin: str, extracted_wargus_data: Path, gui_env, tmp_path: Path
):
    """Commands scheduled by a prior game must not pause a new single-player game."""
    user_dir = tmp_path / "user"
    write_wargus_preferences(user_dir)
    driver = repo_root / "pytests" / "lua" / "wargus_save_reload.lua"
    cmd = [
        stratagus_bin, "-d", str(extracted_wargus_data), "-u", str(user_dir),
        "-W", "640x480", "-v", "640x480", "-c", str(driver), "-G",
    ]

    env = gui_env.copy()
    if os.name == "nt":
        env.update(USERPROFILE=str(tmp_path), APPDATA=str(tmp_path))

    # Generate the inputs in independent games, then load both in one process.
    for mode in ("0", "1", "reload"):
        proc = subprocess.run(
            [*cmd, mode], cwd=tmp_path, env=env, capture_output=True, timeout=30
        )
        log = (proc.stdout + proc.stderr).decode(errors="replace")
        # Some Windows builds redirect output before parsing the user directory.
        if os.name == "nt":
            for name in ("stdout.txt", "stderr.txt"):
                for file in tmp_path.rglob(name):
                    log += file.read_text(errors="replace")
        assert proc.returncode == 0, log
        assert "out of sync" not in log.lower(), log
        if mode != "reload":
            assert (user_dir / "wc2" / "save" / f"slot{mode}.sav.gz").is_file(), log
        else:
            assert "PYTEST_RELOADED_SLOT 0 90" in log, log
            assert "PYTEST_RELOADED_SLOT 1 90" in log, log
