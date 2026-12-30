#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Orders given by a command's key leave the battle as the original game recorded it.

Stop, opening and closing a gate, and a cloak are orders to the chosen units
at once, without a place to go to. Each takes one draw from the battle's own
chance to pick the unit that answers. A draw that is lost changes every later
one. The expected values digest the original game's own trace of the same
made-up battles, played by the same presses at the same ticks.

- gate: a gate is opened after tick 100 and closed after tick 240.
- cloak: a hero cloaks after tick 42 and then walks.
- stop: three units walk along a route, patrol and are stopped after tick 320
  beside an enemy tower. Without the draw they walk elsewhere from tick 322.
"""

from concurrent.futures import ThreadPoolExecutor
import sys

from battle_steps import click, key
from staged_battle import play_staged

CASTLES = ("maps/two castles.tnt", (28, 228), "aramon", "aramon", "taros")
PIT = ("maps/kaf's pit.tnt", (30, 118), "taros", "taros", "aramon")
FAR_ZOMBIE = ("TARZOM", 378, 6, 2, 0)
CONTROL, SHIFT = (1073742048, 224), (1073742049, 225)


def letter(name):
    """Presses the key of a letter."""
    return key(ord(name), 4 + ord(name) - ord("a"))


def held(code, events):
    """The events with a key held down over them."""
    down, up = key(*code)
    return [down, *events, up]


def drag(left, top, right, bottom, steps=12):
    """Draws a box with the pointer."""
    move, press, release = click(left, top)
    path = [{"kind": "pointer_move", "x": left + (right - left) * step // steps,
             "y": top + (bottom - top) * step // steps} for step in range(1, steps + 1)]
    return [move, press, *path, release]


# The battle, its units, the ticks played, the units' orders, the presses after a tick and the digest.
BATTLES = {
    "gate": (CASTLES, (("ARANGATE", 28, 228, 1, 180), ("ARASWORD", 28, 233, 1, 180), FAR_ZOMBIE), 400, [], [
        (60, click(256, 116)),
        (100, letter("o")),
        (240, letter("o")),
    ], "15eadabca3aa05a1"),
    "cloak": (CASTLES, (("NPCHEKET", 28, 228, 1, 90), FAR_ZOMBIE), 400,
              [dict(tick=200, slot=162, x=32, z=232)], [
                  (40, held(CONTROL, letter("a"))),
                  (42, letter("k")),
              ], "4c6940d9fdf68cdc"),
    "stop": (PIT, (
        ("TARZOM", 22, 114, 1, 180), ("TARARCH", 25, 114, 1, 180), ("TARBLACK", 28, 114, 1, 180),
        ("TARTB", 31, 114, 1, 180), ("TARLICH", 34, 114, 1, 180), ("TARCAGE", 22, 124, 1, 180, 40),
        ("ARAAT", 39, 125, 2, 270), ("TARZOM", 314, 314, 2, 0),
    ), 410, [], [
        (40, drag(102, 2, 250, 61)),
        (60, held(SHIFT, click(200, 200) + click(330, 340) + click(200, 380))),
        (240, letter("p") + click(120, 300)),
        (320, letter("s")),
        (340, letter("g") + click(320, 35)),
    ], "3e4653e5f04459dc"),
}

# Between presses the pointer rests on the bar under the field.
REST = {"kind": "pointer_move", "x": 120, "y": 470}


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_command_orders.py OA-TOOL GAME")
    tool, game = sys.argv[1:]

    def digest(battle):
        (terrain, start, kingdom, side, foe), units, ticks, moves, presses, _expected = battle
        script = {
            "play_past_end": True,
            "moves": moves,
            "battle": [{"tick": tick + 1, "events": [*events, REST]} for tick, events in presses],
        }
        return play_staged(tool, game, terrain, units, start, kingdom, side, foe, ticks, script)

    with ThreadPoolExecutor(len(BATTLES)) as pool:
        found = dict(zip(BATTLES, pool.map(digest, BATTLES.values())))
    wrong = [f"{name}: digest {found[name]}, the original's is {battle[-1]}"
             for name, battle in BATTLES.items() if found[name] != battle[-1]]
    if wrong:
        sys.exit("\n".join(wrong))
    print(f"{', '.join(BATTLES)}: every tick as recorded")


if __name__ == "__main__":
    main()
