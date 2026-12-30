#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A battle goes on the same while the player's view follows a unit.

An archer and a priest turn toward an enemy cage, whose place they aim at was
last shown by a view of the battle. In the original game that view is the
player's: once it leaves the cage behind, by following a unit or by a press on
the small map, the two no longer turn. Here the battle has a view of its own,
so they turn wherever the player looks.

Each battle below is played by the same presses, apart from those that move the
view. The expected values digest the original game's own trace of the battle
whose player looks at the start throughout.

- swordsman: he is chosen, and then followed until the cage is out of view, or
  the small map shows another place.
- priest: she is chosen, and then followed with the cage in view. There the
  original's battle does not change either.
"""

from concurrent.futures import ThreadPoolExecutor
import sys

from battle_steps import click, key, secondary
from check_native_command_orders import CASTLES, FAR_ZOMBIE, REST
from staged_battle import play_staged

UNITS = (
    ("ARASWORD", 20, 224, 1, 180), ("ARAARCH", 23, 224, 1, 180), ("ARAKNIGH", 26, 224, 1, 180),
    ("ARABUILD", 29, 224, 1, 180), ("ARAPRIES", 32, 224, 1, 180), ("ARAAT", 20, 234, 1, 180, 40),
    ("TARCAGE", 37, 235, 2, 270), FAR_ZOMBIE,
)
TICKS = 400
CHOOSE_AFTER, LOOK_AFTER = 40, 60
FOLLOW, LOOK_AWAY = key(ord("t"), 23), secondary(519, 73)
SWORDSMAN, PRIEST = "3a4168fd1d43b9ae", "e3a02af97b5a98d1"

# Where the unit to choose stands, the presses that move the view, what the report says of
# them and the digest.
BATTLES = {
    "swordsman": ((128, 52), [], (), SWORDSMAN),
    "swordsman followed": ((128, 52), FOLLOW, ("Tracking slot ", "Followed view to 64,3269 "), SWORDSMAN),
    "swordsman, small map pressed": ((128, 52), LOOK_AWAY, ("Radar view at ",), SWORDSMAN),
    "priest": ((320, 52), [], (), PRIEST),
    "priest followed": ((320, 52), FOLLOW, ("Tracking slot ", "Followed view to "), PRIEST),
}


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_followed_view.py OA-TOOL GAME")
    tool, game = sys.argv[1:]
    terrain, start, kingdom, side, foe = CASTLES

    def digest(battle):
        place, look, said, _expected = battle
        script = {
            "play_past_end": True,
            "battle": [{"tick": tick + 1, "events": [*events, REST]}
                       for tick, events in ((CHOOSE_AFTER, click(*place)), (LOOK_AFTER, look))],
        }
        return play_staged(tool, game, terrain, UNITS, start, kingdom, side, foe, TICKS, script, said)

    with ThreadPoolExecutor(len(BATTLES)) as pool:
        found = dict(zip(BATTLES, pool.map(digest, BATTLES.values())))
    wrong = [f"{name}: digest {found[name]}, the original's is {battle[-1]}"
             for name, battle in BATTLES.items() if found[name] != battle[-1]]
    if wrong:
        sys.exit("\n".join(wrong))
    print(f"{'; '.join(BATTLES)}: every tick as recorded")


if __name__ == "__main__":
    main()
