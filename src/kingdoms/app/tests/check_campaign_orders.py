#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play Darien orders from the installed chapter book using the battle controls."""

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


def formation_steps():
    """Send one drake north, then bring both into formation to attack the tower."""
    ctrl = key(1073742048, 224)
    shift = key(1073742049, 225)
    alt = key(1073742050, 226)
    one, two, empty = key(49, 30), key(50, 31), key(48, 39)
    store = [ctrl[0]] + one + [ctrl[1]]
    add = [ctrl[0], shift[0]] + one + [shift[1], ctrl[1]]
    form = [alt[0]] + two + [alt[1]]
    group = [ctrl[0]] + two + [ctrl[1]]

    # Save the southern drake, move the other away and add the saved one
    # to the selection. The drakes are well outside their attack spacing.
    events = darien_steps() + [key(13, 40), click(256, 211), store, empty, click(160, 98)]
    events += [key(109, 16) + scroll(82, 75) + click(245, 128)] + [None] * 390
    events += [add, form, scroll(80, 61) + scroll(81, 40), key(97, 4) + click(240, 215)]

    # Release the formation while they are closing, then restore it.
    # Both drakes should still belong to group two after one breaks off.
    events += [None] * 10 + [group] + [None] * 15 + [form] + [None] * 100 + [empty, two]
    return [dict(frame=i, events=step) for i, step in enumerate(events, 1) if step]


def play(program, chapter, steps):
    """Open a returning player's chapter and drive the battle to the last input."""
    with tempfile.TemporaryDirectory() as home:
        inputs = Path(home) / "orders.json"
        inputs.write_text(json.dumps(dict(steps=steps)), encoding="utf-8")
        result = subprocess.run(
            [program, "--chapter", "book of darien.tdf", str(chapter), inputs, "live", "-",
             "--skip-intro", "--mute"],
            env=dict(os.environ, HOME=home, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            stdout=subprocess.PIPE,
        )
    report = result.stdout.decode("cp1252", "replace")
    if result.returncode:
        print(report)
        sys.exit(result.returncode)

    return report


def crossing(program):
    """Start with chapter three available and require the crossing to unlock four."""
    report = play(program, 3, crossing_steps())
    ship = re.search(r"^LIVE slot (\d+) VERTRANS .* seat 0\b", report, re.MULTILINE)
    hero = re.search(r"^LIVE slot (\d+) NPCJOR2 .* seat 0\b", report, re.MULTILINE)
    if not ship or not hero or not re.search(
            rf"^ORDER slot {ship[1]} Ground_Pickup .* target slot {hero[1]}$", report, re.MULTILINE):
        sys.exit(f"The ship did not receive the order to load Joreth\n{report}")
    if (f"MOVE slot {ship[1]} final XYZ" not in report or "Victory at tick " not in report or
            "Book of Darien, chapter 4: The Wedge" not in report or
            "Playable through chapter 4." not in report):
        sys.exit(f"The crossing did not unlock The Wedge\n{report}")


def formation(program):
    """Check that the two attackers remain in the same control group."""
    report = play(program, 4, formation_steps())
    tower = re.search(r"^LIVE slot (\d+) VERAT .* seat 1\b", report, re.MULTILINE)
    if not tower:
        sys.exit(f"Missing Verunan tower in The Wedge\n{report}")
    attacks = re.findall(rf"^ORDER slot (\d+) AirToGroundHover .* target slot {tower[1]}$",
                         report, re.MULTILINE)
    selections = report.split("Selected local units: ")
    recalled = re.findall(r"^Selected slot (\d+)$", selections[-1], re.MULTILINE)
    if (len(set(attacks)) != 2 or "Tick 500:" not in report or len(selections) < 3 or
            not selections[-2].startswith("0.") or sorted(recalled) != sorted(attacks)):
        sys.exit(f"Expected to recall both drakes after the formation broke off\n{report}")


if __name__ == "__main__":
    {"crossing": crossing, "formation": formation}[sys.argv[2]](sys.argv[1])
