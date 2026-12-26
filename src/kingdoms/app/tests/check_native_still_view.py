#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Zoom over Kingdoms battles and hold the view still at every rest.

The wheel zooms from the nearest view out to the whole map, from above in each
renderer and tilted in Full 3D. At each zoom the view rests, and the report
says where every picture shows the map's middle: over the last 60 pictures of a
rest it stays within a screen pixel, at one zoom.

Drialia's Cliffs is wider than the battlefield of the small window, The Drafis
Bridge and Jungle Hunt are taller than either, and all are smaller than the
battlefield once the whole map shows. Troubled Waters is lower than the
battlefield of the largest window at its own scale already.

    check_native_still_view.py RENDERER GAME ARGUMENT...
"""

from concurrent.futures import ThreadPoolExecutor
import math
import os
from pathlib import Path
import re
import sys

from battle_steps import check, click, key
import check_native_whole_map as whole_map

WINDOWS = ((640, 480), (1920, 1080))
MAPS = ("Drialia's Cliffs", "The Drafis Bridge", "Jungle Hunt")
SMALL, LARGE = "Troubled Waters", (3840, 2160)
CELLS = whole_map.MAPS | {"Jungle Hunt": (224, 224)}
# Notches of the wheel to each rest: the nearest view, two between, and the whole map.
RESTS = (12, -8, -5, -40)
# A tilt as a player makes it, and a tilt the other way with a turn, in pixels of the drag.
TILTED, TURNED = (0, -40), (60, 40)
# A zoom has this long to arrive and a view to settle, before the pictures that are measured.
EASING, RESTING = 135, 60
MOST_MOVED = 1.0
ALT = (1073742050, 226)


def tilted(at, pixels):
    """Alt and a drag that tilts the view, a quarter of a degree a pixel."""
    down, up = key(*ALT)
    return [[{"kind": "pointer_move", "x": at[0], "y": at[1]}], [down], [{"kind": "button_down"}],
            [{"kind": "pointer_move", "x": at[0] + pixels[0], "y": at[1] + pixels[1]}],
            [{"kind": "button_up"}], [up], None]


def rested(run, name, choose, size, tilt, stops=RESTS):
    """One battle, resting at each zoom, and what moved there."""
    # The battle is no larger than the map, however large the window.
    field = [min(size[axis], CELLS[name][axis] * 16) - whole_map.PANEL[axis] for axis in (0, 1)]
    at = field[0] // 2, field[1] // 2
    steps = [None, click(121, 298), None, choose, whole_map.SIGHT, whole_map.REVEALED, click(563, 432), None, None]
    if tilt:
        steps += tilted(at, tilt)
    ends = []
    for notches in stops:
        steps += [whole_map.turn(notches, at), *[None] * (EASING + RESTING)]
        ends.append(len(steps))
    case = f"{name} {size[0]}x{size[1]} {f'tilted {tilt}' if tilt else 'from above'}"
    report = check(run, case, steps, None, display={"view_places": True}, size=size, timeout=300,
                   preferences={"open-annihilation.max-zoom-out": "whole-map"},
                   extra=["--resolution", f"{size[0]}x{size[1]}"])
    if f"Terrain: {name},".lower() not in report.lower():
        sys.exit(f"{case}: another map was played: {re.findall('Terrain: .*', report)}")
    if tilt and "Turned view: " not in report:
        sys.exit(f"{case}: the view was not turned")
    # The last picture is the last step's, so each rest is counted from the end.
    places = [tuple(map(float, found)) for found in
              re.findall(r"^Map middle drawn at (\S+),(\S+) zoom ([\d.e+-]+)\.$", report, re.M)]
    if len(places) < len(stops) * (EASING + RESTING):
        sys.exit(f"{case}: only {len(places)} pictures were drawn")
    wrong, moved = [], []
    for end in ends:
        last = len(places) - (len(steps) - end)
        rest = places[last - RESTING:last]
        far = max(math.dist(rest[0][:2], place[:2]) for place in rest)
        moved.append(round(far, 3))
        if far > MOST_MOVED or len({place[2] for place in rest}) != 1:
            wrong.append(f"at zoom {rest[-1][2]} the map moves {far:.1f} pixels: {rest[:6]}")
    zooms = [places[len(places) - (len(steps) - end) - 1][2] for end in ends]
    least = whole_map.whole_zoom(CELLS[name], field)
    if sorted(zooms, reverse=True) != zooms or zooms[0] != whole_map.CLOSEST or abs(zooms[-1] - least) > 0.001:
        wrong.append(f"the rests were at zooms {zooms}")
    if wrong:
        sys.exit(f"{case}: " + "; ".join(wrong))
    print(f"{case}: still within {max(moved)} pixels at zooms {zooms}")


def main(renderer, *command):
    """Rests over each map in each window, several at once."""
    installed = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    if not any(p.name.lower() == "ipdata.hpi" for p in installed.iterdir()):
        print("The list of maps is the one of The Iron Plague.")
        return 77
    run = [*command, f"--renderer={renderer}"]
    choices = whole_map.map_choices(command[0], [*MAPS, SMALL])
    battles = [(name, size, None) for name in MAPS for size in WINDOWS] + [(SMALL, LARGE, None)]
    if renderer == "full-3d":
        # The processor draws these, the large ones slowly: they rest at one zoom fewer, and start first.
        turned = [(name, WINDOWS[1], TILTED, (12, -8, -45)) for name in MAPS]
        turned += [("Jungle Hunt", WINDOWS[1], TURNED, (12, -8, -45)), ("Jungle Hunt", WINDOWS[0], TURNED)]
        battles = turned + [(name, WINDOWS[0], TILTED) for name in MAPS] + battles
    with ThreadPoolExecutor(max_workers=8) as pool:
        runs = [pool.submit(rested, run, name, choices[name], *battle) for name, *battle in battles]
    failed = [str(run.exception()) for run in runs if run.exception()]
    if failed:
        sys.exit("\n\n".join(failed))
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
