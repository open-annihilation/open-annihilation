#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play eight seats at the highest unit limit, from the battle room.

Usage: check_native_unit_limit.py DIGEST CEILING_KIB GAME [ARGUMENT...]

The run starts at the main menu, opens Play the Machine, drags the Units slider
to its right end, fills the eight seats, picks a map with eight starts and
presses Play. The match must have the slider's limit, and its trace must have the
given SHA-256. CEILING_KIB is the most private memory the run may hold; zero does
not measure it. The resident memory, which also counts the mapped pages of the
program and moves with what else the machine runs, is held to the smallest
machine's whole memory only.
"""

import hashlib
from pathlib import Path
import sys
import tempfile

from battle_steps import click, measured_run
from check_native_whole_map import map_choices

SEATS = 8
LIMIT = 1500
TICKS = 2000
SMALLEST_MACHINE = 256 * 1024  # KiB
SLIDER = 224
THUMB = 443  # At 150 units of 1500.


def steps(choose_map):
    """The player's input, a step a frame."""
    drag = [{"kind": "pointer_move", "x": THUMB, "y": SLIDER}, {"kind": "button_down"},
            {"kind": "pointer_move", "x": 500, "y": SLIDER},
            {"kind": "pointer_move", "x": 571, "y": SLIDER}, {"kind": "button_up"}]
    fill = [click(130, 70 + 22 * seat) for seat in range(2, SEATS)]
    return [None, click(121, 298), drag, *fill, choose_map, click(563, 432)]


def main(arguments):
    digest, ceiling = arguments[0], int(arguments[1])
    command = arguments[2:]
    name = "Angvir's Maze"
    played = steps(map_choices(command[0], [name])[name])
    events = [{"frame": i, "events": step} for i, step in enumerate(played, 1) if step]
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        trace = home / "match.oat"
        report, resident, private = measured_run(
            [*command, "--match-ticks", str(TICKS), "--seed", "7", "--trace-digest", trace], "The match", home,
            {"steps": events}, len(played), f"Terrain: {name}, ", f"Players: {SEATS}\n",
            f"Unit pool: {LIMIT * 10 + 1} slots, {LIMIT} per seat, one spare\n",
            f"slots {LIMIT * (SEATS - 1) + 1}-{LIMIT * SEATS}:", f"Skirmish battle at tick {TICKS + 1},")
        actual = hashlib.sha256(trace.read_bytes()).hexdigest()
    print(f"{SEATS} seats of {LIMIT} units, {TICKS} ticks: trace {actual}, "
          f"private memory {private} KiB of {ceiling}, resident {resident} KiB of {SMALLEST_MACHINE}")
    if actual != digest:
        sys.exit(f"The trace is {actual}, not {digest}\n{report}")
    if ceiling and not private:
        sys.exit("The match's private memory was not measured")
    if ceiling and (private > ceiling or resident > SMALLEST_MACHINE):
        sys.exit("The match went over its memory ceiling")


if __name__ == "__main__":
    main(sys.argv[1:])
