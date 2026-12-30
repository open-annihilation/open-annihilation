#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The host of a Kingdoms LAN room changes its rules, and the battle starts with them.

Three matches run side by side. Each is a host and a guest that click through
the installed menus. In one the host turns the six setting boxes and the unit
limit with the left mouse button, in another with the right one, and in the last
with the keys alone: Tab, Space, Enter and the right arrow. In each the guest
presses every box and the slider too, with a mouse button and with Space, before
it says that it is ready.

The check requires, of each match:

- both games load the battle with the same rules, each the other way round from
  a new room's, and the unit limit five higher;
- with random starts turned off, both games place the host at the map's first
  start and the guest at its second.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import shutil
import sys

from kingdoms_lan import SEAT, click, fail, key, play

RULES = re.compile(r"^Kingdoms battle rules (.+)$", re.M)
BOXES = [(565, 94 + 22 * row) for row in range(6)]  # Line of Sight to Crusades Balance, from the top
MORE_UNITS = (538, 226)  # the arrow at the right end of the unit limit's slider
TAB, ENTER, SPACE, RIGHT = (43, 9), (40, 13), (44, 32), (79, 1073741903)
TICKS = "60"

# A new room has line of sight and random starts ticked, and 150 units a player.
TURNED = (
    "MonarchDeath 1 StartLocations 0 Mapping 1 LineOfSight 0 CheatCodes 1 Watching 1 "
    "MapScript 0 SlowGame 0 CrusadesBalance 1 units 155"
)
STEP = 5  # units

# Tab visits the controls in the screen file's order: the host's own row, the chat, Options, the
# six boxes from the lowest up, then the unit limit's slider.
FIRST_BOX = 15  # Tabs from an untouched room to the first box
BOX_COUNT = len(BOXES)


def press(place, button):
    """A press and release of one mouse button at a point."""
    return [{**event, "button": button} for event in click(*place)]


def with_mouse(button):
    """Every box once and the slider's arrow five times."""
    return [press(box, button) for box in BOXES] + [press(MORE_UNITS, button)] * STEP


def with_keys():
    """Tab to each box, Space and Enter in turn, then Tab to the slider and the right arrow."""
    steps = [key(TAB) * (FIRST_BOX - 1)]
    steps += [key(TAB) + key(SPACE if box % 2 == 0 else ENTER) for box in range(BOX_COUNT)]
    return steps + [key(TAB)] + [key(RIGHT)] * STEP


def by_guest(button):
    """The same presses from the guest, which may change none."""
    return [press(box, button) + key(SPACE) for box in BOXES] + [press(MORE_UNITS, button) + key(RIGHT)]


def check(command, scratch, name, pair, steps, button):
    """Plays one match; returns what it showed."""
    texts, logs = play(
        command, scratch / name, lambda _folder, _name: ["--seed", "7", "--match-ticks", TICKS],
        room=(steps, by_guest(button)), pair=pair,
    )  # fmt: skip
    rules = [RULES.findall(text) for text in texts]
    if rules != [[TURNED], [TURNED]]:
        fail(f"{name}: the battle started with other rules than the host's: {rules}", logs)
    # Each game names its own player first; the host has the first seat.
    starts = [{seat[1]: seat[-1] for seat in SEAT.findall(text)} for text in texts]
    if starts != [{"local": "StartPos1", "remote": "StartPos2"}, {"local": "StartPos2", "remote": "StartPos1"}]:
        fail(f"{name}: the starts are not the map's first two in order: {starts}", logs)
    return f"{name}: both games started with {TURNED}"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    matches = (
        ("mouse", with_mouse("left"), "left"),
        ("right-button", with_mouse("right"), "right"),
        ("keys", with_keys(), "left"),
    )
    with ThreadPoolExecutor(len(matches) if sys.platform.startswith("linux") else 1) as pool:
        running = [
            pool.submit(check, command, args.scratch, name, pair, steps, button)
            for pair, (name, steps, button) in enumerate(matches)
        ]
        for match in running:
            print(match.result(), flush=True)


if __name__ == "__main__":
    main()
