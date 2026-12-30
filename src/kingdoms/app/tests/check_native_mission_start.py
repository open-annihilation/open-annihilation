#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A chapter's battle opens by itself, paused and dimmed under the chapter's aims.

The chapters of both books open so from Play, from the battle menu's Restart
and from a saved battle. Any key starts the battle, and the mouse does not.

usage: check_native_mission_start.py COMMAND...
"""

import hashlib
import re
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from battle_steps import check, click, darien_steps, key, scrolled
from check_native_start import region_digest

ENTER, SPACE, ESCAPE, LEFT = key(13, 40), key(32, 44), key(27, 41), key(1073741904, 80)
MENU = key(1073741882, 58)      # F1 is F2Menu
BRIEFING = key(1073741883, 59)  # F2 is Briefing
SAVE, LOAD = click(424, 204), click(340, 204)
EXIT, RESTART = click(256, 204), click(325, 200)
OPENED = "Aims at 1,46 opened at tick "
CLOSED = "Aims closed at tick "
IRON = click(368, 236)
SAVED = str(Path("Walk", "f.tak"))  # as this system writes a path
# The original's screen at the start of the first chapter, in 5-bit samples: the battlefield
# with the page over it, and the map and side panel beside it. Its pointer is lower down.
ORIGINAL = (((0, 0, 512, 432), "d35949afb7b84ef7cb18476ce684d3f748c46ca2e7a85113e65e97e97174c26f"),
            ((512, 0, 128, 432), "c2782a21074842689c1a8a25fe146e21ee4a0653ff8d24a521187fcc7d59216e"))


def started(command, name, steps, *facts, **options):
    """A run in which nothing asks for a press before the battle is on screen."""
    return check(command, name, steps, None, *facts, without=("Press Enter to play",), **options)


def waits(command, name, book, chapter):
    """The battle stands at tick 0 until the player starts it, and returns its picture."""
    pictures = []
    report = started(command, name, book + [None] * 40, chapter, ordered=("Campaign battle at tick 0,", OPENED + "0."),
                     snapshot=True, pictures=pictures)
    if CLOSED in report:
        sys.exit(f"{name} did not wait under its aims\n{report}")
    return pictures[0]


def as_the_original(command, book):
    """Darien's first chapter opens on the picture the original opens on."""
    picture = waits(command, "Darien", book, ", chapter 1: All Hell Broken Loose")
    samples, width = picture[-640 * 480 * 3:], 640 * 3
    for (x, y, across, down), expected in ORIGINAL:
        rows = (samples[row * width + x * 3:row * width + (x + across) * 3] for row in range(y, y + down))
        actual = hashlib.sha256(bytes(sample >> 3 for sample in b"".join(rows))).hexdigest()
        if actual != expected:
            sys.exit(f"The opening differs from the original's at {x},{y}: {actual}")


def goes_on(command, book, name, press):
    """One press starts the battle, which then plays a tick a frame."""
    report = started(command, f"{name} starts the battle", book + [None, press] + [None] * 9 + [MENU, None],
                     ordered=(OPENED + "0.", CLOSED + "0.", "F2Menu at "))
    tick = re.search(r"^F2Menu at .*?tick (\d+)", report, re.MULTILINE)
    if not tick or int(tick[1]) != 10:
        sys.exit(f"{name} did not set the battle going\n{report}")


def mouse(command, book):
    """The mouse, its other button and its wheel leave the battle waiting."""
    move, press, release = click(256, 216)
    other = [move, dict(press, button="right"), dict(release, button="right")]
    report = started(command, "the mouse", book + [
        click(256, 216), None, other, None, scrolled(256, 216, 1), None, click(0, 216)[:1]] + [None] * 5)
    if CLOSED in report or "Selected slot" in report or "Scrolled view" in report:
        sys.exit(f"The mouse reached the battle under the aims\n{report}")


def again(command, book):
    """Restart and a saved battle open under the aims as Play does."""
    report = started(command, "restart", book + [
        ENTER, None, MENU, EXIT, RESTART + ESCAPE, None, SPACE, None, None],
        ordered=(OPENED + "0.", CLOSED + "0.", "Exit menu at ", OPENED + "0.", CLOSED + "0."))
    if report.count("Ready for play.") != 2 or "OA screen bod" in report.split("Exit menu at ")[1]:
        sys.exit(f"Restart did not open the chapter again\n{report}")
    started(command, "saved battle", book + [
        ENTER, None, None, MENU, SAVE, key(102, 9), ENTER, None, None, MENU, LOAD, ENTER, None, SPACE, None],
        ordered=(CLOSED + "0.", "Saved chapter to ", "Restored chapter at tick ", "Campaign battle at tick ", OPENED, CLOSED))


def chapter_keys(command, book):
    """Ctrl+S and Ctrl+L use the player's chapter list without opening the battle menu."""
    down, up = key(1073742048, 224)
    save = [down] + key(115, 22) + [up]
    load = [down] + key(108, 15) + [up]
    name = key(102, 9)
    # Run three ticks, then name and confirm the save in the same frame.
    chapter = book + [ENTER, None, None]
    mission = "missions/takmission01_mt.ota"
    started(command, "save and reload Darien by keyboard", chapter + [
        save + name + ENTER, None, None, load, ENTER, None, SPACE, None],
        ordered=(mission, CLOSED + "0.", "OA screen savegame", "Saved chapter to ", SAVED,
                 "OA screen loadgame", mission, "Restored chapter at tick 3.",
                 "Campaign battle at tick 3,", OPENED + "3.", CLOSED + "3."))
    print("Ctrl+S saved Walk/f.tak and Ctrl+L resumed Darien at tick 3")

    # Only the chosen filename changes between these two frames. It must appear
    # in the battle's message lines after the save dialog has gone.
    pictures = []
    for letter in (name, key(119, 26)):
        started(command, "saved name on the battlefield", chapter + [save, letter, ENTER, None],
                "Saved chapter to ", snapshot=True, pictures=pictures)
    if len({region_digest(picture, 640, 0, 20, 220, 54) for picture in pictures}) != 2:
        sys.exit("The battle's save message did not change with the filename")

    # A directory in place of the file rejects the write even for a privileged user.
    with tempfile.TemporaryDirectory() as folder:
        (Path(folder) / "Saves" / "Walk" / "f.tak").mkdir(parents=True)
        started(command, "cannot write a chapter", chapter + [save, name, ENTER, None, ENTER, None, MENU],
                extra=["--user-folder", folder],
                ordered=("OA screen savegame", "Could not save chapter to ", SAVED,
                         "Message box ok", "Message answer 1", "F2Menu at "))
    print("The save message names the file and a failed write shows a dismissible warning")


def main(command):
    door, player, ok, start = darien_steps()
    darien, iron = [door, player, ok, start], [door, player + IRON, ok, start]
    with ThreadPoolExecutor(4) as pool:
        jobs = [pool.submit(as_the_original, command, darien),
                pool.submit(waits, command, "The Iron Plague", iron, ", chapter 1: Blood and Gold")]
        jobs += [pool.submit(goes_on, command, darien, name, press) for name, press in (
            ("Enter", ENTER), ("Escape", ESCAPE), ("Space", SPACE), ("an arrow", LEFT), ("F2", BRIEFING))]
        jobs += [pool.submit(mouse, command, darien), pool.submit(again, command, darien)]
        jobs.append(pool.submit(chapter_keys, command, darien))
        for job in jobs:
            job.result()


if __name__ == "__main__":
    main(sys.argv[1:])
