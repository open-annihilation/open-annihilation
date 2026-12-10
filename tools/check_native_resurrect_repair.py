#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that a resurrection kbot repairs what it raises, from wherever it stands.

A headless skirmish is staged with wrecks beside the local commander: Air
Repair Pads (armasp_dead, 4x4) and Peewees, light laser towers and radar
towers (2x2), each with a Core resurrection kbot (CORNECRO) of the local
player some way off, most of them off a corner, which is ordered to
resurrect it.

The kbot walks to the wreck's border, raises the unit at one hit point and
goes on to repair it (RepairUnit). The Necro has no build distance, so
several of them stand on a corner of the raised unit's border, past its
reach. Every raised unit must come back to full health, and every kbot must
end its repair.

--mod-dir plays a mod's folder; the stage names only Total Annihilation's
own types and wrecks. Game data without the Necro, a unit Cavedog gave out
for download, skips the check.
"""
import argparse
import math
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through (tools/build_windows.sh --run-tests
# sets it); empty runs the executable directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))

SEED = 4242
# A pad takes some 1,320 ticks to raise and 680 more to repair.
TICKS = 2600
KBOT = "CORNECRO"
# Unit order kinds the trace reports (Unit order table indices).
REPAIR_UNIT = 35
RESURRECT = 37
# Each wreck: its name, its footprint's edge in cells, where its first cell
# lies from the commander's in map pixels, and where the kbot starts from its
# middle (map pixels, and degrees clockwise from east). Most start off a
# corner, where some come to stand past the raised unit's reach; one of each
# size starts off a side.
WRECKS = [
    ("armasp_dead", 4, (96, -640), 80, 45),
    ("armasp_dead", 4, (336, -640), 104, 30),
    ("armasp_dead", 4, (576, -640), 104, 150),
    ("armasp_dead", 4, (816, -640), 80, 90),
    ("armpw_dead", 2, (96, -400), 72, 30),
    ("armpw_dead", 2, (288, -400), 72, 210),
    ("armllt_dead", 2, (480, -400), 72, 150),
    ("armrad_dead", 2, (672, -400), 72, 330),
    ("armpw_dead", 2, (864, -400), 72, 0),
]
UNIT_LINE = re.compile(r"^stage: unit (\d+) (\S+) of player \d+ at (-?\d+),(-?\d+)$", re.M)
TRACE = re.compile(r"^tick=(\d+) slot=(\d+) type=\d+ owner=(\d+) .*? health=(-?\d+) .*? "
                   r"x=0x([0-9a-f]+) .*? z=0x([0-9a-f]+) .*? order_kind=(\d+) ", re.M)


def run(arguments, workdir, name, stage, ticks, missing_kbot_skips=False):
    (workdir / f"{name}.stage").write_text(stage)
    preferences = workdir / f"{name}.conf"
    preferences.write_text("open-annihilation-preferences 1\n\"open-annihilation.update-check\" \"never\"\n\"open-annihilation.content-updates\" \"never\"\n")
    command = [*RUNNER, str(arguments.native), "--game-dir", str(arguments.game_dir),
               "--skip-intro", "--mute", "--headless-check", "--seed", str(SEED),
               "--match-ticks", str(ticks), "--stage", str(workdir / f"{name}.stage"),
               "--preferences-file", str(preferences), "--trace-digest",
               str(workdir / f"{name}.trace"), "--trace-units", str(workdir / f"{name}.units")]
    if arguments.mod_dir:
        command[3:3] = ["--mod-dir", str(arguments.mod_dir)]
    result = subprocess.run(
        command, cwd=workdir,
        env=dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
        timeout=900, check=False, capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        if missing_kbot_skips and f"the game has no type {KBOT}" in result.stderr:
            print(f"skipped: the game data has no {KBOT}")
            raise SystemExit(77)
        fail(result, f"the {name} run exited with {result.returncode}")
    return result, workdir / f"{name}.units"


def fail(result, message):
    print(result.stdout + result.stderr, end="")
    raise SystemExit(message)


def origin(arguments, workdir):
    """The local commander's map pixel, from where the stage's first unit stands."""
    result, _ = run(arguments, workdir, "origin", f"unit 0 {KBOT} 0 0\n", 1,
                    missing_kbot_skips=True)
    units = UNIT_LINE.findall(result.stdout)
    if not units:
        fail(result, "the origin run placed nothing")
    return int(units[0][2]), int(units[0][3])


def stage_for(x, z):
    """The stage's lines, and each wreck's middle in map pixels."""
    lines = ["# Wrecks beside the commander, each with a resurrection kbot off it."]
    orders = []
    middles = []
    # Wrecks lie on whole cells, as the cells under them hold them.
    left = (x // 16) * 16
    top = (z // 16) * 16
    for index, (wreck, cells, (dx, dz), reach, angle) in enumerate(WRECKS):
        first_x = left + dx
        first_z = top + dz
        middle = (first_x + cells * 8, first_z + cells * 8)
        start = (round(middle[0] + reach * math.cos(math.radians(angle))),
                 round(middle[1] + reach * math.sin(math.radians(angle))))
        lines += [f"feature {wreck} {first_x} {first_z}", f"group kbot{index}",
                  f"place 0 {KBOT} {start[0]} {start[1]}", "group"]
        orders.append(f"resurrect kbot{index} {middle[0]} {middle[1]}")
        middles.append(middle)
    return "\n".join(lines + orders + [""]), middles


def history(units_file):
    """Each slot's (tick, owner, health, x, z, order kind), tick by tick."""
    rows = {}
    with open(units_file, encoding="utf-8", errors="replace") as lines:
        for line in lines:
            match = TRACE.match(line)
            if not match:
                continue
            tick, slot, owner, health = (int(value) for value in match.groups()[:4])
            x = int(match.group(5), 16) >> 16
            z = int(match.group(6), 16) >> 16
            rows.setdefault(slot, []).append((tick, owner, health, x, z, int(match.group(7))))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--mod-dir", type=Path)
    parser.add_argument("--scratch-root", type=Path)
    arguments = parser.parse_args()
    if arguments.scratch_root:
        arguments.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="resurrect-repair-",
                                     dir=arguments.scratch_root) as scratch:
        workdir = Path(scratch).resolve()
        x, z = origin(arguments, workdir)
        stage, middles = stage_for(x, z)
        result, units = run(arguments, workdir, "resurrect", stage, TICKS)
        kbots = [int(slot) for slot, *_ in UNIT_LINE.findall(result.stdout)]
        if len(kbots) != len(WRECKS):
            fail(result, f"the stage placed {len(kbots)} kbots, not {len(WRECKS)}")
        rows = history(units)
        first_tick = min(row[0] for slot_rows in rows.values() for row in slot_rows)
        last_tick = max(row[0] for slot_rows in rows.values() for row in slot_rows)
        problems = []
        for index, (kbot, middle) in enumerate(zip(kbots, middles)):
            wreck = WRECKS[index][0]
            # The raised unit: one of the local player's that appears after the
            # first tick where the wreck's middle was.
            raised = [slot for slot, slot_rows in rows.items()
                      if slot_rows[0][0] > first_tick and slot_rows[0][1] == 0
                      and (slot_rows[0][3], slot_rows[0][4]) == middle]
            if len(raised) != 1:
                problems.append(f"{wreck} at {middle[0]},{middle[1]}: {len(raised)} units rose")
                continue
            unit_rows = rows[raised[0]]
            kbot_rows = rows.get(kbot, [])
            kinds = [row[5] for row in kbot_rows if row[0] >= unit_rows[0][0]]
            healths = [row[2] for row in unit_rows]
            if REPAIR_UNIT not in kinds:
                problems.append(f"kbot {kbot} never repaired the unit raised from {wreck}")
            elif kinds[-1] in (REPAIR_UNIT, RESURRECT):
                problems.append(
                    f"kbot {kbot} was still repairing the unit raised from {wreck} on tick "
                    f"{last_tick}: its health went from {healths[0]} to {healths[-1]}")
            elif unit_rows[-1][0] != last_tick or healths[-1] != max(healths) or \
                    healths[-1] <= healths[0]:
                problems.append(
                    f"the unit raised from {wreck} by kbot {kbot} went from {healths[0]} to "
                    f"{healths[-1]} health")
            else:
                print(f"kbot {kbot} raised {wreck} at {middle[0]},{middle[1]} on tick "
                      f"{unit_rows[0][0]} and repaired it to {healths[-1]} health")
        if problems:
            fail(result, "\n".join(problems))
    print("resurrect-repair passed")


if __name__ == "__main__":
    main()
