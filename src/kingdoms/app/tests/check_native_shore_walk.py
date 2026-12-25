#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Two units ordered in one tick walk along a shore as the original game recorded it.

A made-up mission puts a Mer Warrior and a Lich among the scenery of Per
Mare Per Terras. The corpses of these types are the last scenery the battle
loads, and they make its list of scenery grow. The Mer Warrior stands on
scenery that blocks its way, so its first search fails and the order is taken
again 15 ticks later. A search that reads the list where it was before it grew
finds a way at once. The expected value digests the original game's own trace
of the same 300 ticks.
"""

import sys

from staged_battle import play_staged

TERRAIN = "maps/per mare per terras.tnt"
TICKS = 300
EXPECTED = "9d52f64efc694bf0"

# Type, cell, player and facing.
UNITS = (("VERMER", 96, 294, 1, 270), ("TARLICH", 102, 294, 1, 270), ("TARZOM", 346, 6, 2, 0))
ORDERS = [dict(tick=20, slot=162, x=83, z=294), dict(tick=20, slot=98, x=87, z=294)]


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_shore_walk.py OA-TOOL GAME")
    tool, game = sys.argv[1:]
    found = play_staged(tool, game, TERRAIN, UNITS, (92, 296), "veruna", "veruna", "taros", TICKS,
                        {"moves": ORDERS})
    if found != EXPECTED:
        sys.exit(f"ticks 1 to {TICKS}: digest {found}, the original's is {EXPECTED}")
    print(f"shore walk: {TICKS} ticks as recorded")


if __name__ == "__main__":
    main()
