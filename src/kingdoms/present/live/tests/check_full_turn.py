#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Turn the Full 3D view all the way round over crowded Kingdoms maps.

Each run places one of every unit type about the middle of the view and draws
72 frames, one each 15 degrees at three tilts, by the processor, so the check
never skips. The report says how many frames did not show the angle and the
zoom asked for.

ulasem arena is the biggest map and has the most features, and Grimm Farms is
the densest.
"""

from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "tools"))
import native_offline

RUNS = (("ulasem arena", 50), ("ulasem arena", 400), ("Grimm Farms", 50), ("Grimm Farms", 100))


def turn(game, name, percent):
    """Turn the view over one map, and return what is wrong, or nothing, with the game's line."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        (home / "preferences.conf").write_text(native_offline.preferences_text(), encoding="utf-8")
        (home / "events.json").write_text(json.dumps(
            {"steps": [], "random_start_locations": False, "full_turn": percent}), encoding="utf-8")
        result = subprocess.run(
            [game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute",
             "--renderer=full-3d", "--check-live-renderer", "--terrain", name,
             "--resolution", "1920x1080", "--seed", "7", "--match-ticks", "20",
             "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"], "--snapshot", home / "frame.ppm",
             "--preferences-file", home / "preferences.conf",
             "--input-events", home / "events.json"],
            env=dict(os.environ, HOME=folder, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=280, check=False,
        )
    report = result.stdout.decode("cp1252", errors="replace")
    found = re.search(r"^Full turn: zoom \S+, [1-9]\d+ units, 72 frames, 0 not as asked\.$", report, re.M)
    if result.returncode or not found:
        return f"{name} at {percent}%: the game exited {result.returncode}\n{report[-4000:]}", ""
    return "", f"{name}: {found[0]}"


def main(game):
    """Turn the view over every map at once."""
    if "OA_KINGDOMS_GAME_DIR" not in os.environ:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    with ThreadPoolExecutor(max_workers=len(RUNS)) as pool:
        done = list(pool.map(lambda run: turn(game, *run), RUNS))
    for _, line in done:
        if line:
            print(line)
    wrong = [problem for problem, _ in done if problem]
    if wrong:
        sys.exit("\n".join(wrong))


if __name__ == "__main__":
    main(*sys.argv[1:])
