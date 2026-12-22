#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Read the news, the ladders, the profile and the help in the running game.

A Rover replay logs in and serves made-up news and ladders. The News button of
the War Room lists the headlines and shows the first page; a row, a link and a
search each show another. A player is found on the second page of a ladder, and
one it does not list is told of. The profile's page opens the dialogue that
edits it. The help is the installed one, searched for the locator. The ways to
the War Room, to the map of Darien and out of the Boneyards each lead there.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[7] / "src/kingdoms/app/tests"))
from battle_steps import check, click, key  # noqa: E402
from check_native_start import region_digest  # noqa: E402

NAME = "native-kingdoms-warroom-news"

WAIT = [None] * 8
ENTER = key(13, 40)
ESCAPE = key(27, 41)
# The update console's pass, then a name and a password typed on the login console.
LOG_IN = [*[None] * 67, click(199, 140), [{"kind": "text", "text": "oacheck"}], click(199, 203),
          [{"kind": "text", "text": "secret"}], click(503, 376)]
# The game's own way in. A new player is told of the Crusades; Escape closes that box.
OPEN = [None, click(518, 300), click(450, 43), *LOG_IN, *WAIT, *WAIT, ESCAPE, *WAIT]

# The buttons under the War Room, the news and the help stand in the same places.
NEWS = WAR_ROOM = click(74, 432)
METAGAME = click(141, 432)
HELP = click(498, 432)
QUICK_PLAY = click(565, 432)
BACK = click(80, 54)
# The news console's lists and its action button.
LADDERS = click(114, 113)
PROFILE = click(160, 113)
ACTION = click(130, 369)
# The link of the first page of the news, and the page's place.
LINK = click(310, 190)
AWAY = [{"kind": "pointer_move", "x": 5, "y": 475}]
PICTURE_WIDTH = 640
PAGE = (273, 142, 300, 239)
LIST = (47, 141, 174, 208)

SERVED = "War Room: page http://news.example:80/boneyards/tak/news/"
LADDER = "War Room: page http://ladders.example:8080/Boneyards/TAK/Ladders/"


def row(index):
    """Press a row of the list, counted from its first."""
    return click(90, 149 + 17 * index)


def look_for(words):
    """Search for some words and wait for what is found."""
    return [ACTION, None, [{"kind": "text", "text": words}], ENTER, *WAIT]


def screen(name):
    """Return what the log says when a screen opens."""
    return f"Multiplayer screen {name}\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file")
    parser.add_argument("--keep", help="folder to leave the pictures in")
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]
    news = [NEWS, *WAIT]
    ladders = [*news, LADDERS, *WAIT]
    listed = "War Room: contents http://news.example:80/boneyards/tak/news/news.def"
    harvest, siege = SERVED + "harvest.htm", SERVED + "siege.htm"

    # The steps from the War Room, and what the log says in order. An installed
    # list is read as its console opens, before the log names the screen.
    runs = {
        "news": (news, [screen("bywarconsole"), screen("bynniconsole"), listed, harvest]),
        "row": ([*news, row(2), *WAIT], [listed, harvest, siege]),
        "link": ([*news, LINK, *WAIT], [listed, harvest, siege]),
        "search": ([*news, *look_for("kandra")],
                   [harvest, screen("byladdersearchdialogue"), screen("bynniconsole"), siege]),
        "ladder": (ladders, ["War Room: contents ./boneyards/Ladders/Ladders.def",
                             LADDER + "TAK_DUEL1.htm"]),
        "player": ([*ladders, *look_for("kirenna")],
                   [LADDER + "TAK_DUEL1.htm", screen("byladdersearchdialogue"),
                    screen("bynniconsole"), LADDER + "TAK_DUEL2.htm"]),
        "unlisted": ([*ladders, *look_for("kelda")],
                     [LADDER + "TAK_DUEL1.htm", screen("byladdersearchdialogue"),
                      screen("bynniconsole"), screen("ok")]),
        "profile": ([*news, PROFILE, *WAIT, ACTION, *WAIT],
                    ["War Room: contents ./boneyards/Profile/Profile.def",
                     "War Room: page Boneyards/Profile/Personal.htm",
                     screen("byprofileeditdialogue")]),
        "help": ([HELP, *WAIT],
                 ["War Room: contents ./boneyards/Help/Help.def",
                  "War Room: page Boneyards/Help/Help1.htm", screen("byhelpconsole")]),
        "locator": ([HELP, *WAIT, *look_for("locator")],
                    ["War Room: page Boneyards/Help/Help1.htm", screen("byladdersearchdialogue"),
                     "War Room: page Boneyards/Help/Help14.htm"]),
        "ways": ([*news, HELP, *WAIT, WAR_ROOM, *WAIT, NEWS, *WAIT, QUICK_PLAY, *WAIT, ESCAPE,
                  *WAIT, NEWS, *WAIT, METAGAME, *WAIT, *WAIT, NEWS, *WAIT, WAR_ROOM, *WAIT, HELP,
                  *WAIT, BACK, *WAIT],
                 [screen("bynniconsole"), screen("byhelpconsole"), screen("bywarconsole"),
                  screen("bynniconsole"), screen("oa_by_quickplay"), screen("bywarconsole"),
                  screen("bynniconsole"), screen("bymetaconsole"), screen("bynniconsole"),
                  screen("bymetawarconsole"), screen("byhelpconsole"), screen("selectgame")]),
    }

    def play(name):
        steps, ordered = runs[name]
        pictures = []
        check(command, f"{NAME} {name}", [*OPEN, *steps, AWAY, None], None,
              extra=["--boneyards-replay", args.replay], ordered=ordered, snapshot=True,
              pictures=pictures, timeout=90)
        if args.keep:
            (Path(args.keep) / f"{name}.ppm").write_bytes(pictures[0])
        return [region_digest(pictures[0], PICTURE_WIDTH, *box) for box in (PAGE, LIST)]

    with ThreadPoolExecutor(4) as pool:
        seen = dict(zip(runs, pool.map(play, runs)))

    pages = {name: page for name, (page, _) in seen.items()}
    apart = [pages[name] for name in ("news", "row", "ladder", "player", "help", "locator")]
    if len(set(apart)) != len(apart):
        sys.exit(f"{NAME}: two pages look the same: {pages}")
    if not pages["row"] == pages["link"] == pages["search"]:
        sys.exit(f"{NAME}: a row, a link and a search do not show the same page: {pages}")
    if seen["news"][1] == seen["row"][1]:
        sys.exit(f"{NAME}: the headline chosen is not marked in the list")
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
