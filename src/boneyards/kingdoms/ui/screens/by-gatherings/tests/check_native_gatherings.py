#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Use the War Room's gatherings, locator and Quick Play in the running game.

A Rover replay logs in a Beta Tester and answers each request. The check is
refused by a wrong password, finds a player, misses a battle, starts and stops
a Quick Play search, and makes and views a gathering. A battle reply giving
only a Crusades chat area must show the full Crusades sentence and menu.
Another run opens the menus of the people and battles the locator finds:
a page, a profile, a gathering the list does not hold, whose name then
stands over the console, a battle to view and to join, and one to watch.
A Quick Play search for four
players, a Monarch whose death ends the battle and a favourite map must send
all three. It then draws
the password dialogue with different words typed: words of one length must
give the same picture, so what was typed is hidden, and a shorter word
another. A description's first words must stand at the top of their box.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[7] / "src/kingdoms/app/tests"))
from battle_steps import check, click, key, secondary  # noqa: E402
from check_native_start import region_digest  # noqa: E402

NAME = "native-kingdoms-warroom-gatherings"

WAIT = [None] * 8
ENTER = key(13, 40)
ESCAPE = key(27, 41)
TAB = key(9, 43)

# Middles of the war console's controls.
GATHERINGS = click(447, 113)
LOCATOR = click(585, 113)
ACTION = click(513, 369)
QUICK_PLAY = click(565, 432)
BACK = click(80, 54)
# The server's name is over the gatherings.
SECOND_GATHERING = click(440, 183)
# The new gathering sits below Birch hall as soon as entry succeeds.
VIEW = [secondary(440, 184), click(500, 196)]
# The Quick Play card's four players and a Monarch's death that ends the battle.
FOUR = click(448, 233)
ENDS = click(365, 301)
# Its favourite map, then the chooser's first map and OK.
FAVOURITE_MAP = click(230, 202)
FIRST_MAP = click(210, 120)
MAP_OK = click(500, 410)
OKAY = click(503, 376)
CANCEL = click(142, 376)
GAME = click(292, 279)

# The update console's pass, then a name and a password typed on the login console.
LOG_IN = [*[None] * 67, click(199, 140), [{"kind": "text", "text": "oacheck"}], click(199, 203),
          [{"kind": "text", "text": "secret"}], OKAY]

# The first Escape closes the box that tells a new player of the Crusades.
OPEN = [None, click(518, 300), click(450, 43), *LOG_IN, *WAIT, *WAIT, ESCAPE, None,
        GATHERINGS, None]

# The password dialogue's edit, and the picture's width.
PASSWORD_EDIT = (242, 226, 158, 18)
PICTURE_WIDTH = 640
# The locator window's line with the battle of the person found, under two that take two lines each.
BATTLE_ROW = 5
# The gathering's name over the console.
TITLE = (44, 98, 355, 29)
# The creation dialogue's description: its first line, and the rows under it.
DESCRIPTION_TOP = (312, 137, 200, 20)
DESCRIPTION_REST = (312, 160, 200, 100)


def typed(word):
    """Press each letter of a lower-case word."""
    return [key(ord(letter), 4 + ord(letter) - ord("a")) for letter in word]


def found(row, line):
    """Open the menu of a row of the locator window and press one of its lines."""
    x, y = 450, 149 + 17 * row
    return [secondary(x, y), click(x + 40, y + 12 + 20 * (line - 1))]


def person(name):
    """Find a player from the locator window."""
    return [ACTION, None, *typed(name), ENTER, *WAIT]


def quick_access(command, extra):
    """Use the menus of what the locator finds, and ask Quick Play for a battle of one's own."""
    def with_battle(name):
        return [*person(name), *found(0, 1), *WAIT]

    steps = [
        *OPEN, LOCATOR,
        *person("orric"), *found(0, 3), None, ESCAPE, None, *found(0, 2), *WAIT,
        *person("lyra"), secondary(450, 149), None, ESCAPE, None,
        *person("wren"), *found(0, 1), *WAIT, ESCAPE, None,
        *with_battle("dorn"), *found(BATTLE_ROW, 1), *WAIT, ESCAPE, None,
        *found(BATTLE_ROW, 2), None, *typed("oak"), ENTER, *WAIT,
        *with_battle("ysolt"), *found(BATTLE_ROW, 1), *WAIT, ESCAPE, None,
        QUICK_PLAY, None, FOUR, ENDS, FAVOURITE_MAP, None, FIRST_MAP, None, MAP_OK, None,
        OKAY, *WAIT, CANCEL, None, ESCAPE, None, BACK, *WAIT,
    ]
    console = "bywarconsole"
    screens = [
        console, "bylocatordialogue", console, "rc3line", "bywarplayerpagedialogue", console,
        "rc3line", console,
        "bylocatordialogue", console, "rc1line", console,
        "bylocatordialogue", console, "rc2line", "byviewprofiledialogue", console,
        "bylocatordialogue", console, "rc2line", console,
        "rc2line", "bybattleformingdialogue", console,
        "rc2line", "oa_by_battle_password", console,
        "bylocatordialogue", console, "rc2line", console,
        "rc1line", "bybattleinprogressdialogue", console,
        "oa_by_quickplay", "oa_by_quickplay_map", "oa_by_quickplay", "oa_by_quickplay_searching",
    ]
    check(
        command, NAME, steps, None, extra=extra, timeout=90,
        ordered=[
            *(f"Multiplayer screen {screen}\n" for screen in screens),
            "War Room: battle requested {[GameManager<S:command=quickplay_join><S:favorite=",
            "><I:game_type=0><I:on_death=1><I:players=4><I:prefer_favorite=1>",
            "Multiplayer screen oa_by_quickplay\n",
            "Multiplayer screen selectgame",
        ],
    )


def crusades_text(command, extra):
    """Compare the wrapped battle reply with the same sentence given as a server name."""
    def result(search):
        pictures = []
        check(command, NAME, [*OPEN, LOCATOR, *search], None, extra=extra, snapshot=True,
              pictures=pictures,
              ordered=["Multiplayer screen bylocatordialogue", "Multiplayer screen bywarconsole"],
              timeout=90)
        return pictures[0].split(b"\n", 3)[-1]

    def letters(picture, background):
        # Leave out the first row (the name) and the scrollbar. The server
        # heading wraps above its text, so align the first ink in each picture.
        mask = []
        left, top, scrollbar, bottom = 429, 141, 575, 349
        row_height = 17
        for y in range(top + row_height, bottom):
            for x in range(left, scrollbar):
                i = (y * PICTURE_WIDTH + x) * 3
                if picture[i:i + 3] != background[i:i + 3]:
                    mask.append((x, y))
        if not mask or mask[-1][1] - mask[0][1] < row_height:
            sys.exit(f"{NAME}: missing wrapped locator text ({len(mask)} pixels)")
        return [(x, y - mask[0][1]) for x, y in mask]

    # A one-letter game search misses in a single row. Rill has the
    # same server heading as Fenn but no server name below it.
    miss = [ACTION, None, GAME, *typed("x"), ENTER, *WAIT]
    actual = letters(result(person("lyra")), result(miss))
    expected = letters(result(person("fenn")), result(person("rill")))
    if actual != expected:
        sys.exit(f"{NAME}: Crusades battle text differs ({len(actual)} pixels, "
                 f"expected {len(expected)})")


def title_after(command, extra, line):
    """Digest of the gathering's name after a line of a chatting person's menu."""
    pictures = []
    steps = [*OPEN, LOCATOR, ACTION, None, *typed("orric"), ENTER, *WAIT, *found(0, line), *WAIT,
             *([ESCAPE, None] if line != 2 else [])]
    check(command, NAME, steps, None, extra=extra, snapshot=True, pictures=pictures, timeout=90)
    return region_digest(pictures[0], PICTURE_WIDTH, *TITLE)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file")
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]
    extra = ["--boneyards-replay", args.replay]

    ask = [*OPEN, SECOND_GATHERING, None]
    # A double click on the current gathering opens its page without another entry.
    view = [click(440, 167) * 2, None, CANCEL, None]
    refused = [*OPEN, *view, SECOND_GATHERING, None, *typed("nope"), ENTER, *WAIT, ENTER, None]
    create = [ACTION, None, *typed("hall"), OKAY, *WAIT, *WAIT, *VIEW, None, CANCEL, None]
    find = [LOCATOR, ACTION, None, *typed("vera"), ENTER, *WAIT,
            ACTION, None, GAME, *typed("swamp"), ENTER, *WAIT, GATHERINGS, None]
    quick = [QUICK_PLAY, None, OKAY, *WAIT, CANCEL, None, ESCAPE, None]
    console = "Multiplayer screen bywarconsole"
    check(
        command, NAME, [*refused, *find, *quick, *create, BACK, *WAIT], None,
        extra=extra,
        ordered=[
            "War Room: dossier loaded for oa_check (user 1).",
            console,
            "Multiplayer screen byviewgatheringdialogue",
            console,
            "Multiplayer screen oa_by_gathering_password",
            "Multiplayer screen ok",
            console,
            "Multiplayer screen bylocatordialogue",
            console,
            "Multiplayer screen bylocatordialogue",
            console,
            "Multiplayer screen oa_by_quickplay",
            "Multiplayer screen oa_by_quickplay_searching",
            "Multiplayer screen oa_by_quickplay",
            console,
            "Multiplayer screen bygatheringcreatedialogue",
            console,
            "Multiplayer screen rc3line",
            "Multiplayer screen byviewgatheringdialogue",
            console,
            "Multiplayer screen selectgame",
            "War Room: session closed (logout received for user 1).",
        ],
        timeout=90,
    )

    with ThreadPoolExecutor(3) as pool:
        menus = pool.submit(quick_access, command, extra)
        crusades = pool.submit(crusades_text, command, extra)
        paged, went = (pool.submit(title_after, command, extra, line) for line in (3, 2))
        crusades.result()
        menus.result()
        print(f"{NAME}: lyra shows the Darien Crusades battle text and one-line menu")
        if paged.result() == went.result():
            sys.exit(f"{NAME}: Go to leaves the name of the gathering over the console")

    seen = {}
    for word in ("", "nop", "nope", "wxyz"):
        pictures = []
        check(command, NAME, [*ask, *typed(word), None], None, extra=extra, snapshot=True,
              pictures=pictures, timeout=90)
        seen[word] = region_digest(pictures[0], PICTURE_WIDTH, *PASSWORD_EDIT)
    if seen["nope"] != seen["wxyz"]:
        sys.exit(f"{NAME}: the password dialogue shows what was typed")
    if len({seen[""], seen["nop"], seen["nope"]}) != 3:
        sys.exit(f"{NAME}: the password dialogue does not show an asterisk for each letter: {seen}")

    boxes = []
    for word in ("", "well"):
        pictures = []
        describe = [*OPEN, ACTION, None, TAB, TAB, *typed(word), None]
        check(command, NAME, describe, None, extra=extra, snapshot=True, pictures=pictures,
              timeout=90)
        boxes.append([region_digest(pictures[0], PICTURE_WIDTH, *box)
                      for box in (DESCRIPTION_TOP, DESCRIPTION_REST)])
    if boxes[0][0] == boxes[1][0] or boxes[0][1] != boxes[1][1]:
        sys.exit(f"{NAME}: a description does not start at the top of its box")
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
