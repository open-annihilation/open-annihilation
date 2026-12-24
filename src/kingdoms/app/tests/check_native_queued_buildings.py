#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Queue buildings with Shift held and see each of them through.

While Shift is held the battle shows the outline of every building still to be
placed. The king is given one tower, or two walls and then a tower. He takes
his orders in turn, so once a click selects the finished tower, all are up.

- one, three: he puts them all up. Once the first of three is up, Shift shows
  the outline of the third and nothing where the first stands.
- cancelled: Stop ends the orders, and Shift held again shows no outline.
- dies: a trained builder destroys itself with a tower still to place.
- saved: the game is saved and loaded with all three to come, and he puts them
  all up.
"""

import re
import sys

from battle_steps import check, click, key, ppm_pixel, secondary
from check_native_skirmish import fixed_start

SHIFT_DOWN, SHIFT_UP = ([event] for event in key(1073742049, 225))
CTRL_DOWN, CTRL_UP = ([event] for event in key(1073742048, 224))
STOP = key(115, 22)
KING = (256, 185)
KEEP, KEEP_SITE, BUILDER = (352, 405), (144, 185), (352, 405)  # the keep's menu ends with a builder
WALL, TOWER = (32, 405), (224, 405)  # the tower's button is the same in the builder's menu
SITES = [(160, 185), (160, 250), (330, 250)]
ONE = [(TOWER, SITES[0])]
THREE = list(zip((WALL, WALL, TOWER), SITES))
EMPTY = (420, 300)  # open ground, where a secondary click ends a placement
WALL_TICKS = 240  # more than the king takes to walk to the first wall's site and put it up
TOWER_TICKS = 1100  # the same for a tower
QUEUE_TICKS = 1700  # the same for all three
KEEP_TICKS = 2400  # the same for a keep
BUILDER_TICKS = 1100  # and for the keep to train a builder
CONSTRUCTION = re.compile(r"^Construction slot (\d+) (?:ARAWALL|ARAAT) XYZ ", re.M)
ORDERED = re.compile(r"^ORDER slot (\d+) MobileBuild target ", re.M)
SELECTED = re.compile(r"^Selected slot (\d+)$", re.M)
REACH = 14  # pixels about a site in which its outline shows


def with_ctrl(code, scan):
    return CTRL_DOWN + key(code, scan) + CTRL_UP


def king():
    """A battle with the king selected."""
    return fixed_start() + [click(*KING), None, None]


def queue(buildings):
    """Order each building at its site with Shift held, then let go of Shift and move the pointer.

    A key's command takes Shift as the last pointer event had it.
    """
    steps = [SHIFT_DOWN]
    for button, site in buildings:
        steps += [click(*button), None, click(*site)[:1], click(*site), None, secondary(*EMPTY), None]
    return steps + [None] * 4 + [SHIFT_UP, click(*EMPTY)[:1], None]


def look(held):
    """Give the picture time to change with Shift held, or without it."""
    return [SHIFT_DOWN if held else None, None, None]


def play(command, name, steps, pictures=None):
    return check(command, name, steps, None, snapshot=pictures is not None, pictures=pictures,
                 timeout=300)


def shown_with_shift(command, name, steps):
    """How many pixels Shift changes about each site."""
    pictures = []
    for held in (True, False):
        play(command, f"{name}, Shift {'held' if held else 'free'}", steps + look(held), pictures)
    held, free = pictures
    return [sum(ppm_pixel(held, x, y) != ppm_pixel(free, x, y)
                for x in range(left - REACH, left + REACH + 1)
                for y in range(top - REACH, top + REACH + 1)) for left, top in SITES]


def built(command, name, buildings, steps, ticks):
    """Play the steps and then these ticks: every building was begun, and the last one is up."""
    _button, last = buildings[-1]
    report = play(command, name, steps + [None] * ticks + [click(*last), None, None])
    begun = CONSTRUCTION.findall(report)
    if len(ORDERED.findall(report)) != len(buildings) or len(begun) != len(buildings):
        sys.exit(f"{name}: not {len(buildings)} buildings were ordered and begun, but {begun}\n{report}")
    if SELECTED.findall(report)[-1:] != begun[-1:]:
        sys.exit(f"{name}: the last building, {begun[-1]}, is not up\n{report}")
    print(f"{name}: {len(buildings)} put up")
    return report


def one(command):
    built(command, "one", ONE, king() + queue(ONE), TOWER_TICKS)


def three(command):
    ordered = king() + queue(THREE)
    built(command, "three", THREE, ordered, QUEUE_TICKS)
    before = shown_with_shift(command, "before the first", ordered)
    after = shown_with_shift(command, "after the first", ordered + [None] * WALL_TICKS)
    if not before[1] or not before[2] or after[0] or not after[2]:
        sys.exit(f"three: Shift changed {before} pixels at the sites, then {after}")


def cancelled(command):
    ordered = king() + queue(THREE)
    before = shown_with_shift(command, "ordered", ordered)
    after = shown_with_shift(command, "cancelled", ordered + [STOP, None])
    if not all(before[1:]) or any(after):
        sys.exit(f"cancelled: Shift changed {before} pixels at the sites, then {after}")
    report = play(command, "played on", ordered + [STOP] + [None] * TOWER_TICKS)
    if len(ORDERED.findall(report)) != len(THREE) or len(CONSTRUCTION.findall(report)) > 1:
        sys.exit(f"cancelled: the king went on building\n{report}")
    print("cancelled: no outline is left")


def dies(command):
    trained = king() + [click(*KEEP), click(*KEEP_SITE)] + [None] * KEEP_TICKS
    trained += [with_ctrl(102, 9), None, click(*BUILDER)] + [None] * BUILDER_TICKS
    trained += [with_ctrl(98, 5), None, None]
    report = play(command, "dies", trained + queue([THREE[2]]) + [with_ctrl(100, 7)] + [None] * 300)
    builder = re.search(r"^Construction slot (\d+) ARABUILD ", report, re.M)
    ordered = ORDERED.findall(report)
    if not builder or ordered[1:] != [builder[1]] or "SelfDestruct for 1 selected" not in report:
        sys.exit(f"dies: no trained builder destroyed itself with a tower ordered\n{report}")
    if CONSTRUCTION.search(report):
        sys.exit(f"dies: the builder began its tower first\n{report}")
    print("dies: the battle goes on without the builder")


def saved(command):
    save = [with_ctrl(115, 22), key(102, 9), key(13, 40), None]
    load = [with_ctrl(108, 15), key(13, 40)] + [None] * 4
    steps = king() + queue(THREE) + save + load + look(True) + [SHIFT_UP]
    report = built(command, "saved", THREE, steps, QUEUE_TICKS)
    if "Restored chapter at tick " not in report:
        sys.exit(f"saved: the game was not loaded\n{report}")


PARTS = {f"--{part.__name__}": part for part in (one, three, cancelled, dies, saved)}

if __name__ == "__main__":
    PARTS[sys.argv[1]](sys.argv[2:])
