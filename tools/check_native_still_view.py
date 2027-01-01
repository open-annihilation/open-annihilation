#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Zoom over Total Annihilation maps and hold the view still at every rest.

The wheel zooms from the nearest view out to the whole map, from above in each
renderer and turned in Full 3D, with the view held to the map and let past its
edge. At each zoom the view rests for 60 frames, and the game exits 1 when the
pictures show the map's middle more than a screen pixel from where it was, or
when the zoom never arrives.

The Pass is wider than either window's battlefield, Canal Crossing is taller,
and both are smaller than it when the whole map shows. Lava Highground's many
tiles fill the room a tilted view has for them, and its zoom arrives too.
"""

from concurrent.futures import ThreadPoolExecutor
import re
import sys

from check_native_full_turn import play

MAPS = ("The Pass", "Canal Crossing")
WINDOWS = ((640, 480), (1920, 1080))
# The turn and the tilt in Full 3D, and whether the view is held to the map: from above, with a
# small tilt as a player makes it, and turned too.
LOOKS = (((0, -10), True), ((0, -10), False), ((35, -20), True), ((0, 0), True), ((0, 0), False))


def rest(game, data, name, window, look, held):
    """Zoom over one map in one window, and return what is wrong, or nothing, with the game's line."""
    code, report = play(game, data, "", "1", OA_STILL_VIEW=name, OA_STILL_VIEW_WIDTH=str(window[0]),
                        OA_STILL_VIEW_HEIGHT=str(window[1]), OA_STILL_VIEW_YAW=str(look[0]),
                        OA_STILL_VIEW_PITCH=str(look[1]), OA_STILL_VIEW_HELD=str(int(held)))
    case = f"turned {look} {'held to the map' if held else 'past its edge'}"
    found = re.search(r"^still view: .*, \d+ rests of 60 frames, 0 moving$", report, re.M)
    if code or not found:
        return f"{name} at {window} {case}: the game exited {code}\n{report}", ""
    return "", f"{found[0]}, {case}"


def main(game, data):
    """Rest over every map in every window, twelve at once."""
    runs = [(name, window, look, held) for window in reversed(WINDOWS) for name in MAPS
            for look, held in LOOKS]
    runs.append(("Lava Highground", WINDOWS[0], *LOOKS[0]))
    with ThreadPoolExecutor(max_workers=12) as pool:
        done = list(pool.map(lambda run: rest(game, data, *run), runs))
    for _, line in done:
        if line:
            print(line)
    wrong = [problem for problem, _ in done if problem]
    if wrong:
        sys.exit("\n".join(wrong))


if __name__ == "__main__":
    main(*sys.argv[1:])
