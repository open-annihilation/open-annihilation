#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Lead a Crusades house in the running game, and choose a side there.

A Rover replay logs in a Beta Tester who leads a house and answers each
request. The check enters the Crusades, goes to their war room and opens the
house from there. It turns the four pages, chooses a member with the pointer
and another with a key, boots one from the menu, and accepts everyone who
waits. The page beside the list must change with the member chosen. From the
war room the same player invites a person in no house, and one in a house has no
line for it. Another replay logs in a player who has chosen no side: hosting a
battle asks for one first, and goes on once the server has taken it.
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
ENTER_WAR_ROOM = [*OPEN, TOLD_OK, METAGAME, *WAIT, *WAIT, WAR_CONSOLE, *WAIT]
ENTER_HOUSE = [*ENTER_WAR_ROOM, HOUSES, *WAIT]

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


# The people of the Crusades' war room by name: elsin, Kirenna and the player.
IN_A_HOUSE = (500, 150)
IN_NO_HOUSE = (500, 167)
# Its battles and their Host button, and the choice of a side: terror, and Ok.
BATTLES = click(530, 110)
HOST = click(510, 368)
TERROR = click(386, 217)
SIDE_OK = click(397, 267)


def row(index):
    """The middle of a row of the member list."""
    return 107, LIST_TOP + ROW_HEIGHT * index + 8


def request(kind, user):
    """What the game prints for a member change the server received."""
    return ("War Room: house request received {[HousesManager<S:command=set_house_member_info>"
            f"<U:houseid=2a><S:type={kind}><U:uid={user}>]}}.")


def menu_line(place, line):
    """Open a person's menu and press one of its lines."""
    x, y = place
    return [secondary(x, y), None, click(x + 40, y + 12 + 20 * (line - 1)), None]


def check_invitation(command, extra):
    """A person in no house is invited from the war room."""
    war_room = "Multiplayer screen bymetawarconsole"
    check(
        command, NAME,
        [*ENTER_WAR_ROOM, secondary(*IN_A_HOUSE), None, ESCAPE, None,
         *menu_line(IN_NO_HOUSE, 4), ENTER, *WAIT],
        None,
        extra=extra,
        ordered=[
            war_room,
            "Multiplayer screen rc3line",
            war_room,
            "Multiplayer screen rc4line",
            "Multiplayer screen okcancel",
            "Invite Kirenna into your House?",
            war_room,
            request("Nominate", "7"),
        ],
        timeout=90,
    )


def check_side(command, extra):
    """A player with no side who hosts a battle chooses one first."""
    sides = "Multiplayer screen byeditaffiliationdialogue"
    refused, taken = (
        f"War Room: house request received {{[UserManager<I:affiliation={side}>"
        "<S:command=set_affiliation>]}." for side in (1, 2))
    check(
        command, NAME,
        [*ENTER_WAR_ROOM, BATTLES, *WAIT, HOST, *WAIT, SIDE_OK, *WAIT, ENTER, *WAIT,
         HOST, *WAIT, TERROR, None, SIDE_OK, *WAIT, ENTER, *WAIT],
        None,
        extra=extra,
        ordered=[
            "Multiplayer screen bymetawarconsole",
            sides,
            refused,
            "Affiliation could not be changed.",
            "Multiplayer screen bymetawarconsole",
            sides,
            taken,
            "Affiliation changed successfully.",
            "Multiplayer screen bymetabattlehostdialogue",
        ],
        timeout=90,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file")
    parser.add_argument("--no-side", required=True,
                        help="Rover replay file of a player who has chosen no side")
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

    check_invitation(command, extra)
    check_side(command, ["--boneyards-replay", args.no_side])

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
