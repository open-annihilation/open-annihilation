#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Ground routes in a live match go around obstacles instead of stopping on them."""

import re
import sys

from battle_steps import check, darien_steps

CELL = 16 * 65536


def require_search(name, report):
    """The running search seeded and expanded. A stored limit is not enough."""
    found = re.search(
        r"^SEARCH worked (\d+) seeds (\d+) expansions (\d+)$", report, re.MULTILINE
    )
    if not found or min(int(group) for group in found.groups()) < 1:
        sys.exit(f"{name} did not search a ground route\n{report}")
    return tuple(int(group) for group in found.groups())


def require_arrival(name, report, slot, cell_x, cell_z, victory=False):
    """The ordered unit reached the cell, within a few cells of its centre.

    With `victory`, a mission won by reaching the cell ends the match on arrival, so the
    victory tick stands for the arrival and the unit's last position must be at the cell.
    """
    found = re.search(
        rf"^MOVE slot {slot} final XYZ (-?\d+),(-?\d+),(-?\d+) arrived at tick (\d+)$",
        report,
        re.MULTILINE,
    )
    won = re.search(r"^Victory at tick (\d+)\.$", report, re.MULTILINE) if victory else None
    if won and not found:
        found = re.search(
            rf"^MOVE slot {slot} final XYZ (-?\d+),(-?\d+),(-?\d+) has not reached the goal$",
            report,
            re.MULTILINE,
        )
        if found:
            found = (*found.groups(), won[1])
    elif found:
        found = found.groups()
    if not found:
        sys.exit(f"{name} did not arrive\n{report}")
    x, _y, z, tick = (int(group) for group in found)
    limit = 4 * CELL
    if abs(x - cell_x * CELL) > limit or abs(z - cell_z * CELL) > limit:
        sys.exit(f"{name} arrived away from cell {cell_x},{cell_z}\n{report}")
    return tick


def darien(command):
    """Seed 7, first Darien chapter: slot 110 once to the well at (118, 84)."""
    door, player, ok, start = darien_steps()
    report = check(
        [*command, "--match-ticks", "4000", "--seed", "7"],
        "darien well",
        [door, player, ok, start, [ok[0]]],
        None,
        "Requested match seed: 7",
        "Order after tick 20: MOVE slot 110 Move_Ground",
        moves=[(20, 110, 118, 84)],
        timeout=600,
    )
    worked = require_search("darien well", report)
    tick = require_arrival("darien well", report, 110, 118, 84, victory=True)
    print("darien well", tick, *worked)


def skirmish(command):
    """Inner Circle: the king walks east through the tower he has just built."""
    moves = [
        {"tick": 1, "slot": 54, "x": 34, "z": 164, "build": "ARAAT"},
        {"tick": 1000, "slot": 54, "x": 48, "z": 166},
    ]
    report = check(
        [*command, "--terrain", "Inner Circle", "--seed", "7", "--resolution", "640x480",
         "--match-ticks", "2500"],
        "skirmish tower",
        [None],
        None,
        "Order after tick 1: BUILD ARAAT",
        "Order after tick 1000: MOVE slot 54 Move_Ground",
        "Requested match seed: 7",
        display={"moves": moves, "random_start_locations": False},
        snapshot=True,
        timeout=600,
    )
    tower = re.search(
        r"^FINAL slot \d+ ARAAT #\d+ XYZ (-?\d+),(-?\d+),(-?\d+) ", report, re.MULTILINE
    )
    if not tower:
        sys.exit(f"skirmish tower has no standing tower\n{report}")
    worked = require_search("skirmish tower", report)
    tick = require_arrival("skirmish tower", report, 54, 48, 166)
    arrived = re.search(
        r"^MOVE slot 54 final XYZ (-?\d+),(-?\d+),(-?\d+) arrived at tick", report, re.MULTILINE
    )
    if int(arrived[1]) <= int(tower[1]):
        sys.exit(f"skirmish tower stopped on the near side of the tower\n{report}")
    print("skirmish tower", tick, *worked)


def main(argv):
    mode, command = argv[1], argv[2:]
    if mode == "darien":
        darien(command)
    elif mode == "skirmish":
        skirmish(command)
    else:
        sys.exit(f"Unknown path check {mode}")


if __name__ == "__main__":
    main(sys.argv)
