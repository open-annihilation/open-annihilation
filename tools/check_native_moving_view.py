#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Move a turned Total Annihilation view while the wheel's zoom still eases.

The view is turned, tilted, scrolled and zoomed again, with a jump on the small
map and without one, about the middle of the battlefield and about a point
aside, for either limit of the zoom out. The game exits 1 when the ground in
the middle of a picture strays more than a few pixels, in the next one, from
where the move and the zoom about the pointer take it.
"""

from concurrent.futures import ThreadPoolExecutor
import re
import sys

from check_native_full_turn import play

MAPS = ("The Pass", "Canal Crossing")
RUNS = 32  # four moves, two limits, two pointers, with a jump and without


def main(game, data):
    """Move over every map at once."""
    with ThreadPoolExecutor(max_workers=len(MAPS)) as pool:
        done = list(pool.map(lambda name: play(game, data, "", "1", OA_MOVING_VIEW=name), MAPS))
    wrong = [f"{name}: the game exited {code}\n{report}" for name, (code, report) in zip(MAPS, done)
             if code or f"moving view: {name}, {RUNS} runs, 0 astray" not in report]
    if wrong:
        sys.exit("\n".join(wrong))
    for _, report in done:
        print("\n".join(re.findall("^moving view: .*$", report, re.M)))


if __name__ == "__main__":
    main(*sys.argv[1:])
