#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check the campaign's players: the installed game's, the player's own, and Delete.

An installation with players in its SavedGames is played in a home of its own.
Which player a row of the list holds shows in the folder that opening the book
makes for them, and in the chapter it opens at.

installed   the installed game's players in order, each at the chapter reached
won         a won chapter and a typed name are there at the next start
delete      Yes and No of the box by mouse, keys and gamepad
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from battle_steps import click, darien_steps, key, ppm_pixel
from check_native_campaign import escort_steps
from check_native_openings import progress_file
import native_offline

DARIEN = "book of darien.tdf"
# The players as the installed game keeps them, and the mission each has reached.
INSTALLED = {"Zoe": None, "berta": None, "Walk": "takmission05_dh", ".hidden": None, "Aaron": None,
             "carl van dyke": None}
# As the name box shows them.
LISTED = ("Aaron", "Berta", "Carl Van Dyke", "Walk", "Zoe")
OPENING, FIFTH = "chapter 1: All Hell Broken Loose", "chapter 5: Black Peace"
ASKED = "Message box yesno"
DOOR, WALK, OK, _ = darien_steps()
DELETE = click(321, 338)
YES, NO = click(500, 307), click(140, 307)
ESCAPE, ENTER = key(27, 41), key(13, 40)


def row(name):
    """Click a player's row of the name box."""
    return click(199, 215 + 22 * LISTED.index(name))


def pad(button):
    """Press and release one gamepad button."""
    return [{"kind": "pad_down", "button": button}, {"kind": "pad_up", "button": button}]


class Home:
    """A player's home, with an installation whose SavedGames holds players."""

    def __init__(self, command, folder, players):
        self.command, self.folder = command, Path(folder)
        self.install = self.folder / "game"
        self.saved = self.install / "SavedGames"
        self.saved.mkdir(parents=True)
        for item in Path(os.environ["OA_KINGDOMS_GAME_DIR"]).iterdir():
            if item.name.lower() != "savedgames":
                (self.install / item.name).symlink_to(item)
        for name, mission in players.items():
            (self.saved / name).mkdir()
            if mission:
                (self.saved / name / "highwater.tak").write_bytes(progress_file(DARIEN, mission))
        self.before = self.installed_files()

    def installed_files(self):
        """Everything in the installed game's SavedGames, which no play may change."""
        return {str(path.relative_to(self.saved)): path.read_bytes() if path.is_file() else None
                for path in self.saved.rglob("*")}

    def own(self):
        """The folders of the player's own saved games."""
        found = [path for path in self.folder.rglob("Saves") if self.install not in path.parents]
        return {path.name: path for saves in found for path in saves.iterdir() if path.is_dir()}

    def play(self, name, steps, picture=None):
        """Run the steps from the main menu and return the report. The last frame goes to `picture`."""
        script = self.folder / "input.json"
        script.write_text(json.dumps({"steps": [
            {"frame": frame, "events": events} for frame, events in enumerate(steps, 1) if events
        ]}), encoding="utf-8")
        run = subprocess.run(
            [*self.command, "--resolution", "640x480", "--frames", str(len(steps)), "--input-events", script,
             "--preferences-file", native_offline.ensure(self.folder / "preferences.conf"),
             *(["--snapshot", picture] if picture else [])],
            env=dict(os.environ, HOME=str(self.folder), CFFIXED_USER_HOME=str(self.folder),
                     OA_KINGDOMS_GAME_DIR=str(self.install), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            cwd=self.folder, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding="cp1252",
            errors="replace", timeout=240, check=False)
        if run.returncode:
            sys.exit(f"{name}: exit {run.returncode}\n{run.stdout[-3000:]}")
        if self.installed_files() != self.before:
            sys.exit(f"{name}: the installed game's SavedGames changed")
        return run.stdout


def expect(name, holds, report):
    """End the check when a statement about a play does not hold."""
    if not holds:
        sys.exit(f"{name}\n{report[-3000:]}")


def installed(command):
    """Every row of the list is the player of that place in the alphabet."""
    for name in LISTED:
        with tempfile.TemporaryDirectory(prefix="oa-players-") as folder:
            home = Home(command, folder, INSTALLED)
            report = home.play(name, [DOOR, row(name), OK, None])
            chapter = FIFTH if name == "Walk" else OPENING
            expect(f"{name}'s row opened {list(home.own())}, not {chapter}",
                   list(home.own()) == [name] and f"Book of Darien, {chapter}" in report, report)
    print(f"the installed game's players: {', '.join(LISTED)}; Walk at chapter 5")


def won(command):
    """What one start wins and names, the next lists and opens."""
    with tempfile.TemporaryDirectory(prefix="oa-players-") as folder:
        home = Home(command, folder, {})
        steps = escort_steps()
        steps += [None] * (1500 - len(steps)) + [click(553, 432), None]
        report = home.play("a won chapter", steps)
        expect("the won chapter was not kept", (home.own().get("Walk", home.folder) / "highwater.tak").is_file(),
               report)
        typed = click(199, 138) + key(98, 5)
        home.play("a typed name", [DOOR, typed, OK, None])
        # B, typed after Walk, is above it.
        report = home.play("the next start", [DOOR, click(199, 215 + 22), OK, None])
        expect("the next start did not open Walk's second chapter",
               "Book of Darien, chapter 2: Victims, Not Victors" in report, report)
        expect(f"the players are {sorted(home.own())}", sorted(home.own()) == ["Walk", "b"], report)
    print("the next start: B, then Walk at chapter 2")

    # An earlier copy may share the installed file. Advance only the local copy,
    # keeping its spelling even on a case-sensitive file system.
    with tempfile.TemporaryDirectory(prefix="oa-players-") as folder:
        home = Home(command, folder, {"Walk": "takmission01_mt"})
        home.play("open the first chapter", [DOOR, WALK, OK, None])
        local = home.own()["Walk"] / "Highwater.TAK"
        os.link(home.saved / "Walk" / "highwater.tak", local)
        report = home.play("advance a linked copy", steps)
        expect("the local file was not advanced in place",
               list(local.parent.iterdir()) == [local] and not local.samefile(home.saved / "Walk" / "highwater.tak"),
               report)
        report = home.play("reopen the advanced copy", [DOOR, WALK, OK, None])
        expect("the linked player lost the victory",
               "Book of Darien, chapter 2: Victims, Not Victors" in report, report)
    print("only the local copy advanced to chapter 2")


def question(command):
    """The box darkens the names under it, and nothing beside them."""
    with tempfile.TemporaryDirectory(prefix="oa-players-") as folder:
        home = Home(command, folder, INSTALLED)
        shown = []
        for steps in ([DOOR, row("Walk"), None], [DOOR, row("Walk"), DELETE, None]):
            picture = home.folder / "names.ppm"
            report = home.play("the question", steps, picture)
            shown.append(picture.read_bytes())
    # On the book beside the name box, and on the name box's frame above the question.
    beside, frame = (20, 20), (150, 90)
    names, asked = shown
    expect("the question changed the book beside the name box",
           ppm_pixel(names, *beside) == ppm_pixel(asked, *beside), report)
    expect("the question did not darken the name box",
           sum(ppm_pixel(asked, *frame)) < sum(ppm_pixel(names, *frame)) * 2 // 3, report)


def delete(command):
    """Each answer of the box, by each device."""
    question(command)
    answers = {
        "Yes by mouse": ([YES], True), "No by mouse": ([NO], False),
        "Enter": ([ENTER], True), "Escape": ([ESCAPE], False),
        "gamepad's Start": ([pad("start")], True), "gamepad's B": ([pad("b")], False),
        "gamepad's D-pad to Yes": ([pad("right"), pad("a")], True),
        "gamepad's D-pad to No": ([pad("right"), pad("right"), pad("a")], False),
    }

    def ask(item):
        name, (answer, removed) = item
        with tempfile.TemporaryDirectory(prefix="oa-players-") as folder:
            home = Home(command, folder, INSTALLED)
            box = [DOOR, row("Walk"), DELETE, None, *answer, None]
            # Zoe's row moves up into Walk's place when Walk goes.
            report = home.play(name, [*box, row("Walk"), OK, None])
            chosen, chapter = ("Zoe", OPENING) if removed else ("Walk", FIFTH)
            opened = [each for each in home.own() if not each.startswith(".")]
            expect(f"{name}: the row holds {opened}, not {chosen}",
                   ASKED in report and opened == [chosen] and f"Book of Darien, {chapter}" in report, report)
            # The next start agrees, and a new player of the name begins anew.
            report = home.play(f"{name}, the next start", [DOOR, WALK, OK, None])
            expect(f"{name}: the next start",
                   f"Book of Darien, {OPENING if removed else FIFTH}" in report, report)
        return name

    with ThreadPoolExecutor(4) as pool:
        for name in pool.map(ask, answers.items()):
            print(f"Delete: {name}")


def main():
    """Run one part of the check."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parts = {"installed": installed, "won": won, "delete": delete}
    parser.add_argument("part", choices=parts)
    parser.add_argument("command", nargs=argparse.REMAINDER, help="the game and its arguments")
    args = parser.parse_args()
    parts[args.part](args.command)


if __name__ == "__main__":
    main()
