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


def outpost_steps():
    """Train a Dark Mason, cross the ford and raise a second Cabal in Black Peace."""
    steps = dict(enumerate(darien_steps() + [key(13, 40)], 1))
    move = key(109, 16)
    centre = move + click(240, 208)
    left, down, up = 80, 81, 82
    for tick, events in (
        (1, click(368, 160)), (10, click(288, 403)),
        (870, scroll(down, 10)), (950, click(404, 255)),
        # Head west, then follow the shallow strip across the river.
        (1200, scroll(left, 11) + scroll(up, 4) + centre),
        (1500, scroll(left, 7) + scroll(down, 3) + centre),
        (1760, scroll(down, 15) + centre), (2040, scroll(down, 23) + centre),
        (2400, scroll(down, 19) + centre),
        # Walk east to clear the footprint, then build and use the new Cabal.
        (2680, move + click(400, 210)), (3000, click(160, 403)), (3030, click(272, 240)),
        (5000, click(272, 240)), (5010, move + click(411, 374)),
        (5020, click(160, 403)), (5025, click(160, 403)),
        (5700, [dict(kind="pointer_move", x=230, y=155)]),
    ):
        steps[tick + 5] = events
    return [dict(frame=frame, events=events) for frame, events in steps.items()]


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


def outpost(program):
    """Require both Executioners to come from the Mason's new Cabal across the river."""
    report = play(program, 5, outpost_steps())
    home = re.search(r"^LIVE slot (\d+) TARCASTL .* seat 0\b", report, re.MULTILINE)
    if not home:
        sys.exit(f"Missing starting Cabal in Black Peace\n{report}")
    mason = re.search(rf"^Construction slot (\d+) TARTB .* by slot {home[1]} ", report, re.MULTILINE)
    if not mason:
        sys.exit(f"The starting Cabal did not train the Dark Mason\n{report}")
    # The open site on the south bank is at cell (77, 98).
    site = re.search(r"^Construction slot (\d+) TARCASTL XYZ 80740352,5242880,102760448 "
                     rf"by slot {mason[1]} ", report, re.MULTILINE)
    if not site or site[1] == home[1] or f"ORDER slot {site[1]} QMove " not in report:
        sys.exit(f"The new Cabal did not accept a rally point\n{report}")
    troops = re.findall(rf"^Construction slot (\d+) TARTROOP .* by slot {site[1]} ", report,
                        re.MULTILINE)
    if len(set(troops)) != 2:
        sys.exit(f"Expected two Executioners from the new Cabal\n{report}")


def scenery(program):
    """Attack the scenery at (73, 201) with the starting army in Black Peace."""
    ctrl = key(1073742048, 224)
    select_all = [ctrl[0]] + key(97, 4) + [ctrl[1]]
    events = darien_steps() + [key(13, 40), select_all, scroll(80, 20) + scroll(81, 171),
                               key(97, 4) + click(240, 208)]
    # The ground order resolves the feature footprint on a later simulation tick.
    events += [None] * 100 + [[dict(kind="pointer_move", x=250, y=215)]]
    steps = [dict(frame=i, events=step) for i, step in enumerate(events, 1) if step]
    report = play(program, 5, steps)
    army = re.findall(r"^LIVE slot (\d+) (?:TARZOM|TARBLACK) .* seat 0$", report, re.MULTILINE)
    orders = re.findall(r"^ORDER slot (\d+) Suppress target XYZ 76546048,5242880,210763776$",
                        report, re.MULTILINE)
    if not army or sorted(orders) != sorted(army) or "Tick 100:" not in report:
        sys.exit(f"Expected the starting army to attack the scenery in Black Peace\n{report}")


if __name__ == "__main__":
    scenarios = {"crossing": crossing, "formation": formation, "outpost": outpost, "scenery": scenery}
    scenarios[sys.argv[2]](sys.argv[1])
