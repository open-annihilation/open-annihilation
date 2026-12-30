#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The key bound to UnitInfo opens a unit type's figures over the battle.

The installed key table binds no key to it, so the check gives the player a key table that does.
The figures are the ones the original Kingdoms shows for the five monarchs. With the box open the
battle runs on, only its button, Enter and Escape close it, and the same key reads the next type.
"""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import sys
import tempfile

from battle_steps import check, click, key
from check_native_battle_room import SIDE
from check_native_card_fidelity import has_iron_plague
from check_native_console import F1, seen_start
from check_native_skirmish import installed_key_bytes

E = key(101, 8)
ENTER, ESCAPE, SPACE = key(13, 40), key(27, 41), key(32, 44)
RIGHT = key(1073741903, 79)
MONARCH = (256, 185)
GROUND = (330, 330)
# The side panel under the order buttons, and the map above them.
PANEL, MAP = (576, 300), (560, 60)
# The box is centred in the battlefield, and its button stands here.
OK = (438, 283)
# The first button of the monarch's build menu.
BUILD = (32, 405)
# What the original shows for each side's monarch: maximum velocity, acceleration and turn rate.
# The sides stand in the order a press on the player's side cell turns through them.
FIGURES = {
    "aramon": ("ARAKING", "20.4 m/s", "120.00 m/s/s", "247 deg/s"),
    "taros": ("TARNECRO", "18.0 m/s", "120.00 m/s/s", "428 deg/s"),
    "veruna": ("VERMAGE", "21.0 m/s", "120.00 m/s/s", "379 deg/s"),
    "zhon": ("ZONHUNT", "30.0 m/s", "6.00 m/s/s", "66 deg/s"),
    "creon": ("CRESAGE", "19.2 m/s", "120.00 m/s/s", "247 deg/s"),
}
BOX = re.compile(r'^Unit info at 13,111: Ok@438,283(?: picture (\w+))?'
                 r' MaxVelocity "([^"]*)" Acceleration "([^"]*)" TurnRate "([^"]*)" at tick (\d+)\.$', re.M)
CLOSED = re.compile(r"^Unit info closed at tick (\d+)\.$", re.M)


def bound_keys():
    """The installed key table with E bound to UnitInfo."""
    table, bound = re.subn(rb"(LOWER_E\s*=)\s*;", rb"\1 UnitInfo;", installed_key_bytes())
    if bound != 1:
        sys.exit("the installed key table has no free LOWER_E")
    return table


def over(point):
    """The pointer moved to a point, and a frame for the battle to see what is there."""
    return [click(*point)[:1], None]


def played(command, name, steps, side="aramon"):
    """One battle of a side: its report, the boxes it opened and the ticks it closed one at."""
    start = seen_start()
    start[2:2] = [click(*SIDE)] * list(FIGURES).index(side)
    with tempfile.TemporaryDirectory() as folder:
        keys = Path(folder) / "player" / "keys" / "Keys.tdf"
        keys.parent.mkdir(parents=True)
        keys.write_bytes(bound_keys())
        report = check(command, name, start + steps + [None], None, "Ready for play.", timeout=180,
                       extra=("--user-folder", os.fspath(keys.parents[1])), profile_home=folder)
    boxes = [tuple(part.rstrip() for part in box) for box in BOX.findall(report)]
    closed = [int(tick) for tick in CLOSED.findall(report)]
    print(f"{name}: {boxes}, closed at {closed}")
    return report, boxes, closed


def require(held, message, report):
    """Leaves the check when a condition fails."""
    if not held:
        sys.exit(f"{message}\n{report}")


def check_side(command, side):
    """A monarch's figures, and that Escape closes the box."""
    unit, *figures = FIGURES[side]
    report, boxes, closed = played(command, f"{side} monarch", over(MONARCH) + [E, None, ESCAPE], side)
    require([list(box[1:4]) for box in boxes] == [figures], f"{side}'s monarch shows other figures", report)
    # No unit of Creon has a picture among the build pictures of the game.
    require(boxes[0][0] == ("" if side == "creon" else unit), f"{side}'s monarch has another picture", report)
    require(len(closed) == 1, f"Escape did not close {side}'s box", report)


def check_open_box(command):
    """What closes the box, what does not, and that the battle runs on under it."""
    wait = [None] * 10
    held = over(MONARCH) + [E] + wait
    for name, last in (("Enter", ENTER), ("the button", click(*OK))):
        steps = held + [SPACE, click(*GROUND), click(*MAP), RIGHT] + wait + [last, None]
        report, boxes, closed = played(command, f"closed by {name}", steps)
        require(len(boxes) == 1 and len(closed) == 1, f"{name} did not close the box once", report)
        require(closed[0] - int(boxes[0][4]) >= 20, "the battle stood still under the box", report)
        for line in ("Selected slot ", "Radar view at ", "Scrolled view to "):
            require(line not in report, f"the battle took input under the box: {line}", report)


def check_menu(command):
    """Escape closes the last box opened, leaving the other for a second Escape."""
    for name, first, second, order in (
        ("over the menu", F1, E, ["F2Menu at", "Unit info at", "Unit info closed", "F2Menu closed"]),
        ("under the menu", E, F1, ["Unit info at", "F2Menu at", "F2Menu closed", "Unit info closed"]),
    ):
        steps = over(MONARCH) + [first, None, second, None, ESCAPE, None, ESCAPE]
        report, boxes, _ = played(command, name, steps)
        require([box[0] for box in boxes] == ["ARAKING"], "the menu lost the monarch", report)
        actions = re.findall(r"^(?:F2Menu|Unit info) (?:at|closed)", report, re.M)
        require(actions == order, f"{name} opened or closed in the wrong order: {actions}", report)


def check_types(command):
    """A build button gives the type it builds, open ground none, and the key reads again.

    The side panel keeps the last unit the pointer was over; the map does not.
    """
    steps = over(MONARCH) + over(GROUND) + [E, None] + over(MONARCH) + over(MAP) + [E, None]
    report, boxes, _ = played(command, "open ground and the map", steps)
    require(not boxes, "the box opened over open ground or the map", report)
    report, boxes, _ = played(command, "the side panel", over(MONARCH) + over(PANEL) + [E, None])
    require([box[0] for box in boxes] == ["ARAKING"], "the side panel lost the last unit", report)
    steps = [click(*MONARCH), None, None] + over(BUILD) + [E, None] + over(MONARCH) + [E, None]
    report, boxes, closed = played(command, "a build button", steps)
    require(len(boxes) == 2 and not closed, "the key did not read twice", report)
    require(boxes[0][0] not in ("", "ARAKING"), "a build button shows no type of its own", report)
    require(boxes[1][:4] == FIGURES["aramon"], "the monarch did not replace the building", report)
    require(list(boxes[0][1:4]) == ["N\\A"] * 3, "a building shows figures of movement", report)


def main():
    """Every side's monarch, then the box in Aramon's battle."""
    command = sys.argv[1:]
    sides = [side for side in FIGURES if side != "creon" or has_iron_plague(os.environ["OA_KINGDOMS_GAME_DIR"])]
    with ThreadPoolExecutor(max_workers=4) as pool:
        runs = [pool.submit(check_side, command, side) for side in sides]
        runs += [pool.submit(part, command) for part in (check_open_box, check_types, check_menu)]
        for run in runs:
            run.result()


if __name__ == "__main__":
    main()
