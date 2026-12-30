#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The host of a Kingdoms LAN room puts one of two guests out, and plays the other.

Three games, each a program of its own on the dummy drivers, click through the
installed menus into one battle room. The guests press the names of the others
in it, which does nothing. The host presses the first guest's name and answers
Cancel, then presses it again and answers OK. The guest who was put out reads
the message and answers it, and the host starts the battle with the other one.

The check requires:

- the host is asked twice, and no guest is asked anything;
- after Cancel all three are still in the room. After OK the first guest alone
  is told that it was put out and comes back to the list of games;
- the host and the second guest both see the first one leave, and settle the
  room as two players;
- the battle starts with those two.
"""

import argparse
from pathlib import Path
import re
import shutil
import sys

from kingdoms_lan import DRIVERS, HOST_BUTTONS, JOIN_BUTTONS, SEAT, addresses, click, fail, start, text_of, type_keys
from check_native_lan_captures import start_guest
from check_native_lan_players import MANY_FRAMES, PLAYING, wait_for

SECOND_ROW, THIRD_ROW = (115, 94), (115, 116)  # a machine lists its own player in the first row
CANCEL, OK = (140, 310), (500, 310)
ANSWER = re.compile(r"^Message answer (\d+)$", re.M)
GONE = re.compile(r"^Kingdoms player (\S+) left the room\.$", re.M)
SCREEN = re.compile(r"^OA screen (\S+)$", re.M)
ROOM = re.compile(r"^Kingdoms room abnar's terrace players (\d+)$", re.M)
# Frames at sixty a second, counted by each game from its own start. The guests start after the
# host, so what they do later than the host by these numbers comes later by the clock too. What
# they do before it has fifteen seconds.
NAMES, REFUSE, ACCEPT, READ, PLAY = 300, 1200, 1290, 1440, 1500
ANSWERED = 45  # frames between the question and its answer
SLOW = 240  # seconds to the battle, for a game that draws far fewer frames than sixty


def host_steps():
    """Opens the room, asks twice, and presses Play once a second from then on."""
    return {
        2: click(*HOST_BUTTONS[0]), 5: click(*HOST_BUTTONS[1]), 8: type_keys("\t\thost\tmatch\r"),
        REFUSE: click(*SECOND_ROW), REFUSE + ANSWERED: click(*CANCEL),
        ACCEPT: click(*SECOND_ROW), ACCEPT + ANSWERED: click(*OK),
        **{frame: click(*HOST_BUTTONS[-1]) for frame in range(PLAY, PLAY + 3600, 60)},
    }  # fmt: skip


def guest_steps(others, last):
    """Looks for the host's game, presses the names of the others in the room, and does the steps given."""
    opponent, update, _join, _lamp = JOIN_BUTTONS
    return {
        2: click(*opponent), 5: click(*update),
        **{NAMES + 30 * at: click(*row) for at, row in enumerate(others)}, **last,
    }  # fmt: skip


def problem_of(texts):
    """What is wrong with what the three games printed; empty for nothing."""
    host, out, stays = texts
    if ANSWER.findall(host) != ["2", "1"]:
        return f"the host did not answer Cancel and then OK: {ANSWER.findall(host)}"
    if "Message box okcancel" in out + stays or ANSWER.findall(stays):
        return "a guest was asked or told something it should not be"
    if ANSWER.findall(out) != ["1"] or SCREEN.findall(out)[-1:] != ["selectgame"]:
        return f"the guest who was put out did not come back to the games: {SCREEN.findall(out)}"
    for name, text in (("host", host), ("second guest", stays)):
        if GONE.findall(text) != ["first"]:
            return f"the {name} saw other players leave than the first guest: {GONE.findall(text)}"
        if ROOM.findall(text) != ["2"]:
            return f"the {name} settled a room of other than two players: {ROOM.findall(text)}"
        if len(SEAT.findall(text)) != 2:
            return f"the {name} placed other than two players: {SEAT.findall(text)}"
    return ""


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    host_address, *guest_addresses = addresses(count=3)
    plans = (
        ("host", host_steps(), host_address, "Kingdoms host listening"),
        ("first", guest_steps([SECOND_ROW], {READ: click(*OK)}), guest_addresses[0], None),
        ("second", guest_steps([SECOND_ROW, THIRD_ROW], {READ: click(*JOIN_BUTTONS[-1])}), guest_addresses[1], None),
    )
    games, paths = [], []
    try:
        for name, steps, address, listening in plans:
            launch, named = (start, {}) if listening else (start_guest, {"player": name})
            process, log, path = launch(
                command, args.scratch / name, name, steps, [],
                {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": address, "OA_KINGDOMS_JOIN_ADDRESS": host_address},
                frames=MANY_FRAMES, **named,
            )  # fmt: skip
            games.append((process, log))
            paths.append(path)
            # The first guest has its row before the second one comes, so the host presses the right name.
            seated = listening or "Kingdoms local "
            if not wait_for(lambda path=path, seated=seated: seated in text_of(path), 60, [process]):
                fail(f"{name} did not reach the room", paths)
        processes = [process for process, _log in games]
        for path in (paths[0], paths[2]):
            if not wait_for(lambda path=path: PLAYING.search(text_of(path)), SLOW, processes):
                fail(problem_of([text_of(path) for path in paths]) or f"{path.stem} did not reach the battle", paths)
        if problem := problem_of([text_of(path) for path in paths]):
            fail(problem, paths)
        print("Kingdoms room of three: the host put the first guest out and played the second")
    finally:
        for process, log in games:
            process.kill()
            process.wait()
            log.close()


if __name__ == "__main__":
    main()
