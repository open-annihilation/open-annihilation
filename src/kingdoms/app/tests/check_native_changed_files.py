#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Copy Kingdoms from a changed place, stop a copy, and start on a damaged one.

Each window size is checked by the presses of a player who has a small copy of
the installed game, without its films and music:

A place with an archive at another size copies nothing. The setup names the
archive and asks for another place.

A copy cancelled while its bytes move leaves no folder behind. One whose game
was killed leaves its files; a second setup goes on with those very files, and
a start that plays another folder removes them.

A start reads the player's own copy and shows over the main menu that files
differ. Details lists an archive with other bytes, one that is gone and one
that is not the game's. OK closes the notice, and the next start shows it
again without reading the files a second time. Settings names the foreign
archive in Game Content. Copy again from a clean place repairs a damaged archive
once the game has closed its files, or at the next start when it could not. A
file that place does not hold is still told of.
A copy with nothing wrong shows no notice.
"""

import argparse
import contextlib
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

from battle_steps import click, key, native_offline
from check_native_display import Player
from check_native_overlay import GEAR
from check_native_settings import CONTENT, TO_THE_END
from check_native_switch import (SETUP_COPY_KEYS, fresh_home, in_order, link_or_copy,
                                 setup_picture, small_kingdoms, tap)

SIZES = ("640x480", "1920x1080")
TAB, PRESS, ESCAPE = tap("key", "tab"), tap("key", "accept"), tap("key", "cancel")
# The language in use; Kingdoms' tick; its second way; Choose where to copy from; Copy the game.
CHOOSE_COPY = PRESS + TAB + PRESS + TAB * 2 + PRESS + TAB * 2 + PRESS + TAB * 9 + PRESS
NOTICE = "Dialog oa_content-notice "
EXIT = click(87, 432)
CHANGED, MISSING, FOREIGN = "maps.hpi", "Jersey.hpi", "Foreign.hpi"
RESTART = "Restart the game"
PLACED = "the new files of kingdoms are in place"
TOLD = "The following content for your game does not match our expected sizes:"


class Place:
    """A player's home, folder and place to copy from, for one window size."""

    def __init__(self, game, home, size):
        self.root, env, self.prefs = fresh_home(home)
        for name in ("OA_GAME_DIR", "OA_KINGDOMS_GAME_DIR", "CI"):
            env.pop(name, None)
        self.env = dict(env, OA_NOTE_LIBRARY="1")
        self.player = self.root / "player"
        self.source = small_kingdoms(self.root)
        self.staging = self.player / "Kingdoms.incoming"
        self.command = [game, "--skip-intro", "--mute", "--resolution", size,
                        "--preferences-file", str(self.prefs), "--user-folder", str(self.player)]

    def start(self, script, *arguments, **env):
        """Start the game on a script."""
        events = self.root / "input.json"
        events.write_text(json.dumps(script), encoding="utf-8")
        with open(self.root / "report.txt", "w", encoding="utf-8") as report:
            return subprocess.Popen([*self.command, *arguments, "--input-events", str(events)],
                                    cwd=self.root, env=dict(self.env, **env), stdout=report,
                                    stderr=subprocess.STDOUT)

    def report(self):
        """What the last run printed."""
        return (self.root / "report.txt").read_text(encoding="utf-8", errors="replace")

    def end(self, process, what, wanted=0):
        """Wait for a run, which must end as wanted."""
        try:
            status = process.wait(timeout=120)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            sys.exit(f"{what}: the game did not end\n{self.report()[-6000:]}")
        if status != wanted:
            sys.exit(f"{what}: status {status}\n{self.report()[-6000:]}")
        return self.report()

    def staged(self, process, what):
        """Wait until a copy has written the game's first archive, and return its file's number."""
        first = self.staging / "data.hpi"
        while process.poll() is None:
            if first.is_file() and first.stat().st_size == (self.source / first.name).stat().st_size:
                return first.stat().st_ino
            time.sleep(0.002)
        return sys.exit(f"{what}: the copy ended before it was seen\n{self.report()[-6000:]}")

    def setup(self, events, copying=()):
        """The setup's script."""
        return dict(setup=dict(events=events, copying=list(copying), locate=[str(self.source)],
                               snapshot=str(self.root / "setup.png")))

    def must_be_gone(self, what):
        """Nothing of an unfinished copy may be there."""
        left = [entry.name for entry in self.player.glob("Kingdoms.incoming*")]
        left += [name for name in ("Kingdoms.previous", "Content.waiting")
                 if (self.player / name).exists()]
        if left:
            sys.exit(f"{what}: {left} stay in the player's folder\n{self.report()[-3000:]}")


def grown(file):
    """Make an archive one byte longer, apart from the file it is linked to."""
    data = file.read_bytes() + b"\0"
    file.unlink()
    file.write_bytes(data)
    return len(data)


def changed_place(game, size, keep):
    """The setup names a changed archive, copies nothing and asks for another place."""
    what = f"{size}, a changed place"
    with tempfile.TemporaryDirectory(dir=os.getcwd()) as home:
        place = Place(game, home, size)
        bytes_now = grown(place.source / CHANGED)
        # The question opens on Choose another place; Quit is beside it.
        process = place.start(place.setup(CHOOSE_COPY + tap("key", "right") + PRESS))
        report = place.end(process, what)
        in_order(report, ["OA setup copying", f"OA setup changed {CHANGED}: {bytes_now} for "
                          f"{bytes_now - 1}", "OA setup focus first-run.copying.changed.leave"], what)
        if (place.player / "Kingdoms").exists():
            sys.exit(f"{what}: it was copied\n{report[-3000:]}")
        place.must_be_gone(what)
        setup_picture(place.root / "setup.png", what)
        if keep:
            shutil.copy(place.root / "setup.png", keep / f"changed-{size}.png")
    print(f"{what}: named, and nothing is copied")


def cancelled_copy(game, size):
    """Escape while the bytes move leaves nothing."""
    what = f"{size}, a cancelled copy"
    with tempfile.TemporaryDirectory(dir=os.getcwd()) as home:
        place = Place(game, home, size)
        # The script has no press for the step the cancel goes back to, and that ends the run.
        process = place.start(place.setup(CHOOSE_COPY, ESCAPE))
        while not place.staging.exists():
            if process.poll() is not None:
                sys.exit(f"{what}: no copy was seen\n{place.report()[-6000:]}")
            time.sleep(0.002)
        while (process.poll() is None and
               "OA setup game" not in place.report().partition("OA setup copying")[2]):
            time.sleep(0.002)
        in_order(place.report(), ["OA setup copying", "OA setup game"], what)
        place.must_be_gone(what)
        process.wait(timeout=60)
        if "OA setup copied" in place.report() or (place.player / "Kingdoms").exists():
            sys.exit(f"{what}: the copy was not stopped\n{place.report()[-6000:]}")
    print(f"{what}: nothing is left")


def killed_copy(game, size):
    """The files of a killed run are used by the next setup, or go at the next start."""
    what = f"{size}, a killed copy"
    with tempfile.TemporaryDirectory(dir=os.getcwd()) as home:
        place = Place(game, home, size)

        def kill_midway():
            process = place.start(place.setup(CHOOSE_COPY))
            number = place.staged(process, what)
            process.kill()
            process.wait()
            if (place.player / "Kingdoms" / "data.hpi").exists() or not place.staging.exists():
                sys.exit(f"{what}: the copy was over before the kill")
            return number

        kill_midway()
        place.end(place.start(dict(steps=[]), "--game", "kingdoms", "--game-dir", str(place.source),
                              "--frames", "5"), what)
        place.must_be_gone(what)
        number = kill_midway()
        script = dict(place.setup(CHOOSE_COPY + PRESS), steps=[])
        report = place.end(place.start(script, "--frames", "5"), what)
        in_order(report, ["OA setup copied Total Annihilation Kingdoms: All files match",
                          "The main menu is ready."], what)
        if (place.player / "Kingdoms" / "data.hpi").stat().st_ino != number:
            sys.exit(f"{what}: the next copy began again")
        place.must_be_gone(what)
    print(f"{what}: used by the next setup, gone at the next start")


def watched(place, steps, **script):
    """The steps of a start someone watches: it has no frame limit, so Exit ends it.

    A run whose first video driver is the dummy one counts as one nobody watches, which is told
    nothing. SDL passes over a name it does not know.
    """
    return place.start(dict(steps=[dict(frame=frame, events=events) for frame, events in steps], **script),
                       "--game", "kingdoms", SDL_VIDEO_DRIVER="none,dummy")


def middle(report, control, what):
    """A press on a control's middle, where the report last had it."""
    lines = [line for line in report.splitlines() if line.startswith(f"Dialog control {control} ")]
    if not lines:
        sys.exit(f"{what}: no control {control}\n{report[-6000:]}")
    x, y, width, height = (int(word) for word in lines[-1].split()[3:])
    at = {"x": x + width // 2, "y": y + height // 2, "space": "window"}
    return [{"kind": kind, **at} for kind in ("pointer_move", "button_down", "button_up")]


def damage(file):
    """Change one byte of a private copy, leaving the installation alone."""
    original = file.read_bytes()
    file.unlink()
    file.write_bytes(original[:-1] + bytes([original[-1] ^ 1]))
    return original


def damaged_copy(game, size, keep):
    """The start tells of changed, missing and foreign archives, and Settings of the last."""
    what = f"{size}, a damaged copy"
    with tempfile.TemporaryDirectory(dir=os.getcwd()) as home:
        place = Place(game, home, size)
        copy = place.player / "Kingdoms"
        copy.mkdir(parents=True)
        for file in place.source.iterdir():
            if file.suffix.lower() == ".hpi":
                link_or_copy(file, copy / file.name)
        enter, leave = key(13, 40), EXIT
        # The first start reads every archive, which takes a few seconds.
        report = place.end(watched(place, [(900, leave)]), what)
        if NOTICE in report:
            sys.exit(f"{what}: a sound copy is told of\n{report[-6000:]}")
        whole = damage(copy / CHANGED)
        (copy / MISSING).unlink()
        (copy / FOREIGN).write_bytes(b"HAPI\0\0\2\0 not the game's")
        # Two archives are read now, for seconds in a slow build. None is read at the third start.
        report = place.end(watched(place, [(900, enter), (920, leave)]), what)
        in_order(report, [NOTICE, TOLD, FOREIGN], what)
        details = middle(report, "content-notice.open", what)
        report = place.end(watched(place, [(120, details), (140, enter), (160, enter),
                                           (180, leave)]), what)
        listed = report[report.find("Dialog oa_content-files "):]
        for name in (CHANGED, MISSING, FOREIGN):
            if NOTICE not in report or name not in listed:
                sys.exit(f"{what}: {name} is not listed\n{report[-6000:]}")
        (place.root / "settings").mkdir()
        settings = Player(game, place.root / "settings", keep, what)
        opened = settings.play("Settings", [GEAR], "--resolution", size)
        page = settings.play("Game Content", [GEAR, opened.press(CONTENT), *[None] * 900],
                             "--resolution", size, "--user-folder", str(place.player))
        if FOREIGN not in page.report:
            page.fail(f"Game Content does not name {FOREIGN}")
        (copy / FOREIGN).unlink()
        link_or_copy(place.source / MISSING, copy / MISSING)
        page = settings.play("Copy again", [GEAR, opened.press(CONTENT), TO_THE_END, None],
                             "--resolution", size, "--user-folder", str(place.player))
        presses = [(120, enter), (140, GEAR), (150, opened.press(CONTENT)), (160, TO_THE_END),
                   (180, page.press("settings.content-copy.copy-again")),
                   (1100, key(27, 41)), (1120, leave)]
        # A bad source has the right sizes but would damage another archive.
        # The player's files must survive both attempts, even where the source
        # holds files of its own under the same names.
        protected = ("Saves/Walk/highwater.tak", "Mods/Own/oamod.yaml", "preferences.conf")
        for name in protected:
            for folder, data in ((copy, b"player"), (place.source, b"other")):
                path = folder / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)

        def snapshot():
            files = {}
            for path in copy.rglob("*"):
                if path.is_file():
                    info = path.stat()
                    files[path] = (info.st_ino, info.st_size, info.st_mtime_ns)
            return files

        before = snapshot()
        damaged = (copy / CHANGED).read_bytes()
        original = damage(place.source / MISSING)
        report = place.end(watched(place, presses, copy_from=str(place.source)), what)
        in_order(report, [NOTICE, "settings.content-copy.copy-again", "cancel-copy",
                          "Nothing was changed."], what)
        if snapshot() != before or (copy / CHANGED).read_bytes() != damaged:
            sys.exit(f"{what}: the failed copy changed the player's files")
        place.must_be_gone(what)
        (place.source / MISSING).write_bytes(original)
        # The tall window shows Cancel and Copy again together. Cancel a good
        # source and wait for the old copy's warning to return.
        if size == "1920x1080":
            cancel = middle(report, "settings.kingdoms.cancel-copy", what)
            stop = [*presses[:-2], (185, cancel), *presses[-2:]]
            report = place.end(watched(place, stop, copy_from=str(place.source)), what)
            in_order(report, [NOTICE, "cancel-copy", "files differs"], what)
            if snapshot() != before or (copy / CHANGED).read_bytes() != damaged:
                sys.exit(f"{what}: the cancelled copy changed the player's files")
            place.must_be_gone(what)
        # An earlier repair that was cut short left this folder.
        (place.player / "Kingdoms.previous").mkdir()
        (place.player / "Kingdoms.previous" / "0").write_bytes(damaged)
        # Windows moves no archive the game has open. Here a folder that cannot be written
        # holds them all, past the end of the game, so the next start puts the files in.
        held = size == SIZES[0] and (os.name == "nt" or os.geteuid() != 0)
        with native_offline.unwritable(copy) if held else contextlib.nullcontext():
            report = place.end(watched(place, presses, copy_from=str(place.source)), what)
        in_order(report, [NOTICE, "settings.content-copy.copy-again", "cancel-copy",
                          "All files match", RESTART], what)
        if held:
            now = snapshot()
            # An archive the copy did not have is open in no program, so Windows lets it in.
            if os.name == "nt":
                now = {path: found for path, found in now.items() if path in before}
            if PLACED in report or now != before:
                sys.exit(f"{what}: the game changed the files it had open\n{report[-6000:]}")
            report = place.end(watched(place, [(900, leave)]), what)
            if NOTICE in report:
                sys.exit(f"{what}: the next start did not finish the repair\n{report[-6000:]}")
        in_order(report, [PLACED], what)
        for name in protected:
            if (copy / name).read_bytes() != b"player":
                sys.exit(f"{what}: Copy again changed {name}")
        if (copy / CHANGED).read_bytes() != whole:
            sys.exit(f"{what}: Copy again did not repair {CHANGED}\n{report[-6000:]}")
        place.must_be_gone(what)
        report = place.end(watched(place, [(900, leave)]), what)
        if NOTICE in report or "The main menu is ready." not in report:
            sys.exit(f"{what}: the repaired copy did not start clean\n{report[-6000:]}")
        if size == SIZES[0]:
            # The place has no films, so a damaged one stays and the repair must say so.
            film = copy / "Movies" / "Aramon.bik"
            film.parent.mkdir()
            film.write_bytes(b"not the film")
            report = place.end(watched(place, presses, copy_from=str(place.source)), what)
            in_order(report, [NOTICE, "cancel-copy", RESTART], what)
            if "files differs" not in report[report.rfind("cancel-copy"):]:
                sys.exit(f"{what}: the repair hides the damaged film\n{report[-6000:]}")
            report = place.end(watched(place, [(240, enter), (260, leave)]), what)
            in_order(report, [NOTICE], what)
    print(f"{what}: told at the start, each file listed and Copy again repaired the game")


def main():
    """Every check at each size, side by side."""
    parser = argparse.ArgumentParser()
    parser.add_argument("game")
    parser.add_argument("--keep", type=Path, help="keep the pictures in this folder")
    parser.add_argument("--only", help="one check alone")
    options = parser.parse_args()
    if options.keep:
        options.keep.mkdir(parents=True, exist_ok=True)
    checks = {"changed": lambda size: changed_place(options.game, size, options.keep),
              "cancelled": lambda size: cancelled_copy(options.game, size),
              "killed": lambda size: killed_copy(options.game, size),
              "damaged": lambda size: damaged_copy(options.game, size, options.keep)}
    chosen = [options.only] if options.only else list(checks)
    with ThreadPoolExecutor(4) as pool:
        runs = [pool.submit(checks[name], size) for name in chosen for size in SIZES]
    failures = [str(run.exception()) for run in runs if run.exception()]
    if failures:
        sys.exit("\n\n".join(failures))


if __name__ == "__main__":
    main()
