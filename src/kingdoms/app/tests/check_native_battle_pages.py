#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Game Information, the full map and the word Paused in a Kingdoms battle.

Game Information opens from the battle menu's button and with F2, the
installed briefing key, in a skirmish, a chapter and a network game. Tab fills
the battlefield with the map, where a chosen unit still takes orders, and puts
the map back. A battle that stands still says so in the middle of the
battlefield. In a network game the word stands on both sides, and a battle that
ends behind Game Information leaves the next one's Options their own name.

usage: check_native_battle_pages.py COMMAND...
       check_native_battle_pages.py --network COMMAND...
"""

import re
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

import check_native_lan_captures as lan
from battle_steps import check, click, darien_steps, key
from check_native_skirmish import fixed_start
from kingdoms_lan import fail

PROCEED = click(552, 432)       # on the statistics
MENU = key(1073741882, 58)      # F1 is F2Menu
BRIEFING = key(1073741883, 59)  # F2 is Briefing
FULL_MAP = key(9, 43)           # Tab is fsr
PAUSE = key(1073741896, 72)     # Pause is TogglePause
MOVE = key(109, 16)             # M is UnitCommand Move
ESCAPE = key(27, 41)
CTRL = key(1073742048, 224)
INFORMATION = click(172, 204)   # the battle menu's second button
EXIT = click(256, 204)          # and its third
OPTIONS = click(88, 204)        # and its first
SELECT_ALL = [CTRL[0], *key(97, 4), CTRL[1]]
MONARCH = [CTRL[0], *key(109, 16), CTRL[1]]
DESTRUCT = [CTRL[0], *key(100, 7), CTRL[1]]
COMMANDER = click(256, 185)
SETTINGS_PAGE = click(296, 111)
# The rows and columns the word covers in a 512 by 432 battlefield.
WORD = (156, 190, 200, 50)
VIEW_BOX = (255, 255, 0)


def pages(command):
    """Both ways into Game Information, its two pages, and the battle behind it."""
    skirmish, chapter = fixed_start(), darien_steps() + [key(13, 40)]
    opened, closed = "Game information page ", "Game information closed"
    return (
        # Closing the page from the menu goes back to the battle.
        lambda: check(command, "information from the menu", skirmish + [
            MENU, INFORMATION, None, ESCAPE, None, MENU, EXIT, None], None,
            ordered=("F2Menu at ", opened + "gamesettings", closed, "F2Menu closed", "F2Menu at ",
                     "Exit menu at ")),
        # The battle stands still behind the page and goes on after it.
        lambda: stands_still(check(command, "information with F2", skirmish + [
            BRIEFING, *[None] * 20, ESCAPE, *[None] * 5, COMMANDER, None], None,
            ordered=("Briefing at tick ", opened + "gamesettings of Abnar's Terrace", closed, "Selected slot "))),
        lambda: check(command, "a chapter's information from the menu", chapter + [
            MENU, INFORMATION, None, SETTINGS_PAGE, None, ESCAPE, None, MENU, EXIT, None], None,
            ordered=("F2Menu at ", opened + "gameinfobriefing", closed, "F2Menu closed", "F2Menu at ",
                     "Exit menu at ")),
        lambda: check(command, "a chapter's information with F2", chapter + [
            BRIEFING, None, ESCAPE, None, MENU, None], None,
            ordered=("Briefing at tick ", opened + "gameinfobriefing", closed, "F2Menu at ")),
    )


def stands_still(report):
    """The page held the battle for its twenty frames: it took a few ticks in all."""
    shown = re.search(r"^Briefing at tick (\d+)\.$", report, re.MULTILINE)
    last = [int(tick) for tick in re.findall(r"^Skirmish battle at tick (\d+)", report, re.MULTILINE)]
    if not shown or not last or last[-1] - int(shown[1]) >= 20:
        sys.exit(f"The battle ran on behind Game Information\n{report}")


def full_map(command, width, height):
    """Tab puts the map over the battlefield, and an order given there goes to that place.

    A battlefield wider than 512 pixels shows the map in several tiles.
    """
    middle = click((width - 128) // 2, (height - 48) // 2)
    pictures = []
    report = check(command, f"full map {width}x{height}", fixed_start() + [
        SELECT_ALL, None, FULL_MAP, None, MOVE, middle, None, None], None,
        "UnitCommand Move mode 2", "Full map on at tick ", extra=("--resolution", f"{width}x{height}"),
        snapshot=True, size=(width, height), pictures=pictures)
    order = re.search(r"^MOVE slot \d+ Move_Ground target XYZ (\d+),\d+,(\d+)", report, re.MULTILINE)
    if not order:
        sys.exit(f"The commander took no order on the full map\n{report}")
    # The commander stands in a corner of the map; its middle is far from him.
    x, z = (int(part) >> 16 for part in order.groups())
    if not (1800 < x < 2800 and 1200 < z < 2400):
        sys.exit(f"The order on the middle of the full map went to {x},{z}\n{report}")
    # The box round the battlefield's part of the map stands on the map itself.
    seen = colours(pictures[0], 0, 0, width - 128, height - 48).count(VIEW_BOX)
    if seen < 100:
        sys.exit(f"The full map shows {seen} pixels of the view's box\n{report}")


def back_from_map(command):
    """Tab once more puts the battlefield back."""
    check(command, "back from the full map", fixed_start() + [FULL_MAP, None, FULL_MAP, None, COMMANDER, None],
          None, ordered=("Full map on at tick ", "Full map off at tick ", "Selected slot "))


def colours(picture, left, top, width, height):
    """The colours of one rectangle of a picture, row by row."""
    header = picture.split(b"\n", 3)
    across, body = int(header[1].split()[0]) * 3, header[3]
    found = []
    for y in range(top, top + height):
        row = body[y * across + left * 3:y * across + (left + width) * 3]
        found += zip(row[0::3], row[1::3], row[2::3])
    return found


def gilt(picture):
    """The gold pixels in the middle of the battlefield."""
    return sum(red > 90 and red - blue > 60 and green - blue > 30
               for red, green, blue in colours(picture, *WORD))


def paused(command):
    """The word stands over a paused battle alone: not before, and not after."""
    found = []
    for name, steps in (("playing", [None, None]), ("paused", [PAUSE, None]),
                        ("played on", [PAUSE, None, PAUSE, None])):
        pictures = []
        check(command, f"{name} battle", fixed_start() + steps, None, snapshot=True, pictures=pictures)
        found.append(gilt(pictures[0]))
    # Sand and the commander's own gold are there before and after.
    if min(found[1] - found[0], found[1] - found[2]) < 1000:
        sys.exit(f"Gold pixels where Paused stands: playing, paused and played on {found}")


def in_network(command):
    """The host opens the page from the menu and with F2; the match runs on behind it."""
    presses = (MENU, INFORMATION, ESCAPE, BRIEFING, ESCAPE, FULL_MAP, FULL_MAP)
    facts = ("F2Menu at ", "Game information page ", "Game information closed", "F2Menu closed",
             "Briefing at tick ", "Game information page ", "Game information closed",
             "Full map on at tick ", "Full map off at tick ")

    def finished(host, _guest):
        place, text = 0, lan.text_of(host)
        for fact in facts:
            place = text.find(fact, place) + len(fact)
            if place < len(fact):
                return False
        return True

    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-pages-") as scratch:
        problem, logs = lan.battle(command, Path(scratch), 0, finished, {
            lan.ACT + 60 * at: events for at, events in enumerate(presses)})
        if problem:
            fail(problem, logs)
        report = lan.text_of(logs[0])
        ticks = [int(re.search(rf"^{fact} at tick (\d+)", report, re.MULTILINE)[1])
                 for fact in ("Briefing", "Full map on")]
        if ticks[1] <= ticks[0]:
            fail(f"the network battle stood still behind Game Information: ticks {ticks}", logs)


def word_pixels(command):
    """The place and the colour of every pixel the word changes in a battle played alone."""
    pictures = []
    for name, steps in (("playing", [None, None]), ("paused", [PAUSE, None])):
        check([*command, "--headless-check", "--seed", "7"], f"{name} alone", fixed_start() + steps,
              None, snapshot=True, pictures=pictures)
    playing, word = (colours(picture, *WORD) for picture in pictures)
    changed = {place: after for place, (before, after) in enumerate(zip(playing, word)) if before != after}
    if len(changed) < 1000:
        sys.exit(f"The word Paused changes {len(changed)} pixels")
    return changed


def paused_for(command, pair, side):
    """The host's Pause puts the word on this side's screen, the host's own or the guest's.

    That side takes its picture and leaves first, so nothing the other does
    when a player leaves is in it. Each side counts its own frames and a busy
    computer draws one side's slower, so the guest gives the host's Pause far
    more frames to come than the host gives its own. The pause never ends.
    """
    word = word_pixels(command)
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-pages-") as scratch:
        picture = Path(scratch) / "paused.ppm"
        lengths, arguments = [lan.MANY_FRAMES] * 2, [(), ()]
        lengths[side] = lan.ACT + (3000 if side else 600)
        arguments[side] = ("--snapshot", str(picture))

        def taken(_host=None, _guest=None):
            return picture.is_file() and picture.stat().st_size > 640 * 480 * 3

        problem, logs = lan.battle(command, Path(scratch), pair, taken, {lan.ACT: PAUSE},
                                   lengths=lengths, arguments=arguments)
        # The game leaves as soon as it has written the picture.
        if not taken():
            fail(problem, logs)
        shown = colours(picture.read_bytes(), *WORD)
        same = sum(shown[place] == colour for place, colour in word.items())
        name = ("host", "guest")[side]
        if same < len(word) * 9 // 10:
            fail(f"the {name} shows {same} of the {len(word)} pixels of Paused", logs)
        print(f"Paused on the {name}: {same} of {len(word)} pixels")


def ended_behind_page(command, pair):
    """The battle ends while the host reads Game Information; the next one's Options are Options."""
    start = lan.ACT + 3000  # long after the monarch's countdown and the result
    host = {lan.ACT: BRIEFING, start: PROCEED, start + 30: ESCAPE}
    host |= {start + 60 * at: step for at, step in enumerate(fixed_start(), 1) if step}
    host |= {start + 1200: MENU, start + 1260: OPTIONS, start + 1320: ESCAPE}
    facts = ("Game information page ", "Victory at tick ", "Opened guis/Victory",
             "Multiplayer screen selectgame",
             "Skirmish battle at tick ", "F2Menu at ", "Options page ")
    closed = re.compile("^(Options cancelled|Game information closed)$", re.M)

    def finished(log, _guest):
        text = lan.text_of(log)
        return closed.search(text, max(text.rfind("Options page "), 0))

    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-pages-") as scratch:
        problem, logs = lan.battle(command, Path(scratch), pair, finished, host, {
            lan.ACT + 60: MONARCH, lan.ACT + 120: DESTRUCT})
        if problem:
            fail(problem, logs)
        text, place = lan.text_of(logs[0]), 0
        for fact in facts:
            found = text.find(fact, place)
            if found < 0:
                fail(f"the host's battles missed {fact!r}", logs)
            place = found + len(fact)
        ends = closed.findall(text)
        if ends != ["Options cancelled"]:
            fail(f"the next battle's Options ended with {ends}", logs)


def network(command):
    """The network scenes, side by side where each game has an address of its own."""
    with ThreadPoolExecutor(4 if sys.platform.startswith("linux") else 1) as pool:
        runs = {
            pool.submit(in_network, command): "information",
            pool.submit(paused_for, command, 1, 0): "paused host",
            pool.submit(paused_for, command, 2, 1): "paused guest",
            pool.submit(ended_behind_page, command, 3): "end behind page",
        }
        for done in as_completed(runs):
            done.result()
            print(f"{runs[done]}: passed", flush=True)


def main(command):
    with ThreadPoolExecutor(3) as pool:
        for done in [pool.submit(part) for part in (
                *pages(command), lambda: full_map(command, 640, 480),
                lambda: full_map(command, 1920, 1080), lambda: back_from_map(command),
                lambda: paused(command))]:
            done.result()


if __name__ == "__main__":
    if sys.argv[1] == "--network":
        network(sys.argv[2:])
    else:
        main(sys.argv[1:])
