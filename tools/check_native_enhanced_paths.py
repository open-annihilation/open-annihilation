#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that Enhanced Mode, Revision 1, takes ground units round parked
units and keeps a patrol going.

Each battle is a headless skirmish on Lava Highground, the whole map known,
with a stage that places Core units on the level plateau and orders them at
tick 30; --trace-units records where each unit stands every tick.

1. Parked: eight Raiders are sent through a block of 24 parked A.K.s that
   stands across their way. At least six of them must come within
   REACHED map pixels of the point they were sent to within PARKED_TICKS:
   with Enhanced Mode off, six of them go round the block in about 20
   seconds; in Revision 1 as 0.9.3 to 0.9.5 played it, none ever arrives.
2. Patrol: twelve A.K.s patrol across the plateau. Each must still walk at
   least PATROL_WALK map pixels in the last PATROL_TAIL ticks of
   PATROL_TICKS: patrolling units that meet on the way back must not stand
   still for good, as half of them did in Revision 1 before 0.9.6.
"""
import argparse
import math
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import native_offline

RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))
SEED = 1
REVISION = "1"
PREFERENCES = """open-annihilation-preferences 1
"open-annihilation.first-run" "done"
"open-annihilation.update-check" "never"
"open-annihilation.content-updates" "never"
"Total Annihilation\\\\Skirmish|Player0Controller" "1"
"Total Annihilation\\\\Skirmish|Player0Side" "1"
"Total Annihilation\\\\Skirmish|Player1Controller" "2"
"Total Annihilation\\\\Skirmish|Player1Side" "0"
"Total Annihilation|NumSkirmishPlayers" "2"
"Total Annihilation|SkirmishMap" "Lava Highground"
"Total Annihilation|SkirmishLocation" "1"
"Total Annihilation|SkirmishMapping" "0"
"""
PARKED_STAGE = """group wall
formation 0 CORAK 24 1800 2000 12 40 south
group a
formation 0 CORRAID 8 1900 1750 4 48 south
at 30 move a 2000 2450
"""
PARKED_GOAL = (2000, 2450)
PARKED_TICKS = 2400
PARKED_ARRIVALS = 6
REACHED = 300
PATROL_STAGE = """group a
formation 0 CORAK 12 1650 1750 4 40 east
at 30 patrol a 2250 2400
"""
PATROL_TICKS = 4500
PATROL_TAIL = 900
PATROL_WALK = 600
FORMATION = re.compile(r"^stage: formation \d+ \S+ of player 0 .*: units (\d+) to (\d+)$", re.M)


def play(native, game_dir, workdir, name, stage_text, ticks):
    """Plays the stage; returns each sent unit's (tick, x, z) every tick."""
    folder = workdir / name
    folder.mkdir()
    stage = folder / f"{name}.stage"
    stage.write_text(stage_text, encoding="utf-8")
    preferences = folder / "preferences.conf"
    preferences.write_text(PREFERENCES, encoding="utf-8")
    result = subprocess.run(
        [*RUNNER, str(native), "--game-dir", str(game_dir), "--skip-intro", "--mute",
         "--headless-check", "--enhanced-revision", REVISION, "--seed", str(SEED),
         "--match-ticks", str(ticks), "--stage", str(stage),
         "--trace-digest", str(folder / "digest.bin"), "--trace-units", str(folder / "units.txt"),
         "--preferences-file", str(preferences), "--data-dir", str(folder / "data")],
        cwd=folder, env=dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
        stdin=subprocess.DEVNULL, timeout=900, check=False, capture_output=True, text=True,
        errors="replace")
    if result.returncode != 0:
        print(result.stdout[-4000:] + result.stderr[-4000:], end="")
        raise SystemExit(f"the {name} battle exited with {result.returncode}")
    ranges = FORMATION.findall(result.stdout)
    if not ranges:
        print(result.stdout[-4000:], end="")
        raise SystemExit(f"the {name} battle placed no formation")
    first, last = (int(value) for value in ranges[-1])
    tracks = {slot: [] for slot in range(first, last + 1)}
    with (folder / "units.txt").open(encoding="utf-8") as trace:
        for line in trace:
            fields = dict(word.split("=", 1) for word in line.split())
            slot = int(fields["slot"])
            if slot in tracks:
                tracks[slot].append((int(fields["tick"]), int(fields["x"], 16) >> 16,
                                     int(fields["z"], 16) >> 16))
    return tracks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--scratch-root", type=Path, required=True)
    args = parser.parse_args()
    native = args.native.resolve()
    game_dir = args.game_dir.resolve()
    args.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="enhanced-paths-", dir=args.scratch_root) as temporary:
        workdir = Path(temporary)

        tracks = play(native, game_dir, workdir, "parked", PARKED_STAGE, PARKED_TICKS)
        arrived = []
        for slot, points in sorted(tracks.items()):
            reached = next((tick for tick, x, z in points
                            if math.hypot(x - PARKED_GOAL[0], z - PARKED_GOAL[1]) < REACHED), None)
            if reached is not None:
                arrived.append((slot, reached))
        if len(arrived) < PARKED_ARRIVALS:
            raise SystemExit(f"{len(arrived)} of {len(tracks)} Raiders reached the far side of the "
                             f"parked block by tick {PARKED_TICKS}, not {PARKED_ARRIVALS}")
        print(f"enhanced paths: {len(arrived)} of {len(tracks)} Raiders went round the parked "
              f"block, the last by tick {max(tick for _, tick in arrived)}")

        tracks = play(native, game_dir, workdir, "patrol", PATROL_STAGE, PATROL_TICKS)
        for slot, points in sorted(tracks.items()):
            tail = [(x, z) for tick, x, z in points if tick > PATROL_TICKS - PATROL_TAIL]
            walked = sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(tail, tail[1:]))
            if walked < PATROL_WALK:
                raise SystemExit(f"patrolling unit {slot} walked {walked:.0f} map pixels in the "
                                 f"last {PATROL_TAIL} ticks, less than {PATROL_WALK}")
        print(f"enhanced paths: all {len(tracks)} patrolling units kept walking to tick "
              f"{PATROL_TICKS}")


if __name__ == "__main__":
    main()
