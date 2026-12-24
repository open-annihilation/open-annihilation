#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Turn the Full 3D view all the way round over crowded Total Annihilation maps.

Each run places one of every unit type about a map's middle and draws 72
frames, one each 15 degrees at three tilts, by the processor, so the check
never skips. The game compares the angle and the zoom of every frame with what
was asked, and exits 1 when one differs.

Town & Country was the map whose pictures filled the renderer's atlas, so that
the view stood still, as it did on Plains and Passes. Seven Islands is the
biggest map and Canal Crossing the one with the most scenery. Zoom 0 is the
whole map.
"""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import native_offline

RUNS = (("Town & Country", "0.5"), ("Town & Country", "1.25"), ("Canal Crossing", "0.5"),
        ("Plains and Passes", "0"), ("Seven Islands", "0"))
FRAMES = 72


def turn(game, data, name, zoom):
    """Turn the view over one map, and return what is wrong, or nothing, with the game's line."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        (home / "preferences.conf").write_text(native_offline.preferences_text(), encoding="utf-8")
        result = subprocess.run(
            [game, "--game-dir", data, "--check-live-renderer", "--skip-intro", "--mute",
             "--user-folder", home, "--data-dir", home / "data",
             "--preferences-file", home / "preferences.conf"],
            env=dict(os.environ, HOME=folder, OA_FULL_TURN=name, OA_FULL_TURN_ZOOM=zoom,
                     OA_LIGHT_MACHINE="0", SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=280, check=False,
        )
    report = result.stdout.decode("utf-8", errors="replace")
    found = re.search(rf"^full turn: .*, {FRAMES} frames, 0 not as asked$", report, re.M)
    if result.returncode or not found:
        return f"{name} at zoom {zoom}: the game exited {result.returncode}\n{report}", ""
    return "", found[0]


def main(game, data):
    """Turn the view over every map at once."""
    with ThreadPoolExecutor(max_workers=len(RUNS)) as pool:
        done = list(pool.map(lambda run: turn(game, data, *run), RUNS))
    for _, line in done:
        if line:
            print(line)
    wrong = [problem for problem, _ in done if problem]
    if wrong:
        sys.exit("\n".join(wrong))


if __name__ == "__main__":
    main(*sys.argv[1:])
