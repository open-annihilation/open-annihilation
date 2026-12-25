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
campaigns   added books, their saved battles and progress
chapters    saved chapters of a player from an earlier version, and of the installed game's
skirmishes  the installed game's saved skirmishes, from the menu and from a battle
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from battle_steps import click, darien_steps, key, leave_battle, ppm_pixel, scrolled
from check_native_campaign import escort_steps
from check_native_openings import installation
from check_native_skirmish import fixed_start
import native_offline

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
        self.install = installation(self.folder, players)
        self.saved = self.install / "SavedGames"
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


def campaigns(command):
    """Choose added books, resume one from another book and win its first chapter."""
    chapters = ("[MISSION0]\n{\nmissionname=takmission01_mt;\nmissionfile=takmission01_mt.ota;\n}\n"
                "[MISSION1]\n{\nmissionname=takmission02_mt;\nmissionfile=takmission02_mt.ota;\n}\n")
    first, second, third = click(368, 215), click(368, 236), click(368, 258)
    # A press below the last row gives the list the keyboard; Tab passes it on from the name.
    down, tab, below = key(1073741905, 81), key(9, 43), click(368, 302)
    wheel = scrolled(368, 236, -1)
    with tempfile.TemporaryDirectory(prefix="oa-one-book-") as folder:
        home = Home(command, folder, {})
        for item in home.install.iterdir():
            if item.is_symlink() and item.name.lower() == "ipdata.hpi":
                item.unlink()
        with native_offline.ensure(home.folder / "preferences.conf").open("a", encoding="utf-8") as prefs:
            print('"IronPlagueNoticeFolder"', json.dumps(str(home.install)), file=prefs)
        report = home.play("one book", [ENTER, None, DOOR, WALK, first, down, wheel, OK, None])
        expect("only Darien", "The Iron Plague: 25 chapters" not in report
               and f"Book of Darien, {OPENING}" in report, report)
        print("one book: mouse, keys and wheel kept Darien selected")

        camps = home.install / "camps"
        camps.mkdir()
        (camps / "campaign 01.tdf").write_text(chapters, encoding="ascii")
        report = home.play("added book without expansion", [DOOR, WALK, second, OK, None])
        expect("no expansion files", f"campaign 01.tdf, {OPENING}" in report, report)
        print("without Iron Plague data, the second row opened campaign 01")

    with tempfile.TemporaryDirectory(prefix="oa-books-") as folder:
        home = Home(command, folder, {"Aaron": None})
        camps = home.install / "camps"
        camps.mkdir()

        def add(begin, last):
            for index in range(begin, last + 1):
                (camps / f"campaign {index:02}.tdf").write_text(chapters, encoding="ascii")

        def from_darien(name, steps):
            """Start each independent row check at Darien, keeping Walk's saves and progress."""
            (home.folder / "preferences.conf").write_text(native_offline.preferences_text(), encoding="utf-8")
            return home.play(name, steps)

        add(1, 1)
        hidden = camps / ".hidden.tdf"
        hidden.write_text(chapters, encoding="ascii")
        report = from_darien("first row", [DOOR, WALK, first, OK, None])
        expect("dot-prefixed book", f".hidden.tdf, {OPENING}" in report, report)
        print("first row opened .hidden.tdf")
        hidden.unlink()
        add(2, 2)
        for method, events, book in (
            ("mouse", [third], "campaign 02.tdf"),
            ("keys after a press below the rows", [below, down, down], "campaign 02.tdf"),
            ("keys after Tab", [tab, down, down], "campaign 02.tdf"),
            ("keys after a row", [first, down, down], "Book of Darien"),
            ("edit focus", [down], "Book of Darien"),
            ("wheel", [second, wheel], "campaign 01.tdf"),
        ):
            report = from_darien(method, [DOOR, WALK, *events, OK, None])
            expect(method, f"{book}, {OPENING}" in report, report)
            print(f"four books: {method} opened {book}")

        add(3, 38)
        # Scroll one line, click the fifth visible line and continue past the page.
        choose = [DOOR, WALK, click(494, 311), click(368, 302), wheel, down, down, OK]
        start = darien_steps()[-1]
        pause = key(1073741882, 58)
        save = [pause, click(424, 204), key(102, 9), ENTER, ESCAPE]
        # The chooser remembers the added book. Go to the first row to load from Darien.
        reopen = [*leave_battle(), DOOR, tab, key(1073741898, 74), OK]
        report = from_darien("load an added book", [
            *choose, start, ENTER, click(192, 216), click(260, 180), *save, *reopen,
            click(496, 432), ENTER, key(32, 44), None,
        ])
        after_load = report.partition("OA screen loadgame")[2]
        expect("saved book", "Saved chapter to " in report and "Restored chapter at tick 3." in after_load
               and f"campaign 07.tdf, {OPENING}" in after_load, report)
        print("forty books: scrolled, played campaign 07 and loaded it from Darien")

        steps = choose + escort_steps()[3:]
        steps += [None] * (1500 - len(steps)) + [click(553, 432), None]
        report = from_darien("win an added chapter", steps)
        expect("progress for the selected book", (home.own()["Walk"] / "highwaterEXPcampaign 07.tdf.tak").is_file(),
               report)

        (camps / "campaign 01.tdf").write_text("[MISSION0]\n{", encoding="ascii")
        report = from_darien("broken book", [DOOR, WALK, second, OK, ENTER, third, OK, None])
        after_error = report.partition("Message box ok")[2]
        expect("the next book still opens", f"campaign 02.tdf, {OPENING}" in after_error, report)
        print("malformed table: dismissed OK and chose campaign 02 in the same dialog")
        (camps / "campaign 01.tdf").write_text(chapters.replace("takmission01_mt.ota", "absent.ota"),
                                               encoding="ascii")
        # Change User puts the failed book at the top of the visible rows.
        report = from_darien("missing mission", [DOOR, WALK, second, OK, click(143, 431), first, tab, down, OK, None])
        after_error = report.partition("Cannot read missions/absent.ota")[2]
        expect("leave a broken chapter", f"campaign 02.tdf, {OPENING}" in after_error, report)
        print("Cannot read missions/absent.ota: Change User opened the chooser and campaign 02 opened")

        add(1, 1)
        report = from_darien("return to the added book", choose + [None])
        next_chapter = "campaign 07.tdf, chapter 2: Victims, Not Victors"
        expect("next chapter", next_chapter in report, report)
        print("campaign 07: won chapter one and reopened chapter two")

        # Only Walk has reached chapter two. Accept Aaron in the name-only dialog.
        preferences = home.folder / "preferences.conf"
        with preferences.open("a", encoding="utf-8") as prefs:
            print('"PretendNoExpansion" "1"', file=prefs)
            print('"IronPlagueNoticeFolder"', json.dumps(str(home.install)), file=prefs)
        report = home.play("hidden campaigns", [DOOR, second, OK, None])
        expect("only Darien with extra books", "campaign 02.tdf" not in report
               and "The Iron Plague: 25 chapters" not in report and f"Book of Darien, {OPENING}" in report, report)
        expect("Aaron did not open Darien", "Aaron" in home.own(), report)
        print("with expansion suppressed, only Darien opened")

        saved = preferences.read_text(encoding="utf-8")
        preferences.write_text(saved.replace('"PretendNoExpansion" "1"', '"PretendNoExpansion" "0"'),
                               encoding="utf-8")
        report = home.play("restore the books", [DOOR, OK, None])
        expect("the chooser lost Walk or campaign 07", next_chapter in report, report)
        print("after Aaron opened Darien, OK still opened Walk's campaign 07 at chapter two")


def chapters(command):
    """Load a saved chapter of a player that this start did not make."""
    load = [click(496, 432), ENTER, key(32, 44), None]
    with tempfile.TemporaryDirectory(prefix="oa-chapter-") as folder:
        home = Home(command, folder, {})
        pause = key(1073741882, 58)
        report = home.play("save a chapter", [
            DOOR, WALK, OK, darien_steps()[-1], ENTER, click(192, 216), click(260, 180),
            pause, click(424, 204), key(102, 9), ENTER, None,
        ])
        expect("the chapter was not saved", "Saved chapter to " in report, report)
        saved = (home.own()["Walk"] / "f.tak").read_bytes()

    def player(folder, *place):
        """A home whose installed game has Walk's progress and whose preferences name Walk."""
        home = Home(command, folder, {"Walk": "takmission01_mt"})
        with native_offline.ensure(home.folder / "preferences.conf").open("a", encoding="utf-8") as prefs:
            print('"GameOptions\\\\FavoriteUser" "Walk"', file=prefs)
        file = home.folder.joinpath(*place, "Walk", "f.tak")
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(saved)
        home.before = home.installed_files()
        return home

    # Earlier versions wrote the progress to the installed game and the chapters to Saves.
    for name, place in (("an earlier version's player", ("Open Annihilation", "kingdoms", "Saves")),
                        ("the installed game's player", ("game", "SavedGames"))):
        with tempfile.TemporaryDirectory(prefix="oa-chapter-") as folder:
            home = player(folder, *place)
            report = home.play(name, [DOOR, OK, *load])
            expect(name, "OA screen loadgame" in report and "Restored chapter at tick 3." in report, report)
        print(f"{name}: the chapter is listed and loads")

    with tempfile.TemporaryDirectory(prefix="oa-chapter-") as folder:
        home = player(folder, "game", "SavedGames")
        report = home.play("a deleted player", [DOOR, DELETE, None, YES, None, WALK, OK, *load])
        expect("a new player of a deleted name has the old chapters",
               ASKED in report and "NO_SAVED_GAMES" in report, report)
    print("a new player of a deleted name has no chapters")


def skirmishes(command):
    """Load a skirmish saved in the installed game, which keeps them beside its players' folders."""
    ctrl = key(1073742048, 224)
    save = [[ctrl[0], *key(115, 22), ctrl[1]], key(102, 9), ENTER, None]
    load = [ctrl[0], *key(108, 15), ctrl[1]]
    menu = [None, click(121, 298), click(143, 434)]
    battle = [*fixed_start(), load]
    after = [None] * 4

    def restored(report):
        """The tick of each saved battle that opened after a list was shown."""
        return [int(line.split("tick ")[1].split(".")[0])
                for line in report.partition("OA screen loadgame")[2].splitlines()
                if line.startswith("Restored chapter at tick ")]

    def home_with(folder, installed=None, own=None):
        """A home with a save called f in the installed game, in the player's own folder, or in both."""
        home = Home(command, folder, {})
        for place, data in ((home.saved, installed),
                            (home.folder / "Open Annihilation" / "kingdoms" / "Saves", own)):
            if data is not None:
                place.mkdir(parents=True, exist_ok=True)
                (place / "f.tak").write_bytes(data)
        home.before = home.installed_files()
        return home

    def own_saves(home):
        """The saved battles in the player's own folder."""
        return [path for path in home.folder.rglob("*.tak") if home.install not in path.parents]

    def saved(wait):
        """A skirmish saved some frames after its start."""
        with tempfile.TemporaryDirectory(prefix="oa-skirmish-") as folder:
            home = home_with(folder)
            report = home.play("save a skirmish", [*fixed_start(), *[None] * wait, *save])
            expect("the skirmish was not saved", "Saved battle to " in report and len(own_saves(home)) == 1, report)
            return own_saves(home)[0].read_bytes()

    def tick(name, steps, *files):
        """The one tick that the steps restore."""
        with tempfile.TemporaryDirectory(prefix="oa-skirmish-") as folder:
            report = home_with(folder, *files).play(name, [*steps, ENTER, *after])
            expect(f"{name}: the skirmish did not load", len(restored(report)) == 1, report)
            return restored(report)[0]

    def deleted():
        """Delete says that it could not, and the save is still there to load."""
        with tempfile.TemporaryDirectory(prefix="oa-skirmish-") as folder:
            report = home_with(folder, early).play("Delete", [*menu, click(221, 342), ENTER, ENTER, *after])
            expect("Delete", "Could not delete the saved game." in report and len(restored(report)) == 1, report)

    def saved_again():
        """Save writes the player's own folder beside an installed save of the name."""
        with tempfile.TemporaryDirectory(prefix="oa-skirmish-") as folder:
            home = home_with(folder, early)
            report = home.play("Save", [*fixed_start(), *save])
            expect("Save did not write the player's own folder",
                   "Saved battle to " in report and [path.name for path in own_saves(home)] == ["f.tak"], report)

    with ThreadPoolExecutor(4) as pool:
        early, late = pool.map(saved, (0, 20))
        plays = [(name, pool.submit(tick, f"{name}, installed", steps, early),
                  pool.submit(tick, f"{name}, both", steps, early, late))
                 for name, steps in (("the menu", menu), ("a battle", battle))]
        rules = [pool.submit(deleted), pool.submit(saved_again)]
        for name, installed_tick, own_tick in plays:
            expect(f"from {name} the installed game's skirmish hid the player's own",
                   installed_tick.result() < own_tick.result(), "")
            print(f"from {name}: tick {installed_tick.result()} from the installed game, "
                  f"{own_tick.result()} from the player's own save of the same name")
        for rule in rules:
            rule.result()
    print("Delete leaves the installed game's skirmish, and Save writes the player's own folder")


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
            # If Zoe took Walk's place, replace her name. Otherwise accept the remembered Walk.
            player = key(8, 42) * len("Zoe") + WALK if removed else []
            report = home.play(f"{name}, the next start", [DOOR, player, OK, None])
            expect(f"{name}: the next start",
                   f"Book of Darien, {OPENING if removed else FIFTH}" in report, report)
        return name

    with ThreadPoolExecutor(4) as pool:
        for name in pool.map(ask, answers.items()):
            print(f"Delete: {name}")


def main():
    """Run one part of the check."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parts = {"installed": installed, "won": won, "delete": delete, "campaigns": campaigns,
             "chapters": chapters, "skirmishes": skirmishes}
    parser.add_argument("part", choices=parts)
    parser.add_argument("command", nargs=argparse.REMAINDER, help="the game and its arguments")
    args = parser.parse_args()
    parts[args.part](args.command)


if __name__ == "__main__":
    main()
