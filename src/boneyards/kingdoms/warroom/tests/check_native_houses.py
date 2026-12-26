#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Lead a Crusades house in the running game, and choose a side there.

A Rover replay logs in a Beta Tester who leads a house and answers each
request. The check enters the Crusades, goes to their war room and opens the
house from there. It turns the four pages, chooses a member with the pointer
and another with a key, boots one from the menu, and rejects everyone who
waits. The page beside the list must change with the member chosen. From the
war room the same player invites a person in no house, and one in a house has no
line for it. Another replay logs in a player who has chosen no side: hosting a
battle and joining one each ask for one first, and go on once the server has
taken it. A third logs in a player in no house, who makes a crest with its
sliders and shields, creates a house of honour and writes its texts. The same
player without a side is asked for one before the crest.
"""

import argparse
import os
from pathlib import Path
import sys
import tempfile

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
TOLD_OK = click(501, 308)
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
BACK = click(80, 54)

LIST_TOP = 141
ROW_HEIGHT = 17
PICTURE_WIDTH = 640
LIST = (47, 141, 150, 102)


# The people of the Crusades' war room by name: elsin, Kirenna and the player.
IN_A_HOUSE = (500, 167)
IN_NO_HOUSE = (500, 184)
# Its battles and their Host button, and the choice of a side: terror, and Ok.
BATTLES = click(530, 110)
HOST = click(510, 368)
# The first battle listed, its dialogue's Okay and its password's Ok.
FIRST_BATTLE, JOIN_OK, PASSWORD_OK = click(460, 149), click(503, 376), click(400, 291)
TERROR = click(389, 241)
SIDE_OK = click(400, 291)


# The Ok of the dialogue for a player in no house.
CREATE = click(501, 308)
# The crest: the thumb of the icon's slider and a place to its right, the box
# that locks the shield, the last of the five shields, Find Closest Match and Ok.
ICON_THUMB = (224, 219)
ICON_PLACE = (312, 219)
SHIELD_LOCK = click(426, 284)
LAST_SHIELD = click(388, 176)
SUBMIT = click(320, 378)
CREST_OK = click(430, 410)
SHIELDS = (224, 160, 189, 34)
# The Ok of the two dialogues for the house's texts.
TEXTS_OK = click(501, 365)
MORE_TEXTS_OK = click(501, 374)


def text(line):
    """Type a line in the entry that has the keys."""
    return [{"kind": "text", "text": line}]


def drag(start, end):
    """Press at one place, move to another and let go there."""
    move, press, release = click(*start)
    return [[move, press], None, [dict(move, x=end[0], y=end[1])], None, [release], None]


def house_request(record):
    """What the game prints for a house request the server received."""
    return f"War Room: house request received {{[HousesManager{record}]}}."


def row(index):
    """The middle of a row of the member list."""
    return 107, LIST_TOP + ROW_HEIGHT * index + 8


def request(kind, user):
    """What the game prints for a member change the server received."""
    return house_request(f"<S:command=set_house_member_info><U:houseid=2a><S:type={kind}>"
                         f"<U:uid={user}>")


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


def side_request(side):
    """What the game prints for a side the server received."""
    return (f"War Room: house request received {{[UserManager<I:affiliation={side}>"
            "<S:command=set_affiliation>]}.")


def check_joining(command, extra):
    """A player with no side who joins a locked battle chooses one, and types the password once."""
    war_room, sides = "Multiplayer screen bymetawarconsole", "Multiplayer screen byeditaffiliationdialogue"
    join = [FIRST_BATTLE * 2, *WAIT, JOIN_OK, None, text("oak"), None, PASSWORD_OK, *WAIT]
    asked = ["Multiplayer screen bybattleformingdialogue", "Multiplayer screen oa_by_battle_password",
             sides]
    check(
        command, NAME,
        [*ENTER_WAR_ROOM, BATTLES, *WAIT, *join, SIDE_OK, *WAIT, ENTER, *WAIT,
         *join, TERROR, None, SIDE_OK, *WAIT, ENTER, *WAIT],
        None,
        extra=extra,
        ordered=[
            war_room, *asked, side_request(1), "Affiliation could not be changed.",
            war_room, *asked, side_request(2), "Affiliation changed successfully.",
            "Wrong password for game",
        ],
        timeout=90,
    )


def check_side(command, extra):
    """A player with no side who hosts a battle chooses one first."""
    sides = "Multiplayer screen byeditaffiliationdialogue"
    refused, taken = side_request(1), side_request(2)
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


def check_founding(command, replay):
    """A player in no house and with no side chooses one, and the new house is of it."""
    side, taken = "profile 1 CRUSADES_ALLEGIANCE int 1\n", "<S:command=set_affiliation_conf><I:result=0>"
    recorded = Path(replay).read_text(encoding="utf-8")
    if recorded.count(side) != 1:
        sys.exit(f"{NAME}: {replay} does not name the player's side once")
    outside, sides, crest = (f"Multiplayer screen {name}" for name in (
        "byhousenonmember", "byeditaffiliationdialogue", "byhcrestdialogue"))
    with tempfile.TemporaryDirectory() as folder:
        no_side = Path(folder) / "no_side.replay"
        no_side.write_text(
            recorded.replace(side, side.replace("int 1", "int 0"))
            + f"answer set_affiliation {{[Rover{taken}]}}\n", encoding="utf-8")
        check(
            command, NAME,
            [*ENTER_HOUSE, CREATE, *WAIT, ESCAPE, *WAIT, HOUSES, *WAIT, CREATE, *WAIT, SIDE_OK, *WAIT, ENTER, *WAIT,
             text("Iron Oath"), None, *drag(ICON_THUMB, ICON_PLACE), CREST_OK, *WAIT],
            None,
            extra=["--boneyards-replay", no_side],
            ordered=[
                outside, sides, "Multiplayer screen bymetawarconsole", outside, sides,
                side_request(1),
                "Affiliation changed successfully.", crest,
                "<S:allegiance=H><S:command=create_house>",
            ],
            timeout=90,
        )


def check_creation(command, extra):
    """A player in no house makes a crest and creates a house of honour."""
    crest, notice = "Multiplayer screen byhcrestdialogue", "Multiplayer screen ok"
    open_crest = [*ENTER_HOUSE, CREATE, None]
    slide = [text("Iron Oath"), None, *drag(ICON_THUMB, ICON_PLACE)]
    turn = [SHIELD_LOCK, None, LAST_SHIELD, None]
    create = house_request("<S:allegiance=H><S:command=create_house><S:crest=30fa2b>"
                           "<S:house_name=Iron Oath>")
    check(
        command, NAME,
        [*open_crest, *slide, *turn, SUBMIT, *WAIT,
         CREST_OK, *WAIT, ENTER, None, CREST_OK, *WAIT, ENTER, None, CREST_OK, *WAIT,
         text("For honour"), None, TEXTS_OK, *WAIT, text("A fine house"), None, MORE_TEXTS_OK,
         *WAIT, *WAIT],
        None,
        extra=extra,
        ordered=[
            "Multiplayer screen byhousenonmember",
            crest,
            # The thumb went 88 of its 175 columns, which is icon 74 of 149. The
            # last shield takes two off each part that is not locked: icon 72,
            # and round the range to 13 for the three colours.
            house_request("<S:command=find_house><U:crest_code=dd00d48><S:type=default_crest>"),
            # The server's own crest is the one sent.
            create,
            notice,
            "The crest you have selected is alrealdy reserved. Please select a different one.",
            crest,
            create,
            notice,
            "The house name you have entered is already reserved, please select a different one.",
            crest,
            create,
            "Multiplayer screen byhcreate1dialogue",
            "Multiplayer screen byhcreate2dialogue",
            house_request("<S:command=set_house_info><S:creed=For honour><U:house_id=2b>"),
            "Multiplayer screen byhouseconsole_honor",
            house_request("<S:command=set_house_info><S:house_desc=A fine house>"
                          "<U:house_id=2b>"),
            "War Room: house members 1 (leader oa_check).",
        ],
        timeout=90,
    )

    # The five shields as the dialogue opens, after the drag and after the press on one.
    seen = {}
    for name, steps in {"opened": [], "dragged": slide, "turned": [*slide, *turn]}.items():
        pictures = []
        check(command, NAME, [*open_crest, *steps, None], None, extra=extra, snapshot=True,
              pictures=pictures, timeout=90)
        seen[name] = region_digest(pictures[0], PICTURE_WIDTH, *SHIELDS)
    if len(set(seen.values())) != len(seen):
        sys.exit(f"{NAME}: the shields do not follow the crest: {seen}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file")
    parser.add_argument("--create", required=True,
                        help="Rover replay file of a player who creates a house")
    parser.add_argument("--no-side", required=True,
                        help="Rover replay file of a player who has chosen no side")
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]
    extra = ["--boneyards-replay", args.replay]

    # The menu opens at the pointer, and its fourth line boots the member.
    x, y = row(2)
    boot = [secondary(x, y), None, click(x + 40, y + 72), None, ENTER, *WAIT]
    reject_all = [PENDING, None, ACTION, None, ENTER, *WAIT]
    console = "Multiplayer screen byhouseconsole_honor"
    check(
        command, NAME,
        [*ENTER_HOUSE, ONLINE, None, OVERVIEW, None, MEMBERS, None, click(*row(1)), *WAIT, DOWN,
         *WAIT, *boot, *reject_all, WAR_ROOM, *WAIT, BACK, *WAIT],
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
            "Multiplayer screen rc4line",
            "Multiplayer screen okcancel",
            "Boot User: Carol?",
            console,
            request("Boot", "21"),
            "War Room: house members 5 (leader oa_check).",
            "Multiplayer screen okcancel",
            "Reject everyone who waits for your house?",
            console,
            request("Boot", "37"),
            request("Boot", "42"),
            "War Room: house members 3 (leader oa_check).",
            "Multiplayer screen bymetawarconsole",
            "Multiplayer screen selectgame",
            "War Room: session closed (logout received for user 1).",
        ],
        timeout=90,
    )

    check_invitation(command, extra)
    check_side(command, ["--boneyards-replay", args.no_side])
    check_joining(command, ["--boneyards-replay", args.no_side])
    check_founding(command, args.create)
    check_creation(command, ["--boneyards-replay", args.create])

    # The list as each page shows it, then with a member chosen and the next by a key.
    seen = {}
    contents = {}
    pages = {"overview": [OVERVIEW], "achievements": [click(*row(1)), *WAIT],
             "members": [MEMBERS], "online": [ONLINE],
             "pending": [PENDING], "chosen": [MEMBERS, None, click(*row(1)), *WAIT],
             "next": [MEMBERS, None, click(*row(1)), *WAIT, DOWN, *WAIT]}
    for name, steps in pages.items():
        pictures = []
        check(command, NAME, [*ENTER_HOUSE, *steps, None], None, extra=extra, snapshot=True,
              pictures=pictures, timeout=90)
        seen[name] = region_digest(pictures[0], PICTURE_WIDTH, *LIST)
        if name in ("overview", "achievements"):
            contents[name] = region_digest(pictures[0], PICTURE_WIDTH, 273, 141, 301, 239)
    if contents["overview"] == contents["achievements"]:
        sys.exit(f"{NAME}: the house texts and history show the same page")
    if len(set(seen.values())) != len(seen):
        sys.exit(f"{NAME}: two of the house's lists look the same: {seen}")
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
