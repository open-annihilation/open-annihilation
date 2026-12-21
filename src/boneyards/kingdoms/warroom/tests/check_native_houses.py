#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Lead a Crusades house in the running game.

A Rover replay logs in a Beta Tester who leads a house and answers each
request. The check enters the Crusades, goes to their war room and opens the
house from there. It turns the four pages, chooses a member with the pointer
and another with a key, boots one from the menu, and accepts everyone who
waits. The page beside the list must change with the member chosen.
"""

import argparse
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "src/kingdoms/app/tests"))
from battle_steps import check, click, key, secondary  # noqa: E402
from check_native_start import region_digest  # noqa: E402

NAME = "native-kingdoms-houses"

WAIT = [None] * 8
ENTER = key(13, 40)
DOWN = key(0x40000051, 81)
# The update console's pass, then a name and a password typed on the login console.
LOG_IN = [*[None] * 67, click(199, 140), [{"kind": "text", "text": "oacheck"}], click(199, 203),
          [{"kind": "text", "text": "secret"}], click(503, 376)]
OPEN = [None, click(518, 300), click(450, 43), *LOG_IN, *WAIT, *WAIT]
# The Ok of the box that tells a new player of the Crusades.
TOLD_OK = click(460, 235)
METAGAME = click(141, 432)
WAR_CONSOLE = click(251, 417)
HOUSES = click(565, 432)
ENTER_HOUSE = [*OPEN, TOLD_OK, METAGAME, *WAIT, *WAIT, WAR_CONSOLE, *WAIT, HOUSES, *WAIT]

# The house console's pages, the button under its list and its way back.
OVERVIEW = click(64, 109)
MEMBERS = click(110, 109)
ONLINE = click(156, 109)
PENDING = click(202, 109)
ACTION = click(130, 369)
WAR_ROOM = click(565, 432)
ESCAPE = key(27, 41)

LIST_TOP = 141
ROW_HEIGHT = 17
PICTURE_WIDTH = 640
LIST = (47, 141, 150, 102)


def row(index):
    """The middle of a row of the member list."""
    return 107, LIST_TOP + ROW_HEIGHT * index + 8


def request(kind, user):
    """What the game prints for a member change the server received."""
    return ("War Room: house request received {[HousesManager<S:command=set_house_member_info>"
            f"<U:houseid=2a><S:type={kind}><U:uid={user}>]}}.")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file")
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]
    extra = ["--boneyards-replay", args.replay]

    # The menu opens at the pointer, and its third line boots the member.
    x, y = row(2)
    boot = [secondary(x, y), None, click(x + 40, y + 52), None, ENTER, *WAIT]
    accept_all = [PENDING, None, ACTION, None, click(355, 192), click(378, 242), *WAIT]
    console = "Multiplayer screen byhouseconsole_honor"
    check(
        command, NAME,
        [*ENTER_HOUSE, ONLINE, None, OVERVIEW, None, MEMBERS, None, click(*row(1)), *WAIT, DOWN,
         *WAIT, *boot, *accept_all, WAR_ROOM, *WAIT, ESCAPE, *WAIT],
        None,
        extra=extra,
        ordered=[
            "War Room: territory map loaded",
            "War Room: dossier loaded for oa_check (user 1).",
            "Multiplayer screen bywarconsole",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen bymetawarconsole",
            console,
            "War Room: house members 6 (leader oa_check).",
            "Multiplayer screen rc3line",
            "Multiplayer screen okcancel",
            "Boot User: Carol?",
            console,
            request("Boot", "21"),
            "War Room: house members 5 (leader oa_check).",
            "Multiplayer screen byacceptorrejectalldialogue",
            console,
            request("Accept", "37"),
            request("Accept", "42"),
            "Multiplayer screen bymetawarconsole",
            "Multiplayer screen selectgame",
            "War Room: session closed (logout received for user 1).",
        ],
        timeout=90,
    )

    # The list as each page shows it, then with a member chosen and the next by a key.
    seen = {}
    pages = {"overview": [OVERVIEW], "members": [MEMBERS], "online": [ONLINE],
             "pending": [PENDING], "chosen": [MEMBERS, None, click(*row(1)), *WAIT],
             "next": [MEMBERS, None, click(*row(1)), *WAIT, DOWN, *WAIT]}
    for name, steps in pages.items():
        pictures = []
        check(command, NAME, [*ENTER_HOUSE, *steps, None], None, extra=extra, snapshot=True,
              pictures=pictures, timeout=90)
        seen[name] = region_digest(pictures[0], PICTURE_WIDTH, *LIST)
    if len(set(seen.values())) != len(seen):
        sys.exit(f"{NAME}: two of the house's lists look the same: {seen}")
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
