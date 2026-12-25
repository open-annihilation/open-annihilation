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

import os
from pathlib import Path
import sys
import tempfile

from check_native_mod_unit import extract
from check_native_openings import DARIEN, play

TERRAIN = "maps/per mare per terras.tnt"
MISSION = "takmission05_dh"
TICKS = 300
EXPECTED = "9d52f64efc694bf0"

# Type, cell, player and facing.
UNITS = (("VERMER", 96, 294, 1, 270), ("TARLICH", 102, 294, 1, 270), ("TARZOM", 346, 6, 2, 0))
ORDERS = [dict(tick=20, slot=162, x=83, z=294), dict(tick=20, slot=98, x=87, z=294)]

HEADER = """[GlobalHeader]
{
missionname=takmission05_dh;
missiondescription=;
kingdom=veruna;
ismission=0;
lineofsight=1;
mapping=0;
tidalstrength=20;
solarstrength=20;
lavaworld=0;
killmul=50;
timemul=0;
minwindspeed=25;
maxwindspeed=5000;
gravity=112;
maxunits=200;
nosealeveltrigger=0;
waterdoesdamage=0;
waterdamage=100;
Player1=logo 2 veruna;
Player2=passive opponent logo 1 taros;
Player9=passive opponent;
Player10=passive neutral;
numplayers=;
size=5 x 8;
memory=16 mb;
KillAllMobileUnits=1;
AllUnitsKilled=1;
[Map Data]
{
Type=Schema;
aiprofile=DEFAULT;
"""


def mission_text():
    """The mission file: its header, the units and the two starting places."""
    text = HEADER + "[units]\n{\n"
    for index, (name, x, z, player, angle) in enumerate(UNITS):
        text += (f"[unit{index}]\n{{\nUnitname={name};\nIdent=;\nXPos={x};\nYPos=80;\nZPos={z};\n"
                 f"Player={player};\nHealthPercentage=100;\nManaPercentage=100;\nAngle={angle};\n"
                 "Kills=0;\n}\n")
    text += "}\n[specials]\n{\n"
    for index, z in enumerate((296, 336)):
        text += (f"[special{index}]\n{{\nspecialwhat=StartPos{index + 1};\nXPos=92;\n"
                 f"ZPos={z};\n}}\n")
    return text + "}\n}\n}\n"


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_shore_walk.py OA-TOOL GAME")
    tool, game = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix="oa-shore-walk-") as folder:
        root = Path(folder)
        missions = root / "mod" / "missions"
        missions.mkdir(parents=True)
        terrain = root / "terrain.tnt"
        extract(tool, Path(os.environ["OA_KINGDOMS_GAME_DIR"]), TERRAIN, terrain)
        terrain.rename(missions / f"{MISSION}.tnt")
        (missions / f"{MISSION}.ota").write_text(mission_text(), encoding="ascii", newline="\r\n")
        (missions / f"{MISSION}.tdf").write_text(
            "".join(f"[{name}]\n{{\n}}\n" for name, *_rest in sorted(UNITS)),
            encoding="ascii", newline="\r\n")
        (missions / f"{MISSION}.txt").write_text("A walk along the shore.\n", encoding="ascii",
                                                 newline="\r\n")
        report, found = play(game, DARIEN, MISSION, TICKS, {"moves": ORDERS},
                             ("--mod-dir", str(root / "mod")))
    if "3 unit placements" not in report:
        sys.exit(f"the made-up mission did not open\n{report}")
    if found != EXPECTED:
        sys.exit(f"ticks 1 to {TICKS}: digest {found}, the original's is {EXPECTED}")
    print(f"shore walk: {TICKS} ticks as recorded")


if __name__ == "__main__":
    main()
