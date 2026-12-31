#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Plays a made-up campaign mission on an installed map.

The mission takes the place of a chapter of the book of Darien. A mod folder
holds its files, so the installation stays as it is.
"""

import os
from pathlib import Path
import sys
import tempfile

from check_native_mod_unit import extract
from check_native_openings import DARIEN, play

MISSION = "takmission05_dh"
LOGOS = {"taros": 1, "veruna": 2, "aramon": 3}

HEADER = """[GlobalHeader]
{{
missionname=takmission05_dh;
missiondescription=;
kingdom={kingdom};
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
Player1=logo {logo} {side};
Player2=passive opponent logo {foe_logo} {foe};
Player9=passive opponent;
Player10=passive neutral;
numplayers=;
size=5 x 8;
memory=16 mb;
KillAllMobileUnits=1;
AllUnitsKilled=1;
[Map Data]
{{
Type=Schema;
aiprofile=DEFAULT;
"""


def mission_text(units, start, kingdom, side, foe):
    """The mission file: its header, the units and the two starting places.

    A unit is its type, cell, player and facing, and its health where it is not whole.
    """
    text = HEADER.format(kingdom=kingdom, side=side, logo=LOGOS[side], foe=foe, foe_logo=LOGOS[foe])
    text += "[units]\n{\n"
    for index, (name, x, z, player, angle, *health) in enumerate(units):
        text += (f"[unit{index}]\n{{\nUnitname={name};\nIdent=;\nXPos={x};\nYPos=80;\nZPos={z};\n"
                 f"Player={player};\nHealthPercentage={health[0] if health else 100};\n"
                 f"ManaPercentage=100;\nAngle={angle};\nKills=0;\n}}\n")
    text += "}\n[specials]\n{\n"
    x, z = start
    for index, place in enumerate((z, z + 40)):
        text += (f"[special{index}]\n{{\nspecialwhat=StartPos{index + 1};\nXPos={x};\n"
                 f"ZPos={place};\n}}\n")
    return text + "}\n}\n}\n"


def play_staged(tool, game, terrain, units, start, kingdom, side, foe, ticks, script, said=(),
                files=None, options=(), reports=None):
    """Plays the battle for its ticks and returns the trace's digest.

    The report must hold each text of `said`. `files` maps more of the mod's paths to their bytes.
    A list passed as `reports` receives the report.
    """
    with tempfile.TemporaryDirectory(prefix="oa-staged-battle-") as folder:
        root = Path(folder)
        missions = root / "mod" / "missions"
        missions.mkdir(parents=True)
        ground = root / "terrain.tnt"
        extract(tool, Path(os.environ["OA_KINGDOMS_GAME_DIR"]), terrain, ground)
        ground.rename(missions / f"{MISSION}.tnt")
        texts = {
            "ota": mission_text(units, start, kingdom, side, foe),
            "tdf": "".join(f"[{name}]\n{{\n}}\n" for name in sorted({unit[0] for unit in units})),
            "txt": "A made-up battle.\n",
        }
        for kind, text in texts.items():
            (missions / f"{MISSION}.{kind}").write_text(text, encoding="ascii", newline="\r\n")
        for name, contents in (files or {}).items():
            path = root / "mod" / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(contents)
        report, found = play(game, DARIEN, MISSION, ticks, script,
                             ("--mod-dir", str(root / "mod"), *options))
    if f"{len(units)} unit placements" not in report:
        sys.exit(f"the made-up mission did not open\n{report}")
    if reports is not None:
        reports.append(report)
    for text in said:
        if text not in report:
            sys.exit(f"the report does not say \"{text}\"\n{report}")
    return found
