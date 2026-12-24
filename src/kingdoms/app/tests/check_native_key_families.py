#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Press one installed key from each remaining family through the battle input.

With --escape, press Escape with an order armed, with a unit selected and with
nothing left to take back, without a window and in one.
"""

import re
import sys

from battle_steps import check, click, key, without_seed
from check_native_skirmish import fixed_start


def held(modifier, pressed):
    """Hold a modifier around one key press."""
    return [modifier[0]] + pressed + [modifier[1]]


def escape(command):
    """Escape takes back the order, then the selection, then opens and closes the menu.

    Every press is held for three repeats, which must do nothing: an order
    cancelled by a held key would otherwise take the selection with it, and the
    menu would close as it opened.
    """
    down, up = key(27, 41)
    press = [[down], [down], [down, down], [up], None]
    king = fixed_start() + [click(256, 185), None, None]
    arm = [key(109, 16), None]  # 'm' is UnitCommand Move
    scorecard = [key(1073741885, 61), None]
    taken_back = king + arm + press + press
    full = taken_back + press + press + scorecard
    facts = ["UnitCommand Move mode ", "Escape cancelled the order at tick ",
             ", selected local units: 1.", "Escape cleared the selection at tick "]
    setting = "open-annihilation.escape-opens-menu"
    closed = "F2Menu closed at tick "

    def count(report, **expected):
        for fact, times in (("Escape cancelled", 1), ("Escape cleared", 1),
                            ("F2Menu at ", expected["menus"]), (closed, expected["menus"])):
            if report.count(fact) != times:
                sys.exit(f"{fact!r} came {report.count(fact)} times, not {times}\n{report}")

    window = [word for word in without_seed(command) if word != "--headless-check"]
    for name, run in (("without a window", command), ("in a window", window)):
        # The battle plays on after the menu closed: the scorecard key answers
        # and no screen but the battle's own is shown.
        on = check(run, f"Escape {name}", full, None, snapshot=True, preferences={setting: 1},
                   ordered=[*facts, "F2Menu at ", closed, "Scorecard on at tick "],
                   without=("OA screen mainmenu1",))
        count(on, menus=1)
        off = check(run, f"Escape {name}, setting off", full, None, snapshot=True,
                    preferences={setting: 0}, ordered=[*facts, "Scorecard on at tick "],
                    without=("OA screen mainmenu1", "F2Menu "))
        count(off, menus=0)

    # The pictures: the menu is drawn over the battle while it is open, and the
    # battle that goes on is the one that was never paused.
    pictures = []
    for name, steps in (("open", taken_back + press), ("closed", taken_back + press + [[down], [up]]),
                        ("never opened", taken_back + [None, None])):
        check(command, f"menu {name}", steps, None, preferences={setting: 1}, snapshot=True,
              pictures=pictures)
    opened, closed_again, unpaused = pictures
    if opened == closed_again:
        sys.exit("The menu's picture is the battle's after Escape closed the menu")
    if closed_again != unpaused:
        differ = sum(a != b for a, b in zip(closed_again, unpaused))
        sys.exit(f"The battle came back with {differ} bytes of its picture changed")


def main(command):
    """Speed, scorecard, next unit, last report and developer keys, the leader board, then self-destruct."""
    start = fixed_start()
    ctrl = key(1073742048, 224)
    faster = key(61, 46)       # '=' is IncreaseSpeed
    slower = key(45, 45)       # '-' is DecreaseSpeed
    scorecard = key(1073741885, 61)   # F4 is NetScorecard
    next_unit = key(110, 17)   # 'n' is MoveToNextUnit
    report = key(1073741884, 60)      # F3 is MoveToLastReport
    debug = key(1073741891, 67)       # F10 is DebugCycleMode
    copy = held(ctrl, key(99, 6))     # Ctrl+C is CopyUnitToClipboard

    # The headless clock runs only at normal speed, so both speed keys go in one frame.
    keys = start + [faster + slower, None, scorecard, None, next_unit, None, report, None,
                    debug, copy, None]
    pressed = check(command, "key families", keys, None, "Scorecard on at tick ")
    speeds = [int(value) for value in re.findall(r"^Game speed (\d+) at tick", pressed, re.MULTILINE)]
    if len(speeds) != 2 or speeds[1] != speeds[0] - 1 or not 1 <= speeds[0] <= 20:
        sys.exit(f"The speed keys did not raise then lower the speed {speeds}\n{pressed}")
    king = re.search(r"^LIVE slot (\d+) ARAKING ", pressed, re.MULTILINE)
    if not king or f"Next unit slot {king[1]} at tick " not in pressed:
        sys.exit(f"The next-unit key did not move to the commander\n{pressed}")
    # No report names a unit yet, so the last-report key leaves the view alone.
    # The developer keys are refused outside developer mode and change nothing.
    for absent in ("Report unit slot ", "Selected slot ", "Scorecard off"):
        if absent in pressed:
            sys.exit(f"Unexpected {absent!r} after the report and developer keys\n{pressed}")

    # F4 shows the leader board over the battle, 128 pixels in from the right
    # of the 640-pixel display: both seats by name with their kills, losses and
    # score. F2 is the installed briefing key; a skirmish has no briefing, and
    # no diplomacy either.
    briefing = key(1073741883, 59)
    diplomacy = key(100, 7)  # D is DiplomacyMenu; only a network game has diplomacy
    check(command, "scorecard", start + [scorecard, None, briefing, None, diplomacy, None], None,
          "Scorecard on at tick ", "Leader board at 250,0: [Player 0 0 0] [AI Ruffus 0 0 0]",
          region=(250, 0, 262, 177,
                  "2433c463414260378b38c175e241fe1dc166c9fb2372b0b9c5e9f2a55e8c5907"), without=("Briefing at tick ", "Diplomacy opened"))

    # Ctrl+D starts the commander's countdown; losing him ends the battle.
    destruct = start + [click(256, 185), None, held(ctrl, key(100, 7))] + [None] * 400
    ended = check(command, "self-destruct", destruct, None, "Selected slot ",
                  "SelfDestruct for 1 selected at tick ", timeout=120)
    ordered = re.search(r"^SelfDestruct for 1 selected at tick (\d+)\.", ended, re.MULTILINE)
    lost = re.search(r"^Defeat at tick (\d+)\.", ended, re.MULTILINE)
    if not lost or int(lost[1]) <= int(ordered[1]):
        sys.exit(f"The commander did not self-destruct after the countdown\n{ended}")


if __name__ == "__main__":
    if sys.argv[1] == "--escape":
        escape(sys.argv[2:])
    else:
        main(sys.argv[1:])
