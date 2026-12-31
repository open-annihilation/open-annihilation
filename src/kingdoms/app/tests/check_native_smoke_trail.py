#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A shot that leaves smoke behind it plays, and plays the same each time.

No installed weapon has a smoke trail. The made-up battle's archer shoots with one, given by a
mod's unit file. Each puff draws on the match's chance, so the battle with the trail is not the
battle without it, but two battles with it are alike.
"""

import os
from pathlib import Path
import re
import sys
import tempfile

from check_native_mod_unit import extract
from staged_battle import play_staged

ARCHER = "TARARCH"
UNITS = ((ARCHER, 22, 114, 1, 90), ("ARASWORD", 34, 114, 2, 270))
PIT = ("maps/kaf's pit.tnt", (30, 118), "taros", "taros", "aramon")
TICKS = 300
WEAPON = re.compile(rb"(?i)(\[WEAPON1\]\s*\{)")
TRAIL = rb"\g<1>\r\n\tSmokeTrail=1;\r\n\tSmokeDelay=3;\r\n"


def main():
    if len(sys.argv) < 3:
        sys.exit("usage: check_native_smoke_trail.py OA-TOOL GAME [OPTION...]")
    tool, game, *options = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix="oa-smoke-trail-") as folder:
        stock = Path(folder) / f"{ARCHER}.fbi"
        extract(tool, Path(os.environ["OA_KINGDOMS_GAME_DIR"]), f"units/{ARCHER}.fbi", stock)
        plain = stock.read_bytes()
    smoking, count = WEAPON.subn(TRAIL, plain, count=1)
    if count != 1:
        sys.exit(f"{ARCHER}.fbi has no first weapon")
    terrain, start, kingdom, side, foe = PIT
    found = [play_staged(tool, game, terrain, UNITS, start, kingdom, side, foe, TICKS,
                         {"play_past_end": True}, files={f"units/{ARCHER}.fbi": unit},
                         options=options)
             for unit in (plain, smoking, smoking)]
    if found[0] == found[1]:
        sys.exit(f"digest {found[0]} with and without a smoke trail: no puff was made")
    if found[1] != found[2]:
        sys.exit(f"digests {found[1]} and {found[2]} for one battle with a smoke trail")
    print("a smoke trail: the same battle twice", found[1])


if __name__ == "__main__":
    main()
