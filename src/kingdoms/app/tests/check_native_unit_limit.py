#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play eight seats at the highest unit limit, from the battle room.

Usage: check_native_unit_limit.py DIGEST CEILING_KIB GAME [ARGUMENT...]

The run starts at the main menu, opens Play the Machine, drags the Units slider
to its right end, fills the eight seats, picks a map with eight starts and
presses Play. The match must have the slider's limit, and its trace must have the
given SHA-256. CEILING_KIB is the most resident memory the run may reach; zero
does not measure it.
"""

import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from battle_steps import click, native_offline

SEATS = 8
LIMIT = 1500
TICKS = 2000
SLIDER = 224
THUMB = 443  # At 150 units of 1500.


def steps():
    """The player's input, a step a frame."""
    drag = [{"kind": "pointer_move", "x": THUMB, "y": SLIDER}, {"kind": "button_down"},
            {"kind": "pointer_move", "x": 500, "y": SLIDER},
            {"kind": "pointer_move", "x": 571, "y": SLIDER}, {"kind": "button_up"}]
    fill = [click(130, 70 + 22 * seat) for seat in range(2, SEATS)]
    # One line down the list, then its last row.
    choose_map = [click(570, 376), click(263, 375)]
    return [None, click(121, 298), drag, *fill, *choose_map, click(563, 432)]


def main(arguments):
    digest, ceiling = arguments[0], int(arguments[1])
    command = arguments[2:]
    played = steps()
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        inputs, output, trace = home / "events.json", home / "report.txt", home / "match.oat"
        events = [{"frame": i, "events": step} for i, step in enumerate(played, 1) if step]
        inputs.write_text(json.dumps({"steps": events}), encoding="utf-8")
        profile = native_offline.ensure(home / "preferences.conf")
        with output.open("wb") as report_file:
            child = subprocess.Popen(
                [*command, "--preferences-file", profile, "--frames", str(len(played)),
                 "--match-ticks", str(TICKS), "--seed", "7", "--input-events", inputs,
                 "--trace-digest", trace],
                env=dict(os.environ, HOME=folder, SDL_VIDEO_DRIVER="dummy",
                         SDL_AUDIO_DRIVER="dummy"),
                stdout=report_file, stderr=subprocess.STDOUT,
            )
            _, status, usage = os.wait4(child.pid, 0)
        report = output.read_bytes().decode("cp1252", errors="replace")
        if os.waitstatus_to_exitcode(status):
            sys.exit(f"The match exited {os.waitstatus_to_exitcode(status)}\n{report}")
        for fact in ("Terrain: Angvir's Maze, ", f"Players: {SEATS}\n",
                     f"Unit pool: {LIMIT * 10 + 1} slots, {LIMIT} per seat, one spare\n",
                     f"slots {LIMIT * (SEATS - 1) + 1}-{LIMIT * SEATS}:",
                     f"Skirmish battle at tick {TICKS + 1},"):
            if fact not in report:
                sys.exit(f"Missing {fact!r}\n{report}")
        actual = hashlib.sha256(trace.read_bytes()).hexdigest()
    print(f"{SEATS} seats of {LIMIT} units, {TICKS} ticks: trace {actual}, "
          f"peak {usage.ru_maxrss} KiB of {ceiling}")
    if actual != digest:
        sys.exit(f"The trace is {actual}, not {digest}\n{report}")
    if ceiling and usage.ru_maxrss > ceiling:
        sys.exit("The match went over its memory ceiling")


if __name__ == "__main__":
    main(sys.argv[1:])
