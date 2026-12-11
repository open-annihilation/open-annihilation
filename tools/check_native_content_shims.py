#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that a mod's Arm upgrades work through the compatibility shims.

In the mod's 10.2.0 release, the Big Bertha (ARMBRTHA) and the air repair
pad (ARMASP) each build an upgrade on their pad. When the build stops, the unit's script
looks among the units near it for the finished upgrade by its model's height
and carries it: the Bertha attaches its Vulcan upgrade and becomes the
Vulcan (its static variable global_2 becomes 1), and the pad attaches its
repair tower. As the mod ships them, both scripts compare with the height of
the matching Core upgrade, so the upgrade is never found and stands beside
the unit; the engine's compatibility shims correct the one word of each
script (docs/mods/compatibility-shims.md).

A headless skirmish is staged with a Bertha and a pad beside the local
commander, each building its upgrade, three Expeditions helping the Bertha,
a Forge to store what the builds draw, and the player's metal and energy
topped up every two seconds (ATM). The run must log both shims, each
upgrade must be finished and then be carried by its unit at the piece the
script names to the end of the run, and the Bertha's global_2 must be 1.

--mod-dir names the mod's folder, the one that holds its oamod.yaml. Without it, or when the folder or the units are missing, the
check is skipped.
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

SKIPPED = 77
SEED = 4242
# The Vulcan upgrade takes some 4,300 ticks to build with three Expeditions
# helping the Bertha; the pad's upgrade some 800.
TICKS = 6000
# Ticks between two ATM cheats.
TOP_UP_TICKS = 60
# Each upgrading unit, its upgrade, where it stands from the commander in map
# pixels, the piece its script carries the upgrade at, and the shim that
# corrects its script.
UPGRADES = (
    ("ARMBRTHA", "ARMBRTHA_UPG", (0, 260), 24, "armbrtha-upgrade-height"),
    ("ARMASP", "ARMASP_UPGRADE", (300, 260), 6, "armasp-upgrade-height"),
)
HELPERS = ("ARMVCAR", ((-250, 560), (0, 600), (250, 560)))
STORAGE = ("ARMFORGE", (-420, 120))
# The Bertha's script static that turns it into the Vulcan.
VULCAN_STATIC = 2
UNIT_LINE = re.compile(r"^stage: unit (\d+) (\S+) of player \d+ at (-?\d+),(-?\d+)$", re.M)
STATICS_LINE = re.compile(r"^stage: statics (\S+): unit (\d+)((?: -?\d+)*)$", re.M)
SHIM_LINE = re.compile(r"compatibility shim (\S+) applied to (\S+): ")
FIELD = re.compile(r"(\w+)=(\S+)")


def run(arguments, workdir, name, stage, ticks):
    (workdir / f"{name}.stage").write_text(stage)
    preferences = workdir / f"{name}.conf"
    preferences.write_text(native_offline.preferences_text())
    command = [*RUNNER, str(arguments.native), "--game-dir", str(arguments.game_dir),
               "--mod-dir", str(arguments.mod_dir), "--skip-intro", "--mute",
               "--headless-check", "--seed", str(SEED), "--match-ticks", str(ticks),
               "--stage", str(workdir / f"{name}.stage"), "--preferences-file",
               str(preferences), "--trace-digest", str(workdir / f"{name}.trace"),
               "--trace-units", str(workdir / f"{name}.units")]
    result = subprocess.run(
        command, cwd=workdir,
        env=dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
        timeout=900, check=False, capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        names = [unit for unit, upgrade, _, _, _ in UPGRADES] + \
                [upgrade for _, upgrade, _, _, _ in UPGRADES] + [HELPERS[0], STORAGE[0]]
        for missing in names:
            if f"the game has no type {missing}" in result.stderr:
                print(f"skipped: the mod has no {missing}")
                raise SystemExit(SKIPPED)
        fail(result, f"the {name} run exited with {result.returncode}")
    return result, workdir / f"{name}.units"


def fail(result, message):
    print(result.stdout + result.stderr, end="")
    raise SystemExit(message)


def stage_text():
    lines = ["# A Big Bertha and an air repair pad beside the commander build their",
             "# upgrades, Expeditions help the Bertha, a Forge stores what the builds",
             "# draw and the player's resources are topped up."]
    lines += [f"at {tick} console +atm" for tick in range(1, TICKS, TOP_UP_TICKS)]
    lines += [f"unit 0 {STORAGE[0]} {STORAGE[1][0]} {STORAGE[1][1]}"]
    for unit, upgrade, (dx, dz), _, _ in UPGRADES:
        lines += [f"group {unit.lower()}", f"unit 0 {unit} {dx} {dz}", f"queue {upgrade} 1"]
    lines += ["group helpers"]
    lines += [f"unit 0 {HELPERS[0]} {dx} {dz}" for dx, dz in HELPERS[1]]
    lines += ["group", "fire-order armbrtha 0", "at 2 guard helpers armbrtha"]
    lines += [f"at {TICKS - 1} statics {unit.lower()}" for unit, _, _, _, _ in UPGRADES]
    return "\n".join(lines + [""])


def history(units_file):
    """Each slot's rows (tick, type, build, parent, piece), tick by tick."""
    rows = {}
    with open(units_file, encoding="utf-8", errors="replace") as lines:
        for line in lines:
            if not line.startswith("tick="):
                continue
            fields = dict(FIELD.findall(line))
            try:
                row = (int(fields["tick"]), int(fields["type"]), int(fields["build"], 16),
                       int(fields["parent"]), int(fields["piece"]))
            except (KeyError, ValueError):
                continue
            rows.setdefault(int(fields["slot"]), []).append(row)
    return rows


def upgrade_story(rows, unit, piece, last_tick):
    """What became of the upgrade a unit built, or why it went wrong.

    The upgrade is the unit that first appears carried on the upgrading unit,
    as its unfinished frame is, and keeps its type in the rows that follow.
    """
    frames = [slot for slot, slot_rows in rows.items()
              if slot != unit and slot_rows[0][3] == unit]
    if len(frames) != 1:
        return None, f"{len(frames)} frames appeared on it"
    slot_rows = rows[frames[0]]
    kind = slot_rows[0][1]
    own = [row for row in slot_rows if row[1] == kind]
    finished = next((row[0] for row in own if row[2] == 0), None)
    if finished is None:
        return None, "the upgrade was never finished"
    last = own[-1]
    if last[0] != last_tick:
        return None, f"the upgrade finished on tick {finished} was gone by tick {last[0] + 1}"
    if last[3] != unit:
        return None, (f"the upgrade finished on tick {finished} stands free at the end "
                      f"(carried by unit {last[3]})")
    if last[4] != piece:
        return None, f"the upgrade is carried at piece {last[4]}, not {piece}"
    taken = next((row[0] for row in own if row[0] > finished and row[3] == unit
                  and row[4] == piece), None)
    return (frames[0], finished, taken), None


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--mod-dir", default="", help="the mod's folder, holding its oamod.yaml")
    parser.add_argument("--scratch-root", type=Path)
    arguments = parser.parse_args()
    if not arguments.mod_dir or not (Path(arguments.mod_dir) / "oamod.yaml").is_file():
        print(f"skipped: no mod folder at '{arguments.mod_dir}'")
        raise SystemExit(SKIPPED)
    # The runs start in the scratch folder.
    arguments.native = arguments.native.absolute()
    arguments.game_dir = arguments.game_dir.absolute()
    arguments.mod_dir = Path(arguments.mod_dir).absolute()
    if arguments.scratch_root:
        arguments.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="content-shims-",
                                     dir=arguments.scratch_root) as scratch:
        workdir = Path(scratch).resolve()
        result, units = run(arguments, workdir, "content-shims", stage_text(), TICKS)
        problems = []
        applied = {shim: path for shim, path in SHIM_LINE.findall(result.stderr)}
        missing = [shim for _, _, _, _, shim in UPGRADES if shim not in applied]
        if missing:
            problems.append(f"the run did not apply {missing}; it applied {sorted(applied)}")
        placed = {name: int(slot) for slot, name, _, _ in UNIT_LINE.findall(result.stdout)}
        statics = {group: (int(slot), [int(value) for value in values.split()])
                   for group, slot, values in STATICS_LINE.findall(result.stdout)}
        rows = history(units)
        last_tick = max(row[0] for slot_rows in rows.values() for row in slot_rows)
        for unit, upgrade, _, piece, _ in UPGRADES:
            if unit not in placed:
                problems.append(f"the stage did not place {unit}")
                continue
            slot = placed[unit]
            story, problem = upgrade_story(rows, slot, piece, last_tick)
            if problem:
                problems.append(f"{unit} (unit {slot}) and its {upgrade}: {problem}")
                continue
            frame, finished, taken = story
            print(f"{upgrade} (unit {frame}) finished on tick {finished}, carried by {unit} "
                  f"(unit {slot}) at piece {piece} from tick {taken} to the end")
        bertha = UPGRADES[0][0]
        held = statics.get(bertha.lower())
        if held is None or held[0] != placed.get(bertha):
            problems.append(f"the stage did not report {bertha}'s statics")
        elif len(held[1]) <= VULCAN_STATIC or held[1][VULCAN_STATIC] != 1:
            problems.append(f"{bertha}'s global_{VULCAN_STATIC} is not 1: statics {held[1]}")
        else:
            print(f"{bertha} (unit {held[0]}) is the Vulcan: global_{VULCAN_STATIC} = 1")
        if problems:
            fail(result, "\n".join(problems))
    print("content-shims passed")


if __name__ == "__main__":
    main()
