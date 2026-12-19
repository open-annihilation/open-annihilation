#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Click orders and the battle cursor under both settings of UseLeftClickIface.

Each run presses real pointer and key events and reads the order given, the
selection count and the cursor the battle shows. The cursor is named only when
OA_KINGDOMS_POINTER_CURSOR is 1, so the other battle checks are unchanged.
"""

import json
import os
import re
import sys
from pathlib import Path

os.environ["OA_KINGDOMS_POINTER_CURSOR"] = "1"

from battle_steps import check, click, key, secondary

RIGHT_ORDERS = {r"InterfaceOptions\UseLeftClickIface": 0}
KING = (256, 185)
GROUND = (320, 185)
SITE = (160, 185)
TOWER_BUTTON = (224, 405)
ATTACK = key(97, 4)
ARROW_DOWN = key(1073741905, 81)
CTRL = key(1073742048, 224)
SELECT_ALL = [CTRL[0]] + key(97, 4) + [CTRL[1]]
SITE_ORDER = "ORDER slot 54 MobileBuild target XYZ 33030144,4063232,199753728"
HELP_ORDER = "ORDER slot 54 HelpBuild target XYZ 32505856,4063232,199229440 target slot 131"
ENEMY_ATTACK = (
    "ORDER slot 54 Attack_Chase target XYZ 164560896,4128768,40697856 target slot 277"
)


def fixed_start():
    """Fixed starts, as the other Abnar checks choose them before Play."""
    return [None, click(121, 298), click(564, 137), click(563, 432), None]


def king_selected():
    return fixed_start() + [click(*KING), None, None]


def site_started():
    """The king raises a tower beside him. Construction has begun 80 frames on."""
    place = [click(*TOWER_BUTTON), click(*SITE)[:1], click(*SITE)]
    return king_selected() + place + [None] * 80


def shown(report):
    """Every cursor the battle reported, with the pointer position."""
    pattern = r"^Pointer cursor (\S+) at (-?\d+),(-?\d+)$"
    return [(name.casefold(), int(x), int(y))
            for name, x, y in re.findall(pattern, report, re.MULTILINE)]


def counts(report):
    return re.findall(r"^Selected local units: (\d+)\.", report, re.MULTILINE)


def run(command, name, steps, *facts, cursors=(), selections=None, absent=(), **options):
    """One battle. cursors must appear in this order among the reported ones."""
    report = check(command, name, steps, None, *facts, without=absent, **options)
    found = shown(report)
    position = 0
    for want in cursors:
        while position < len(found) and found[position] != want:
            position += 1
        if position == len(found):
            sys.exit(f"{name}: no cursor {want} in order; reported {found}\n{report}")
        position += 1
    if selections is not None and counts(report) != list(selections):
        sys.exit(f"{name}: selection counts {counts(report)}, expected {selections}\n{report}")
    return report


def ground_and_king(command):
    """Open ground and the local king, with and without a selection."""
    run(command, "left orders, nothing selected",
        fixed_start() + [click(*GROUND), click(*KING)[:1], click(*KING)],
        cursors=[("cursornormal", *GROUND), ("cursorselect", *KING)],
        selections=["1"], absent=("MOVE slot", "ORDER slot"))
    run(command, "right orders, nothing selected",
        fixed_start() + [secondary(*GROUND), click(*GROUND)],
        cursors=[("cursornormal", *GROUND)],
        selections=["0", "0"], absent=("MOVE slot", "ORDER slot"), preferences=RIGHT_ORDERS)
    # The other button clears the selection.
    run(command, "left orders, king selected",
        king_selected() + [click(*GROUND)[:1], click(*KING)[:1], secondary(*GROUND)],
        cursors=[("cursormove", *GROUND), ("cursorselect", *KING), ("cursornormal", *GROUND)],
        selections=["1", "0"], absent=("MOVE slot", "ORDER slot"))
    # The ordering button on the king himself gives him nothing: the report
    # still shows his standing order. The other button on open ground clears.
    report = run(command, "right orders, king selected",
                 king_selected() + [click(*GROUND)[:1], click(*KING)[:1], secondary(*KING),
                                    click(*GROUND)],
                 "ORDER slot 54 Standby target XYZ 0,0,0",
                 cursors=[("cursornormal", *GROUND), ("cursorselect", *KING),
                          ("cursornormal", *GROUND)],
                 selections=["1", "0"], absent=("MOVE slot",), preferences=RIGHT_ORDERS)
    if report.count("ORDER slot") != 1:
        sys.exit(f"The king took an order from the click on himself\n{report}")


def building_site(command):
    """Placement, then the king's own unfinished tower."""
    run(command, "left orders, building site",
        site_started() + [click(*SITE)[:1], click(*SITE), secondary(*SITE)],
        SITE_ORDER, HELP_ORDER,
        cursors=[("cursornormal", *TOWER_BUTTON), ("cursornormal", *SITE),
                 ("cursorrepair", *SITE), ("cursorrepair", *SITE)],
        selections=["1", "0"])
    run(command, "right orders, building site",
        site_started() + [click(*SITE)[:1], secondary(*SITE), click(*SITE)],
        SITE_ORDER, HELP_ORDER,
        cursors=[("cursornormal", *SITE), ("cursorgrn", *SITE)],
        selections=["1", "0"], preferences=RIGHT_ORDERS)
    # Attack mode: open ground takes the attack cursor, the king's own tower
    # the refusal cursor. The order goes to the ground under the tower.
    run(command, "attack mode, building site",
        site_started() + [ATTACK, click(*GROUND)[:1], click(*SITE)[:1], click(*SITE)],
        "UnitCommand Attack mode 3",
        "ORDER slot 54 Suppress target XYZ 32505856,4063232,199229440",
        cursors=[("cursorattack", *GROUND), ("cursortoofar", *SITE)])


def standing_tower(command):
    """The king's finished tower cannot move. It attacks only what its spell reaches."""
    far, near = (480, 30), (200, 190)
    # Ground across the view is within its reach; ground beside it is inside
    # its spell's minimum range.
    run(command, "standing tower, attack mode",
        site_started() + [None] * 1200 + [click(*SITE), ATTACK, click(*far)[:1], click(*near)[:1]],
        "Selected slot 131", "UnitCommand Attack mode 3",
        cursors=[("cursorselect", *SITE), ("cursorattack", *far), ("cursortoofar", *near)])


def order_mode(command):
    """Under right orders the left button gives the mode's order and the right cancels it."""
    report = run(command, "right orders, attack mode",
                 king_selected() + [ATTACK, click(*GROUND)[:1], click(*GROUND), ATTACK,
                                    secondary(*GROUND)],
                 "ORDER slot 54 Suppress target XYZ 42991616,4063232,199229440",
                 cursors=[("cursorattack", *GROUND), ("cursornormal", *GROUND)],
                 preferences=RIGHT_ORDERS)
    if report.count("Suppress") != 1:
        sys.exit(f"The right button gave the attack mode's order\n{report}")


def resting_pointer(command):
    """The cursor follows a key's order mode and a unit under a pointer that does not move."""
    report = run(command, "order mode under a resting pointer",
                 king_selected() + [click(*GROUND)[:1], ATTACK, None, None],
                 "UnitCommand Attack mode 3",
                 cursors=[("cursormove", *GROUND), ("cursorattack", *GROUND)])
    after = report.split("UnitCommand Attack mode 3", 1)[1]
    if "Pointer cursor CursorAttack at 320,185" not in after:
        sys.exit(f"The attack cursor did not follow the key\n{report}")
    report = run(command, "king walks under the pointer",
                 king_selected() + [click(*GROUND)] + [None] * 90,
                 "MOVE slot 54 Move_Ground target",
                 cursors=[("cursormove", *GROUND), ("cursorselect", *GROUND)])
    after = report.split("MOVE slot 54 Move_Ground target", 1)[1]
    if "Pointer cursor cursorselect at 320,185" not in after:
        sys.exit(f"The cursor did not follow the king under the pointer\n{report}")


def enemy(flight, command):
    """The other monarch, from the approach the attack check takes."""
    moves = json.loads(Path(flight).read_text(encoding="utf-8"))["moves"]
    del moves[3:]
    moves.append({"tick": 2000, "slot": 54, "x": 161, "z": 55, "build": "ARAAT"})
    moves.append({"tick": 4200, "slot": 54, "x": 149, "z": 47})
    # 117 right and 123 up put the view at (2064, 440): at frame 4420 the king
    # stands at (326, 277) and the enemy monarch at (447, 156).
    right, up = key(1073741903, 79), key(1073741906, 82)
    camera = {"frame": 4418, "events": right * 117 + up * 123}
    king, foe = (326, 277), (447, 150)
    battle = [*command, "--terrain", "Inner Circle", "--resolution", "640x480",
              "--match-ticks", "4500"]

    def approach(name, events, *facts, **options):
        steps = [camera] + [{"frame": 4420 + i, "events": e} for i, e in enumerate(events)]
        display = {"steps": steps, "moves": moves, "random_start_locations": False}
        return run(battle, name, [None], *facts, display=display, snapshot=True, timeout=180,
                   **options)

    approach("right orders, enemy", [click(*king), click(*foe)[:1], secondary(*foe)],
             ENEMY_ATTACK, cursors=[("cursorred", *foe)], preferences=RIGHT_ORDERS)
    approach("right orders, enemy, other button", [click(*king), click(*foe)[:1], click(*foe)],
             cursors=[("cursorred", *foe)], selections=["1", "0"], absent=("Attack_Chase",),
             preferences=RIGHT_ORDERS)
    approach("right orders, enemy, nothing selected", [click(*foe)[:1]],
             cursors=[("cursornormal", *foe)], absent=("Attack_Chase",),
             preferences=RIGHT_ORDERS)
    approach("left orders, enemy, other button", [click(*king), click(*foe)[:1], secondary(*foe)],
             cursors=[("cursorattack", *foe)], selections=["1", "0"], absent=("Attack_Chase",))
    approach("right orders, attack mode, enemy",
             [click(*king), ATTACK, click(*foe)[:1], click(*foe)],
             ENEMY_ATTACK, cursors=[("cursorattack", *foe)], preferences=RIGHT_ORDERS)


def rock(command):
    """A rock beside the king's start on Inner Circle, which he can clear."""
    stone = (296, 352)
    order = "ORDER slot 54 Reclaim target XYZ 31981568,4128768,188153856"
    opening = [ARROW_DOWN * 5, SELECT_ALL, click(*stone)[:1]]

    def battle(name, events, ticks, *facts, **options):
        steps = [{"frame": frame, "events": e} for frame, e in events if e]
        display = {"steps": steps, "random_start_locations": False}
        game = [*command, "--terrain", "Inner Circle", "--resolution", "640x480",
                "--match-ticks", str(ticks)]
        return run(game, name, [None], *facts, display=display, snapshot=True, timeout=180,
                   **options)

    # The king clears it, the rock fades out white, and the ground under the
    # pointer then takes the move cursor.
    events = list(enumerate(opening + [click(*stone)], 10))
    events.append((250, click(*stone)[:1]))
    battle("left orders, rock", events, 260, order,
           cursors=[("cursorreclamate", *stone), ("cursormove", *stone)])
    events = list(enumerate(opening + [secondary(*stone), click(*stone)], 10))
    battle("right orders, rock", events, 20, order, cursors=[("cursorgrn", *stone)],
           selections=["1", "0"], preferences=RIGHT_ORDERS)


if __name__ == "__main__":
    flight_path = sys.argv[1]
    game = sys.argv[2:]
    ground_and_king(game)
    building_site(game)
    standing_tower(game)
    order_mode(game)
    resting_pointer(game)
    enemy(flight_path, game)
    rock(game)
