#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Total Annihilation's copy plays with its expansions however the player came to it."""

import contextlib
import json
import os
from pathlib import Path
import re
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import check_native_automation as automation
import check_native_automation_settings as library
from check_native_switch import (SETUP_COPY_KEYS, driven_run, fresh_home, in_order, small_kingdoms,
                                 tap)

BASE = '"open-annihilation.base-game"'
EXPANSIONS = '"open-annihilation.expansions.totala"'
LAST = '"open-annihilation.last-game"'
OFF = "oa.library.active.expansion.core-contingency"
# What the 3.1c installation holds with every expansion, and its base game alone.
WHOLE = dict(campaign=True, maps=96, units=278, music=True)
BARE = dict(campaign=False, maps=37, units=189, music=False)

TAB, PRESS = tap("key", "tab"), tap("key", "accept")
# The language step opens on the language in use, and Return goes on with it.
LANGUAGE = PRESS
# From a game's tick: tick it, its second way, then Locate another.
COPY_FROM = PRESS + TAB * 2 + PRESS + TAB * 2 + PRESS
# From Total Annihilation's tick, with its place found, to Kingdoms' tick.
TO_KINGDOMS = TAB * 6
# With both places found, from the first tick to Copy the games, then Continue after each copy.
COPY_BOTH = TAB * 14 + PRESS * 3
# Install's steps have no tick, and the first Tab only shows the focus: the second way,
# Locate another, Copy the game, Continue.
INSTALL = TAB * 2 + PRESS + TAB * 2 + PRESS + TAB * 3 + PRESS + PRESS
# Kingdoms' Library button, then the button of Total Annihilation's row.
CHOOSE_TOTALA = [dict(frame=2, events=tap("touch", "accept", (544, 36))),
                 dict(frame=3, events=tap("touch", "accept", (505, 150)))]
PLAY_TOTALA = CHOOSE_TOTALA + [dict(frame=4, events=tap("key", "right") + PRESS)]


def control(client, name):
    """A control of the screen shown, once it is there."""
    deadline = time.monotonic() + 30
    while True:
        try:
            return automation.find_control(client, name)
        except automation.AutomationFailure:
            if time.monotonic() > deadline:
                raise
            time.sleep(0.05)


def press(client, name, screen, follows):
    """Press a control, and wait for the screen that follows."""
    control(client, name)
    automation.click_control(client, name, screen)
    automation.wait_screen(client, follows)


def played(client, lines):
    """What the player finds: New Campaign, Select Map's maps, a battle's units, and music."""
    press(client, "SINGLE", "main_menu", "single_player")
    campaign = control(client, "NewCamp")["enabled"]
    press(client, "Skirmish", "single_player", "skirmish")
    press(client, "SelectMap", "skirmish", "map_selection")
    maps = control(client, "MAPNAMES")["items"]
    press(client, "PREVMENU", "map_selection", "skirmish")
    press(client, "Start", "skirmish", "match")
    log = "".join(lines)
    units = re.search(r"with (\d+) unit runtimes", log)
    return dict(campaign=campaign, maps=len(maps), units=int(units[1]) if units else None,
                music=not re.search(r"^music(:| device unavailable)", log, re.MULTILINE))


def expect(what, found, wanted):
    """The player found what was wanted. A run that differs is stopped with its output shown."""
    print(f"{what}: {found}", flush=True)
    if found != wanted:
        raise automation.AutomationFailure(f"wanted {wanted}")


def stored(prefs):
    """The preferences' lines that choose the game's content."""
    return [line for line in prefs.read_text(encoding="utf-8").splitlines()
            if line.startswith((BASE, EXPANSIONS))]


def rewrite(prefs, last, *lines):
    """The same profile, with another game played last and another choice of content."""
    kept = [line for line in prefs.read_text(encoding="utf-8").splitlines()
            if not line.startswith((LAST, BASE, EXPANSIONS))]
    prefs.write_text("\n".join([*kept, f'{LAST} "{last}"', *lines, ""]), encoding="utf-8")


@contextlib.contextmanager
def started(game, home, script, what):
    """A run of the game a player starts, whose script presses the setup, the picker and Kingdoms.

    It is not muted: only a game that would play music says that it found none.
    """
    root, env, prefs = home
    # The endpoint of the run before is not this one's.
    (root / "automation.json").unlink(missing_ok=True)
    file = root / "input.json"
    file.write_text(json.dumps(script), encoding="utf-8")
    command = [game, "--skip-intro", "--resolution", "640x480", "--preferences-file", str(prefs),
               "--user-folder", str(root / "player"), "--input-events", str(file)]
    with driven_run(command, root, env, what) as (client, lines):
        yield client, lines


@contextlib.contextmanager
def new_player():
    """A home that has never seen either game."""
    with tempfile.TemporaryDirectory(dir=os.getcwd()) as home:
        root, env, prefs = fresh_home(home)
        for key in ("OA_GAME_DIR", "OA_KINGDOMS_GAME_DIR"):
            env.pop(key, None)
        yield root, env, prefs


def alone(game):
    """Copied alone in the first setup, then played from Kingdoms' Library, and switched off there."""
    with new_player() as home:
        _, env, prefs = home
        setup = dict(events=LANGUAGE + COPY_FROM + SETUP_COPY_KEYS, locate=[os.environ["OA_GAME_DIR"]])
        with started(game, home, dict(setup=setup), "Copied alone") as (client, lines):
            expect("Copied alone", played(client, lines), WHOLE)

        # Kingdoms comes afterwards. This is also the profile an earlier version left behind.
        env["OA_KINGDOMS_GAME_DIR"] = os.environ["OA_KINGDOMS_GAME_DIR"]
        rewrite(prefs, "kingdoms")
        with started(game, home, dict(steps=PLAY_TOTALA), "Played from Kingdoms") as (client, lines):
            expect("Played from Kingdoms", played(client, lines), WHOLE)
        if stored(prefs):
            sys.exit(f"Playing the game stored a choice of content: {stored(prefs)}")

        # The Library switches Core Contingency off, and the switch of game keeps it off.
        with started(game, home, {}, "Switched off") as (client, lines):
            library.click(client, "oa.button")
            library.wait_control(client, "oa.library.tab.active")
            library.click(client, "oa.library.tab.active")
            library.wait_control(client, OFF)
            library.click(client, OFF)
            library.wait_control(client, OFF, lambda pill: not pill.get("checked"))
            library.click(client, "oa.library.close")
            deadline = time.monotonic() + 30
            while not stored(prefs) and time.monotonic() < deadline:
                time.sleep(0.05)
        choice = stored(prefs)
        if len(choice) != 2 or "core-contingency" in choice[1] or "campaign" not in choice[1]:
            sys.exit(f"The Library stored {choice}")
        with started(game, home, {}, "Switched off, then started") as (client, lines):
            fewer = played(client, lines)
        if fewer["units"] >= WHOLE["units"] or not fewer["campaign"] or not fewer["music"]:
            sys.exit(f"Without Core Contingency the game has {fewer}")
        rewrite(prefs, "kingdoms", *choice)
        with started(game, home, dict(steps=PLAY_TOTALA), "Switched off, from Kingdoms") as (client, lines):
            expect("Switched off, from Kingdoms", played(client, lines), fewer)
        if stored(prefs) != choice:
            sys.exit(f"The choice {choice} became {stored(prefs)}")

        # Every expansion is off, and the demo is the base game: the full game is asked for.
        rewrite(prefs, "kingdoms", BASE + ' "totala-demo"', EXPANSIONS + ' ""')
        with started(game, home, dict(steps=PLAY_TOTALA), "All switched off") as (client, lines):
            expect("All switched off", played(client, lines), BARE)
        if stored(prefs) != [BASE + ' "totala"', EXPANSIONS + ' ""']:
            sys.exit(f"The full game left the choice {stored(prefs)}")


def both(game):
    """Both games are copied in the first setup, and the picker starts Total Annihilation."""
    with new_player() as home:
        root, _, prefs = home
        setup = dict(events=LANGUAGE + COPY_FROM + TO_KINGDOMS + COPY_FROM + COPY_BOTH,
                     locate=[os.environ["OA_GAME_DIR"], str(small_kingdoms(root))])
        with started(game, home, dict(setup=setup, choose=PRESS), "Copied with Kingdoms") as (client, lines):
            expect("Copied with Kingdoms", played(client, lines), WHOLE)
        in_order("".join(lines), ["OA setup part music: All files match",
                                  "OA setup copied Total Annihilation Kingdoms: All files match",
                                  "oa_choose_game totala-play"], "Copied with Kingdoms")
        rewrite(prefs, "kingdoms")
        with started(game, home, dict(steps=PLAY_TOTALA), "Kingdoms' copy first") as (client, lines):
            expect("Played from Kingdoms' copy", played(client, lines), WHOLE)


def added(game):
    """Kingdoms is there first, and its Library copies Total Annihilation."""
    with new_player() as home:
        _, env, prefs = home
        env["OA_KINGDOMS_GAME_DIR"] = os.environ["OA_KINGDOMS_GAME_DIR"]
        rewrite(prefs, "kingdoms")
        script = dict(setup=dict(events=INSTALL, locate=[os.environ["OA_GAME_DIR"]]), steps=CHOOSE_TOTALA)
        with started(game, home, script, "Added from the Library") as (client, lines):
            expect("Added from the Library", played(client, lines), WHOLE)
        in_order("".join(lines), ["OA setup game 1 of 2", "OA setup part campaign: All files match"],
                 "Added from the Library")
        with started(game, home, {}, "Started again") as (client, lines):
            expect("Started again", played(client, lines), WHOLE)


def main():
    """Take one way of getting the game, named after the program."""
    dict(alone=alone, both=both, added=added)[sys.argv[2]](sys.argv[1])
    return 0


if __name__ == "__main__":
    sys.exit(main())
