#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Read the expansions on the Kingdoms Library's Active tab, with and without The Iron Plague.

The game runs with the arguments after --. With the installed game the tab has
one pill, which names the expansion, is on and does not turn off when pressed.
The base game's tile has no Change…, which Kingdoms could not answer.
Without the expansion's archives, in a folder of links to the others, it has no
pill and says that none is installed. A game without the expansion to begin
with is checked only the second way.
"""
import os
import sys
import tempfile
from pathlib import Path

from check_native_lan_captures import linked_game
from check_native_overlay import BOOKS, Window, play

WINDOW = Window("1280x960", (1280, 960), 100, interface="100")
PILL = "library.active.expansion.iron-plague"
CHANGE_BASE = "library.active.change"
CHANGE_KEYS = "library.active.keys.change"
HEADING = "Dialog value library.active.expansions EXPANSIONS"
ALWAYS_ON = "Dialog line Installed with the game, and always on."
NONE = "Dialog line No expansion is installed."
SWITCHED = "when the Library closes."


def is_expansion(name):
    """Whether a file of the game's folder is one of The Iron Plague's archives."""
    return name.lower().startswith("ip") and name.lower().endswith(".hpi")


def active_tab(command, name):
    """Close the notices over the main menu and open the Active tab.

    Returns what it showed, and a function that presses one more control.
    """
    steps = []
    shown = play(command, None, WINDOW, name, steps)
    # The game names a screen when it changes. Before a press only an open
    # notice has written its controls.
    while shown.screens[-1] != "mainmenu1" if shown.screens else shown.dialogs:
        answers = [control for control in shown.controls if control.endswith(".ok")]
        if len(steps) == 3 or not answers:
            shown.fail("a notice stays over the main menu")
        steps.append(shown.press(answers[-1]))
        shown = play(command, None, WINDOW, name, steps)
    steps.append(BOOKS)

    def press(control):
        nonlocal shown
        steps.append(shown.press(control))
        shown = play(command, None, WINDOW, name, steps)
        return shown

    shown = play(command, None, WINDOW, name, steps)
    return press("library.tab.active"), press


def require(shown, *lines):
    """Every line is one the game printed, whole, and only the keys can be changed."""
    if CHANGE_KEYS not in shown.controls or CHANGE_BASE in shown.controls:
        shown.fail("the tab offers Change… on the base game, or not on the keys")
    printed = shown.report.splitlines()
    for line in lines:
        if line not in printed:
            shown.fail(f"no line {line!r}")


def main(command):
    """Check the installed game, then the same game without the expansion."""
    installed = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    if any(is_expansion(item.name) for item in installed.iterdir()):
        shown, press = active_tab(command, "with The Iron Plague")
        with_it = (f"Dialog value {PILL} Iron Plague", f"{HEADING} · 1 OF 1 ON", ALWAYS_ON)
        require(shown, *with_it)
        pressed = press(PILL)
        require(pressed, *with_it)
        if SWITCHED in pressed.report or f"{HEADING} · 0 OF 1 ON" in pressed.report:
            pressed.fail("a press turned the expansion off")
    with tempfile.TemporaryDirectory(prefix="oa-no-expansion-") as folder:
        archives = [item.name.lower() for item in installed.iterdir() if is_expansion(item.name)]
        without = linked_game(Path(folder) / "game", without=archives)
        os.environ["OA_KINGDOMS_GAME_DIR"] = str(without)
        shown, _ = active_tab(command, "without The Iron Plague")
        require(shown, HEADING, NONE)
        if PILL in shown.report:
            shown.fail("the tab names an expansion that is not installed")


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:])
