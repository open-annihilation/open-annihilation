#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Turn the Full 3D view all the way round over crowded Kingdoms maps.

Given "stops", move the view a little and let it rest instead, ten times.

Each run places one of every unit type about the middle of the view and draws
72 frames, one each 15 degrees at three tilts, by the processor, so the check
never skips. The report says how many frames did not show the angle and the
zoom asked for, and how many had a frame on the small map that marks other
ground than the view shows: those 72, then twelve at the map's far corner, six
zooms turned and the same six from above, the last pixel on pixel. A corner of
the view that shows a hill or ground past the map is not compared.

ulasem arena is the biggest map and has the most features, and Grimm Farms is
the densest.

A camera that comes to rest may have its pictures packed afresh for the frame
it rests on. That is a pause, so each stop may pack them once and no more.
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
STOP_RUNS = (("ulasem arena", 50), ("Grimm Farms", 50))
STOPS = 10


def play(game, name, percent, **settings):
    """Run the game's check over one map, and return its exit code and its report."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        (home / "preferences.conf").write_text(native_offline.preferences_text(), encoding="utf-8")
        (home / "events.json").write_text(json.dumps(
            {"steps": [], "random_start_locations": False, "full_turn": percent, **settings}),
            encoding="utf-8")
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
    return result.returncode, result.stdout.decode("cp1252", errors="replace")


def turn(game, name, percent):
    """Turn the view over one map, and return what is wrong, or nothing, with the game's line."""
    code, report = play(game, name, percent)
    found = re.search(r"^Full turn: zoom \S+, [1-9]\d+ units, 72 frames, 0 not as asked\.$", report, re.M)
    marked = re.search(r"^Small map: 84 frames, 0 that mark other ground than the view shows, "
                       r"[1-9]\d* corners compared\.$", report, re.M)
    if code or not found or not marked:
        return f"{name} at {percent}%: the game exited {code}\n{report[-4000:]}", ""
    return "", f"{name}: {found[0]} {marked[0]}"


def stop(game, name, percent):
    """Stop the view over one map, and return what is wrong, or nothing, with the repacks."""
    code, report = play(game, name, percent, camera_stops=STOPS)
    repacks = [int(count) for count in re.findall(r"^Camera stop \d+: (\d+) repacks,", report, re.M)]
    whole = re.search(rf"^Camera stops: .*, {STOPS} stops, [1-9]\d* repacks, 0 not as asked\.$", report, re.M)
    line = f"{name} at {percent}%: {repacks} repacks at the stops"
    if code or not whole or len(repacks) != STOPS:
        return f"{line}, the game exited {code}\n{report[-4000:]}", ""
    if max(repacks) > 1:
        return f"{line}, more than one", ""
    return "", line


def main(game, what="turn"):
    """Turn or stop the view over every map at once."""
    if "OA_KINGDOMS_GAME_DIR" not in os.environ:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    runs, check = {"turn": (RUNS, turn), "stops": (STOP_RUNS, stop)}[what]
    with ThreadPoolExecutor(max_workers=len(runs)) as pool:
        done = list(pool.map(lambda run: check(game, *run), runs))
    for _, line in done:
        if line:
            print(line)
    wrong = [problem for problem, _ in done if problem]
    if wrong:
        sys.exit("\n".join(wrong))


if __name__ == "__main__":
    main(*sys.argv[1:])
