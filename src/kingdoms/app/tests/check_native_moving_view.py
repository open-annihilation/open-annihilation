#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Move the view of a Kingdoms battle while the wheel's zoom still eases.

The player has looked round at the battle's start, put the view straight and
gone to the map's middle by the small map. Then the view is turned, tilted,
scrolled or zoomed again before a zoom has come to rest. The report says where
every picture shows the map's middle. From one picture to the next it goes
only where the zoom about the pointer and the scroll take it, within a few
screen pixels, so what the player looks at stays in view.

    check_native_moving_view.py GAME ARGUMENT...
"""

from concurrent.futures import ThreadPoolExecutor
import math
import os
from pathlib import Path
import re
import sys

from battle_steps import check, click, key, secondary
import check_native_whole_map as whole_map

MAP = "The Drafis Bridge"
SIZE = (640, 480)
FIELD = SIZE[0] - whole_map.PANEL[0], SIZE[1] - whole_map.PANEL[1]
MIDDLE = FIELD[0] // 2, FIELD[1] // 2
# The map's middle on the small map.
SMALL_MAP = (576, 64)
ALT, LEFT = (1073742050, 226), (1073741904, 80)
ALT_R = key(ord("r"), 21)
# Pictures measured, the pixels a drag goes for each, and how far the ground may go astray.
MOVES, DRAG, MOST_ASTRAY = 12, 4, 6.0
# The map's middle is this near the battlefield's once the small map has been pressed there.
NEAR = 160
LIMITS = ("whole-map", "automatic")
POINTERS = (MIDDLE, (MIDDLE[0] + 150, MIDDLE[1] - 100))


def pointer(at):
    """Move the pointer."""
    return {"kind": "pointer_move", "x": at[0], "y": at[1]}


def drag(at, way):
    """Alt and a drag from a point: the presses, and where the pointer is in each step after them."""
    path = [(at[0] + way[0] * step, at[1] + way[1] * step) for step in range(1, MOVES + 1)]
    return [[pointer(at)], [key(*ALT)[0]], [{"kind": "button_down"}]], path


def moved(act, at, jumps):
    """The steps of one run, and where the pointer is in each of the last ones, which are measured."""
    look, path = drag(MIDDLE, (6, -2))
    released = [[{"kind": "button_up"}], [key(*ALT)[1]]]
    # A look round at the start, and the view straight again.
    steps = [*look, *[[pointer(place)] for place in path], *released,
             [key(*ALT)[0]], ALT_R, [key(*ALT)[1]], None]
    jump = [secondary(*SMALL_MAP), [pointer(at)]]
    if not jumps:
        steps += jump + [None] * 3
    wheel = whole_map.turn(6, at)
    way = {"turn": (DRAG, 0), "tilt": (0, -DRAG), "scroll": (DRAG, 0), "zoom": (DRAG, 0)}[act]
    press, path = drag(at, way)
    if act in ("turn", "tilt"):
        steps += [wheel, None, *(jump if jumps else []), *press, *[[pointer(place)] for place in path]]
        return steps, path
    if act == "zoom":
        # The wheel turns in the middle of the drag, or as the view first turns after a jump.
        half = 0 if jumps else MOVES // 2
        steps += [*(jump if jumps else []), *press, *[[pointer(place)] for place in path[:half]]]
        steps += [[pointer(path[half]), whole_map.turn(6, path[half])[1]] + whole_map.turn(5, path[half])[1:]]
        steps += [[pointer(place)] for place in path[half + 1:]]
        return steps, path[half:]
    # The view is turned at once, and an arrow held to the end.
    steps += [wheel, None, *press, [pointer(path[-1])], *released, *(jump if jumps else [[pointer(at)]])]
    steps += [[key(*LEFT)[0]], *[None] * MOVES]
    return steps, [at] * MOVES


def astray(places, pointers, scrolls):
    """How far each picture's map middle lies from where the zoom takes the last one's, in screen pixels."""
    found = []
    for (x, y, zoom), (next_x, next_y, next_zoom), at in zip(places, places[1:], pointers):
        scale = next_zoom / zoom
        found.append((next_x - at[0] - (x - at[0]) * scale, next_y - at[1] - (y - at[1]) * scale))
    if scrolls:
        # The same distance in every picture, whatever the zoom: the middle one is the scroll.
        usual = [sorted(part)[len(found) // 2] for part in zip(*found)]
        if not 1 < math.hypot(*usual) < 100:
            return [math.inf]
        found = [(across - usual[0], down - usual[1]) for across, down in found]
    return [math.hypot(*far) for far in found]


def played(run, choose, act, limit, at, jumps):
    """One battle, and what is wrong with it."""
    begin = [None, click(121, 298), None, choose, whole_map.SIGHT, whole_map.REVEALED, click(563, 432), None, None]
    steps, pointers = moved(act, at, jumps)
    case = f"{act}, zoom out to {limit}, pointer {at}, {'with' if jumps else 'without'} a jump"
    report = check(run, case, begin + steps, None, "Reset view: classic projection.", "Turned view: ",
                   display={"view_places": True}, size=SIZE, timeout=300,
                   preferences={"open-annihilation.max-zoom-out": limit})
    if f"Terrain: {MAP},".lower() not in report.lower():
        sys.exit(f"{case}: another map was played: {re.findall('Terrain: .*', report)}")
    places = [tuple(map(float, found)) for found in
              re.findall(r"^Map middle drawn at (\S+),(\S+) zoom ([\d.e+-]+)\.$", report, re.M)]
    places = places[-len(pointers) - 1:]
    if places[1][2] == places[0][2] or (limit == "whole-map" and places[-1][2] == places[-2][2]):
        sys.exit(f"{case}: the zoom had come to rest: {places}")
    far = astray(places, pointers, act == "scroll")
    if max(far) > MOST_ASTRAY:
        sys.exit(f"{case}: the ground goes {max(far):.1f} pixels astray: {[round(value, 1) for value in far]}, {places}")
    # A zoom about another point than the middle takes the view on from there.
    if at == MIDDLE and math.dist(places[0][:2], MIDDLE) > NEAR:
        sys.exit(f"{case}: the view is not where the small map was pressed: {places[0]}")
    print(f"{case}: within {max(far):.1f} pixels")


def main(*command):
    """Every move, with and without a jump, several at once."""
    installed = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    if not any(p.name.lower() == "ipdata.hpi" for p in installed.iterdir()):
        print("The list of maps is the one of The Iron Plague.")
        return 77
    run = [*command, "--renderer=full-3d"]
    choose = whole_map.map_choices(command[0], [MAP])[MAP]
    with ThreadPoolExecutor(max_workers=8) as pool:
        runs = [pool.submit(played, run, choose, act, limit, at, jumps)
                for act in ("turn", "tilt", "scroll", "zoom") for limit in LIMITS
                for at in POINTERS for jumps in (False, True)]
    failed = [str(run.exception()) for run in runs if run.exception()]
    if failed:
        sys.exit("\n\n".join(failed))
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
