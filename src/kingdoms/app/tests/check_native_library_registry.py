#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Find, install, update and remove a registry's packages in Kingdoms' Library.

A registry on this machine lists one graphics pack for Kingdoms and one for
Total Annihilation (tools/native_pack_registry.py). Every run has a window on
the dummy display and is driven by input events alone, pressed where the game
says its controls are.

The refresh icon fetches the list. Graphics then shows Kingdoms' pack, and no
run ever names the other. GET downloads and installs it. Settings turns it
off, the registry lists a second release, and UPDATE installs that: Settings
shows the new version, still off. UNINSTALL asks and removes the folder, and
the pack is offered again.

The registry also lists a mutator and a brain. GET installs both, a battle
room offers them, and the match plays them. No run names a user folder, so
Kingdoms' saves are in another folder than its packages.
"""

import argparse
from pathlib import Path
import sys
import tempfile

from check_native_display import BOOKS, GRAPHICS, Player
from check_native_overlay import GEAR, OK
from check_native_pickers import (
    BRAIN_BUTTON, MATCH, MUTATORS, MUTATORS_BUTTON, PLAY, PLAY_THE_MACHINE, install)
from check_native_settings import KEY, ROW, TO_THE_END

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_pack_registry as packs

PACK, NAME = packs.PACKS["kingdoms"]
OTHER = packs.PACKS["totala"]
REFRESH = "library.refresh"
TAB = "library.tab.graphics"
LISTED = f"library.row.{packs.REGISTRY}.{PACK}"
GET = "library.action.get"
UPDATE = "library.action.update"
UNINSTALL = "library.action.uninstall"
MUTATOR, BRAIN = "keep-range", "ridge-walker"
MUTATOR_TITLE, MUTATOR_RANGE = MUTATORS[MUTATOR]


class Shelf:
    """One player, whose Library and Settings the check works."""

    def __init__(self, game, folder, keep):
        self.player = Player(game, folder, keep, "library registry")
        # The player's folder is beside the preferences, as with no folder
        # named; Kingdoms keeps its saves in another one.
        self.user = self.player.home / "Open Annihilation"
        self.user.mkdir()

    def walk(self, what, opening, *controls):
        """Presses controls one after another from the main menu, and returns what showed last.

        Each run begins at the main menu again, so only the last press may
        change what the player has.
        """
        steps = [opening, None]
        shown = self.play(what, steps)
        for control in controls:
            steps += [shown.press(control) if isinstance(control, str) else control, None]
            shown = self.play(what, steps)
        return shown

    def play(self, what, steps):
        """Plays the steps and leaves two frames for what the last one began."""
        shown = self.player.play(what, [*steps, None, None])
        for word in OTHER:
            if word in shown.report:
                shown.fail(f"the other game's pack is named: {word}")
        shown.last = shown.report.rsplit("Dialog oa_", 1)[-1]
        return shown

    def library(self, what, *controls):
        """Opens the Library at Graphics with the registry's list fresh, and presses controls."""
        return self.walk(what, BOOKS, REFRESH, TAB, *controls)

    def settings(self, what, *controls):
        """Opens Settings at the graphics packs, and presses controls."""
        return self.walk(what, GEAR, GRAPHICS, TO_THE_END, *controls)


def require(shown, held, what):
    """Ends the check with a run's report unless something held."""
    if not held:
        shown.fail(what)


def offers(shown, control):
    """Tells whether the last picture of the dialog has a control."""
    return f"Dialog control {control} " in f"Dialog oa_{shown.last}"


def room_packages(folder):
    """Writes the mutator and the brain of the battle rooms' check for the registry to pack."""
    install(folder, brain=True)
    levels = [{"id": "patrol", "name": "Patrol", "difficulty": "easy"},
              {"id": "second", "name": "Second", "difficulty": "hard"}]
    listed = {"supportedGames": ["kingdoms"], "works_with": ["*"]}
    return (
        (folder / "Mutators" / MUTATOR, "oamut", MUTATOR_TITLE, {**listed, "layers": ["units"]}),
        (folder / "Brains" / BRAIN, "oabrain", "Ridge Walker", {**listed, "levels": levels}),
    )


def check_room(shelf):
    """Gets the mutator and the brain, then chooses and plays both in a battle room."""
    for kind, package in (("mutators", MUTATOR), ("brains", BRAIN)):
        got = shelf.walk(f"got {package}", BOOKS, REFRESH, f"library.tab.{kind}",
                         f"library.row.{packs.REGISTRY}.{package}", GET)
        require(got, (shelf.user / kind.capitalize() / package).is_dir(),
                f"GET did not install {package}")
    played = shelf.walk(
        "played", PLAY_THE_MACHINE, MUTATORS_BUTTON, f"mutators.row.{MUTATOR}.switch.on",
        "mutators.use", BRAIN_BUTTON, f"brains.row.{BRAIN}", "brains.use", PLAY)
    require(played, f"brain match: seat 2 {BRAIN} 1.0 level patrol" in played.report,
            "the match does not play the brain")
    found = MATCH.findall(played.report)
    require(played, len(found) == 1 and int(found[0][0]) == MUTATOR_RANGE and MUTATOR in found[0][1],
            f"the match played {found}, not {MUTATOR}")


def check(game, tool, folder, keep):
    """Takes one player through the packages' life."""
    work = Path(folder) / "registry"
    work.mkdir()
    shelf = Shelf(game, Path(folder) / "player", keep)
    registry = packs.PackRegistry(tool, work, room_packages(Path(folder) / "source"))
    try:
        registry.add_to(shelf.user)
        found = shelf.library("found")
        require(found, offers(found, LISTED), f"{NAME} is not listed under Graphics")
        require(found, "Dialog value library.tab.graphics Graphics (1)" in found.last,
                "Graphics does not count one pack")

        got = shelf.library("got", LISTED, GET)
        require(got, packs.installed_version(shelf.user, "kingdoms") == "1.1",
                "GET did not install release 1")
        require(got, offers(got, UNINSTALL) and not offers(got, GET),
                "the pack is not shown as installed")

        on = shelf.settings("on")
        require(on, on.values.get(ROW) == "On", "a new pack does not start On")
        off = shelf.settings("turned off", ROW + ".off", OK)
        require(off, shelf.player.stored(KEY.format(PACK)) == "0", "Off is not stored")

        registry.publish(2)
        updated = shelf.library("updated", LISTED, UPDATE)
        require(updated, packs.installed_version(shelf.user, "kingdoms") == "1.2",
                "UPDATE did not install release 2")
        require(updated, offers(updated, UNINSTALL) and not offers(updated, UPDATE),
                "the update is still offered")
        still = shelf.settings("still off")
        require(still, still.values.get(ROW) == "Off" and "Dialog line Version 1.2" in still.last,
                "the updated pack is not shown Off at its new version")

        removed = shelf.library("removed", LISTED, UNINSTALL, "prompt.uninstall")
        require(removed, not (shelf.user / "Graphics" / PACK).exists(), "the pack is still installed")
        require(removed, offers(removed, GET), "the removed pack is not offered again")
        check_room(shelf)
    finally:
        registry.close()


def main():
    """Runs the check in a folder of its own."""
    reader = argparse.ArgumentParser(description=__doc__)
    reader.add_argument("--keep", type=Path, help="a folder for the windows' pictures")
    reader.add_argument("--tool", required=True, help="oa-tool, which packs and signs")
    reader.add_argument("game", help="the game")
    options = reader.parse_args()
    if options.keep:
        options.keep.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as folder:
        (Path(folder) / "player").mkdir()
        check(options.game, options.tool, folder, options.keep)
    print("Kingdoms' Library installed, updated and removed the registry's pack, and a battle played its "
          "mutator and brain")


if __name__ == "__main__":
    main()
