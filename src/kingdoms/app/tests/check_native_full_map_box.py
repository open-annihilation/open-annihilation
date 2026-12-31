#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A box drawn on the full map selects the player's units in it.

Tab opens the map over a made-up battle with two swordsmen at its west side and
an archer at its east side. A box round the west side selects the two. One round
the east side with Shift held adds the archer, and without Shift selects the
archer alone. Then a click on the map gives the archer a move there. All of it
holds without ui.megamap and with it.
"""

import re
import sys

from battle_steps import click, key
from check_native_command_orders import CASTLES, FAR_ZOMBIE, SHIFT, drag, held
from check_native_hack_battles import battle, require

UNITS = (("ARASWORD", 28, 228, 1, 180), ("ARASWORD", 32, 228, 1, 180),
         ("ARAARCH", 200, 228, 1, 180), FAR_ZOMBIE)
# The map is 384 cells across and 432 pixels, from column 40.
WEST, EAST = (48, 60, 150, 400), (220, 60, 420, 400)
PLACE = (330, 250)
PRESSES = [
    (40, key(9, 43)),
    (60, drag(*WEST)),
    (90, held(SHIFT, drag(*EAST))),
    (120, drag(*EAST)),
    (150, click(*PLACE)),
]


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_full_map_box.py OA-TOOL GAME")
    said = []
    for hacks in ("", "ui.megamap: true"):
        report = battle(sys.argv[1:], CASTLES, UNITS, 400, PRESSES, hacks)
        chosen = [int(count) for count in re.findall(r"^Selected local units: (\d+)", report, re.M)]
        moved = re.findall(r"^MOVE slot (\d+) Move_Ground target", report, re.M)
        said.append(require(hacks or "without the hack", {
            "the map opens": "Full map on at tick 40" in report,
            f"the boxes select 2, then 3, then 1 ({chosen})": chosen == [2, 3, 1],
            f"the archer alone moves ({moved})": moved == ["186"],
        }, [report]))
    print("\n".join(said))


if __name__ == "__main__":
    main()
