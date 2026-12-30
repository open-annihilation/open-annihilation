#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check a launch file the system opens in the game, end to end.

The game is opened with each file as the system opens one, a drop of the file
on the game (--check-opened-launch), so that no file association of this
machine is used or changed. Each game runs as a program of its own on the
dummy SDL drivers, over 127.0.0.1, at a DirectPlay port of the check's own
(--dplay-port), so the check runs beside anything else on this machine:

- an .oalaunch host file, in a folder whose name has a space, opened as the
  game starts, before its window opens, is the start's launch, as -c makes it: the battle room opens on the file's map and rules
  and seats the player and two computer players as the file says, and the main
  menu is never left for it;
- the same launch in a temporary .txt file, as macOS's `open -f` hands one
  over, opened once the main menu has settled, goes from the main menu to the
  same battle room;
- a file whose metal is above the slider, opened at the main menu, is not
  opened: the log names the field, and no battle room opens.

The lines are read from the game's log (--log-dir), which is where those
lines are kept.
"""
from pathlib import Path
import tempfile
import time

import native_check
from native_offline import Failure
from native_room import free_port, LoggedGame

# Seconds a refused file is given to open a battle room it must not open.
REFUSED_GRACE = 5
ROOM_LINE = 'multiplayer: in the battle room of "Example game" as Commander'
MAP_LINE = "multiplayer: battle room map: Acid Foursome"
RULES_LINE = ("multiplayer: battle room rules: commander ends, metal 1000, energy 1000, "
              "units 250, los true, mapping mapped, starts random, cheats off, watchers on, "
              "player limit 4")
SEATS_LINE = ("multiplayer: battle room seats: Commander core team 1 colour 2, "
              "AI:Commander arm team 2 colour 5 hard, AI:Commander core team 1 colour 1 easy")
AT_START_LINE = "a launch file opened with the game is this start's launch: "
AT_MENU_LINE = "multiplayer: a launch file opened at the main menu goes to its battle room: "
MENU_CHECK_LINE = "opened-launch check: the main menu shows; the file is opened in the game"
NOT_OPENED_LINE = "multiplayer: launch file not opened: "

YAML = """oalaunch: 1
game:
  role: host
  name: Example game
  password: secret
  player-limit: 4
  launcher-name: Ladder
player:
  name: Commander
  side: core
  team: 1
  colour: 2
map: "Acid Foursome"
rules:
  commander-death: ends
  metal: 1000
  energy: 1000
  unit-limit: 250
  line-of-sight: true
  mapping: mapped
  start-positions: random
  cheats: off
  watchers: on
  time-limit: 0
  lock-options: false
computer-players:
  - side: arm
    team: 2
    colour: 5
    difficulty: hard
  - side: core
    team: 1
    difficulty: easy
"""

BAD_YAML = """oalaunch: 1
game:
  role: host
  name: Example game
map: "Acid Foursome"
rules:
  metal: 250000
"""


def opened(native, game_dir, workdir, name, when, path):
    """Starts a game that opens a file, at its start or at the main menu."""
    return LoggedGame(native, game_dir, workdir, name, [
        "--dplay-port", str(free_port()), "--check-opened-launch", when, str(path)])


def battle_room(native, game_dir, workdir, name, when, path, opened_line):
    """Opens a launch file in the game and waits for its battle room in the log."""
    game = opened(native, game_dir, workdir, name, when, path)
    try:
        game.wait_in_log(opened_line + str(path))
        for line in (ROOM_LINE, MAP_LINE, RULES_LINE, SEATS_LINE):
            game.wait_in_log(line)
    finally:
        game.stop()
    text = game.log_text() + game.output()
    if "secret" in text:
        raise Failure(f"{name} printed the password")
    if when == "start" and (MENU_CHECK_LINE in text or AT_MENU_LINE in text):
        raise Failure(f"{name}: the launch opened at start waited for the main menu")
    if when == "menu" and text.find(MENU_CHECK_LINE) > text.find(AT_MENU_LINE):
        raise Failure(f"{name}: the battle room opened before the main menu showed")
    print(f"{name}: {opened_line}{path.name}")
    for line in (ROOM_LINE, MAP_LINE, RULES_LINE, SEATS_LINE):
        print(f"{name}: {line}")


def refused(native, game_dir, workdir, path):
    """A file the battle room cannot use, opened at the main menu, opens nothing."""
    game = opened(native, game_dir, workdir, "refused", "menu", path)
    try:
        expected = f"{NOT_OPENED_LINE}{path}: rules.metal: 250000 is above 10000"
        game.wait_in_log(expected)
        time.sleep(REFUSED_GRACE)
    finally:
        game.stop()
    text = game.log_text() + game.output()
    if ROOM_LINE in text or "multiplayer: in the battle room" in text:
        raise Failure("refused: a battle room opened for a file that was not opened")
    print(f"refused: {NOT_OPENED_LINE}{path.name}: rules.metal: 250000 is above 10000")


def check(native, game_dir, workdir):
    """Runs each case; raises Failure when one differs."""
    # A file the system opens is handed over whole, a space in its path included.
    downloads = workdir / "Downloads folder"
    downloads.mkdir()
    host = downloads / "host now.oalaunch"
    host.write_text(YAML, encoding="utf-8")
    # `open -f` writes what it is piped into a temporary file with a .txt name.
    piped = workdir / "5E1F0A2C.txt"
    piped.write_text(YAML, encoding="utf-8")
    bad = workdir / "bad.oalaunch"
    bad.write_text(BAD_YAML, encoding="utf-8")
    battle_room(native, game_dir, workdir, "opened-at-start", "start", host, AT_START_LINE)
    battle_room(native, game_dir, workdir, "opened-at-menu", "menu", piped, AT_MENU_LINE)
    refused(native, game_dir, workdir, bad)


def main():
    args = native_check.arguments(__doc__)
    with tempfile.TemporaryDirectory(prefix="native-opened-launch-", dir=args.scratch_root) as scratch:
        check(args.native, args.game_dir, Path(scratch))


if __name__ == "__main__":
    native_check.run(main, "opened launch check")
