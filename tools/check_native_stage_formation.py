#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that a stage's formation lines place 20,000 units where place lines do.

A headless skirmish on Core Prime Industrial Area with Enhanced Mode and a
unit limit of 10,000 a side is staged twice: once with formation lines
that place 9,999 light and rocket kbots a side, in blocks of the map's
clear ground as the Benchmark Suite's battle places them, and once with
the 19,998 place lines a generator writes for the same formations, one a
unit, in the same order. With the two commanders the match holds 20,000
units. Both runs play the same ticks from the same seed, and must write the
same per-tick digest and the same line for every unit at every tick. The
formation run must print one line a formation, and a formation that runs
off the map must stop the run at its line before it places any unit.
"""
import argparse
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import native_offline

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through (tools/build_windows.sh --run-tests
# sets it); empty runs the executable directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))

TICKS = 3
SEED = 7
SPACING = 40
TROOPS_A_SIDE = 9_999
# Blocks of clear ground on ARM's side of the map: the first and last unit
# centres across and down; CORE's mirror them across the map's 10,240 pixels.
BLOCKS = ((3088, 4048, 4544, 5744), (3520, 4048, 1184, 2528), (3520, 4048, 7856, 9200),
          (1120, 4048, 2576, 3200), (1120, 4048, 7088, 7808), (1120, 4048, 512, 1136),
          (1120, 4048, 9248, 9872), (1120, 1504, 3248, 7040), (496, 1072, 512, 9872))
SIDES = ((1, "ARMPW", "ARMROCK", "east", False), (0, "CORAK", "CORSTORM", "west", True))
PREFERENCES = """open-annihilation-preferences 1
"open-annihilation.first-run" "done"
"open-annihilation.update-check" "never"
"open-annihilation.content-updates" "never"
"open-annihilation.enhanced-mode" "1"
"open-annihilation.unit-limit" "10000"
"Total Annihilation\\\\Skirmish|Player0Controller" "1"
"Total Annihilation\\\\Skirmish|Player0Side" "1"
"Total Annihilation\\\\Skirmish|Player1Controller" "2"
"Total Annihilation\\\\Skirmish|Player1Side" "0"
"Total Annihilation|NumSkirmishPlayers" "2"
"Total Annihilation|SkirmishMap" "Core Prime Industrial Area"
"Total Annihilation|SkirmishLocation" "1"
"Total Annihilation|SkirmishCommanderDeath" "0"
"""
FORMATION = re.compile(
    r"^stage: formation (\d+) (\S+) of player (\d) from (\d+),(\d+) to (\d+),(\d+): "
    r"units (\d+) to (\d+)$", re.M)


def formations():
    """Returns the formations' words: PLAYER TYPE COUNT X Z COLUMNS SPACING FACING."""
    lines = []
    for player, troops, rockets, facing, mirrored in SIDES:
        left = TROOPS_A_SIDE
        for block_left, right, top, bottom in BLOCKS:
            if left == 0:
                break
            columns = (right - block_left) // SPACING + 1
            rows = (bottom - top) // SPACING + 1
            rocket_columns = max(1, columns // 5)
            troop_columns = columns - rocket_columns
            placed = min(left, columns * rows)
            used_rows = -(-placed // columns)
            troop_count = min(troop_columns * used_rows, int(placed * troop_columns / columns + 0.5))
            edge = 10240 - right if mirrored else block_left
            troop_x = edge if mirrored else edge + rocket_columns * SPACING
            rocket_x = edge + troop_columns * SPACING if mirrored else edge
            for kind, count, x, width in ((troops, troop_count, troop_x, troop_columns),
                                          (rockets, placed - troop_count, rocket_x,
                                           rocket_columns)):
                if count:
                    lines.append((player, kind, count, x, top, width, SPACING, facing))
            left -= placed
    return lines


def formation_stage():
    return "".join("formation {} {} {} {} {} {} {} {}\n".format(*words) for words in formations())


def place_stage():
    text = []
    for player, kind, count, x, z, columns, spacing, facing in formations():
        for index in range(count):
            text.append(f"place {player} {kind} {x + index % columns * spacing} "
                        f"{z + index // columns * spacing} {facing}\n")
    return "".join(text)


def run(native, game_dir, workdir, name, stage_text):
    folder = workdir / name
    folder.mkdir()
    stage = folder / f"{name}.stage"
    stage.write_text(stage_text, encoding="utf-8")
    preferences = folder / "preferences.conf"
    preferences.write_text(PREFERENCES, encoding="utf-8")
    result = subprocess.run(
        [*RUNNER, str(native), "--game-dir", str(game_dir), "--skip-intro", "--mute",
         "--headless-check", "--enhanced-mode", "--seed", str(SEED), "--match-ticks", str(TICKS),
         "--stage", str(stage), "--trace-digest", str(folder / "digest.txt"),
         "--trace-units", str(folder / "units.txt"), "--preferences-file", str(preferences),
         "--data-dir", str(folder / "data")],
        cwd=folder, env=dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
        timeout=900, check=False, capture_output=True, text=True, errors="replace")
    return folder, result


def finished(folder, result, name):
    if result.returncode != 0:
        print(result.stdout[-4000:] + result.stderr[-4000:], end="")
        raise SystemExit(f"the {name} run exited with {result.returncode}")
    digest = (folder / "digest.txt").read_bytes()
    units = (folder / "units.txt").read_bytes()
    if not digest or not units:
        raise SystemExit(f"the {name} run wrote no digest or units trace")
    return digest, units


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--scratch-root", type=Path)
    arguments = parser.parse_args()
    arguments.native = arguments.native.absolute()
    arguments.game_dir = arguments.game_dir.absolute()
    if arguments.scratch_root:
        arguments.scratch_root.mkdir(parents=True, exist_ok=True)
    expected = formations()
    if sum(words[2] for words in expected) != 2 * TROOPS_A_SIDE:
        raise SystemExit("the formations do not hold 9,999 units a side")
    with tempfile.TemporaryDirectory(dir=arguments.scratch_root) as scratch:
        workdir = Path(scratch)
        formed_folder, formed = run(arguments.native, arguments.game_dir, workdir, "formed",
                                    formation_stage())
        formed_traces = finished(formed_folder, formed, "formation")
        lines = FORMATION.findall(formed.stdout)
        if [(int(count), kind, int(player)) for count, kind, player, *_ in lines] != \
                [(count, kind, player) for player, kind, count, *_ in expected]:
            raise SystemExit(f"the formation run printed {len(lines)} formation lines, "
                             f"not one for each of the {len(expected)} formations")
        if formed.stdout.count("stage: unit ") != 0:
            raise SystemExit("the formation run printed a line for each unit")
        placed_folder, placed = run(arguments.native, arguments.game_dir, workdir, "placed",
                                    place_stage())
        placed_traces = finished(placed_folder, placed, "place")
        if placed.stdout.count("stage: unit ") != 2 * TROOPS_A_SIDE:
            raise SystemExit("the place run did not place 19,998 units")
        if formed_traces[0] != placed_traces[0]:
            raise SystemExit("the formation and place runs wrote different digests")
        if formed_traces[1] != placed_traces[1]:
            raise SystemExit("the formation and place runs placed different units")
        units = len(re.findall(rb"^", placed_traces[1], re.M)) // (TICKS + 1)
        off_folder, off = run(arguments.native, arguments.game_dir, workdir, "off",
                              "place 0 CORAK 6192 128\nformation 0 CORAK 30 10000 128 20 48 west\n")
        if off.returncode == 0 or "off.stage:2: the formation from 10000,128 to 10912,176 is " \
                "not all on the map" not in off.stdout + off.stderr or \
                "stage: unit " not in off.stdout:
            print(off.stdout[-4000:] + off.stderr[-4000:], end="")
            raise SystemExit("a formation off the map did not stop the run at its line")
    print(f"formation check: {len(expected)} formation lines and {2 * TROOPS_A_SIDE:,} place lines "
          f"placed the same units, {TICKS} ticks of the same digests and about {units:,} unit "
          f"lines a tick")


if __name__ == "__main__":
    main()
