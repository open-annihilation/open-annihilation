#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Load Joreth onto the ship in Order Overturned and sail to the exit."""

import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from battle_steps import click, darien_steps, key
from check_native_campaign import scroll


def crossing_steps():
    """Give orders through the desktop from the opening camera to the north shore."""
    steps = dict(enumerate(darien_steps() + [key(13, 40)], 1))
    left, top = 80, 244

    def pan(x, z):
        nonlocal left, top
        dx, dz = x - left, z - top
        left, top = x, z
        return ((scroll(79 if dx > 0 else 80, abs(dx)) if dx else []) +
                (scroll(81 if dz > 0 else 82, abs(dz)) if dz else []))

    # Keep Joreth selected while going around the trees to the tower.
    move = key(109, 16) + click(240, 224)
    for tick, x, z in (
        (1, 78, 182), (640, 64, 84), (1530, 77, 43),
        (2220, 71, 80), (2350, 72, 76), (2470, 74, 72), (2590, 75, 62),
        (2820, 80, 54), (3010, 88, 58), (3250, 108, 68), (3580, 111, 81),
    ):
        select = click(240, 60) if tick == 1 else []
        steps[tick + 5] = select + pan(x - 15, z - 16) + move

    # Select the ship, press Load and click Joreth. Clear the headland
    # before turning north. Leave time for the book to reopen.
    steps[4104] = pan(103, 73)
    steps[4106] = click(291, 378)
    steps[4107] = key(108, 15) + click(120, 74)
    steps[4606] = pan(129, 87) + move
    steps[5046] = pan(135, 24) + move
    steps[6405] = [dict(kind="pointer_move", x=246, y=231)]
    return [dict(frame=frame, events=events) for frame, events in steps.items()]


def main(program):
    """Start with chapter three available and require the crossing to unlock four."""
    with tempfile.TemporaryDirectory() as home:
        inputs = Path(home) / "crossing.json"
        inputs.write_text(json.dumps(dict(steps=crossing_steps())), encoding="utf-8")
        result = subprocess.run(
            [program, "--chapter", "book of darien.tdf", "3", inputs, "live", "-",
             "--skip-intro", "--mute"],
            env=dict(os.environ, HOME=home, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            stdout=subprocess.PIPE,
        )
    report = result.stdout.decode("cp1252", "replace")
    if result.returncode:
        print(report)
        sys.exit(result.returncode)

    ship = re.search(r"^LIVE slot (\d+) VERTRANS .* seat 0\b", report, re.MULTILINE)
    hero = re.search(r"^LIVE slot (\d+) NPCJOR2 .* seat 0\b", report, re.MULTILINE)
    if not ship or not hero or not re.search(
            rf"^ORDER slot {ship[1]} Ground_Pickup .* target slot {hero[1]}$", report, re.MULTILINE):
        sys.exit(f"The ship did not receive the order to load Joreth\n{report}")
    if (f"MOVE slot {ship[1]} final XYZ" not in report or "Victory at tick " not in report or
            "Book of Darien, chapter 4: The Wedge" not in report or
            "Playable through chapter 4." not in report):
        sys.exit(f"The crossing did not unlock The Wedge\n{report}")


if __name__ == "__main__":
    main(sys.argv[1])
