#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A headless Kingdoms launch reports whether the map picker keeps a wide map.

`base` layers an empty mod folder, so the picker leaves out a map past 1280
cells. `raised` layers a profile whose limits.map-side is 2040, so the picker
keeps that map. The game writes the map into the mod folder.
"""

import os
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline

RAISED = """oamod: 1
id: wide-map
name: t
version: "1"
requires: {base: tak-30bb, catalogue: 1}
author: {name: unknown}
packaging: {revision: 1, date: 2026-10-04, packager: t}
limits: {map-side: 2040}
"""

KEPT = "map side check: the map picker kept Wide at 2040"
LEFT_OUT = (
    'map side check: the map picker left out Wide; '
    '"This map is larger than this game plays."'
)


def main():
    """Run the named game and require the picker's line for this mode."""
    if len(sys.argv) != 3 or sys.argv[1] not in ("base", "raised"):
        sys.exit("usage: check_native_map_side.py base|raised GAME")
    mode = sys.argv[1]
    game = sys.argv[2]
    if not os.environ.get("OA_KINGDOMS_GAME_DIR"):
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    expect = KEPT if mode == "raised" else LEFT_OUT
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-map-side-") as folder:
        root = Path(folder)
        mod = root / "mod"
        mod.mkdir()
        command = [
            game,
            "--game",
            "kingdoms",
            "--mod-dir",
            str(mod),
            "--check-map-side",
            "--headless-check",
            "--skip-intro",
            "--mute",
            "--user-folder",
            str(root / "user"),
        ]
        if mode == "raised":
            profile = mod / "oamod.yaml"
            profile.write_text(RAISED, encoding="utf-8")
            command[5:5] = ["--mod", str(profile)]
        env = os.environ.copy()
        env["SDL_VIDEO_DRIVER"] = "dummy"
        env["SDL_AUDIO_DRIVER"] = "dummy"
        env["SDL_RENDER_DRIVER"] = "software"
        result = subprocess_run(command, env)
        if result.returncode != 0 or expect not in result.stdout:
            sys.exit(
                f"status {result.returncode}, wanted {expect!r}\n"
                f"{result.stdout}\n{result.stderr}"
            )
        print("kingdoms map side", mode)


def subprocess_run(command, env):
    """Runs the game and keeps its text."""
    import subprocess

    return subprocess.run(
        command, env=env, capture_output=True, text=True, timeout=600, check=False
    )


if __name__ == "__main__":
    main()
