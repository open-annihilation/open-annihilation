#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Two games enter one Kingdoms LAN battle, and each seats a computer player.

Each game is a program of its own that clicks through the installed menus. The
guest clicks the name of the empty third row and says that it is ready; the
host then clicks the name of the fourth row and starts the match at once.

The check requires:

- both games seat the same four players, by name and session id, with four
  colours, in two machine groups: each game's player and the computer it runs;
- each game runs its own computer ("computer") and mirrors the other two
  players ("remote"), and both games place every player at the same start;
- by the end each computer has built something, and the two games hold the
  same units, by slot and type, of all four players.
"""

import argparse
from pathlib import Path
import re
import shutil
import sys

from kingdoms_lan import SEAT, fail, play

TICKS = re.compile(r"^Ticks run: (\d+) of (\d+)\.$", re.M)
FINAL = re.compile(r"^FINAL slot (\d+) (\S+) ", re.M)
SEATED = re.compile(r"^Kingdoms computer (.+) id (\d+) seated$", re.M)
ROOM = re.compile(r"^Kingdoms room .+ players (\d+)$", re.M)
ROSTER = re.compile(r"^Kingdoms seat \d+ (.+) id (\d+) host \d colour (\d+) group (\d+) ready \d$", re.M)
PLAYERS = 4


def roster(text):
    """The players of the last room this game settled, as (name, id, colour, group) rows."""
    last = [match for match in ROOM.finditer(text) if match[1] == str(PLAYERS)]
    return sorted(ROSTER.findall(text, last[-1].end())) if last else []


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--ticks", type=int, default=2400)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    texts, logs = play(
        command, args.scratch, lambda _folder, _name: ["--seed", "7", "--match-ticks", str(args.ticks)],
        computers=("host", "join"),
    )
    for text in texts:
        ran = TICKS.findall(text)
        if not ran or ran[-1] != (str(args.ticks), str(args.ticks)):
            fail(f"a game did not play {args.ticks} ticks", logs)

    rosters = [roster(text) for text in texts]
    if len(rosters[0]) != PLAYERS or rosters[0] != rosters[1]:
        fail(f"the games seated different players: {rosters}", logs)
    if len({colour for _name, _id, colour, _group in rosters[0]}) != PLAYERS:
        fail(f"two players share a colour: {rosters[0]}", logs)
    groups = {player: group for _name, player, _colour, group in rosters[0]}
    people = {player: group for name, player, _colour, group in rosters[0] if name in ("Host", "Join")}
    seated = [SEATED.findall(text) for text in texts]
    for (name, own), found in zip((("Host", texts[0]), ("Join", texts[1])), seated):
        if len(found) != 1:
            fail(f"{name} did not seat one computer player: {found}", logs)
        player = next(row[1] for row in rosters[0] if row[0] == name)
        if groups[found[0][1]] != groups[player]:
            fail(f"{name} and its computer player are in different groups: {rosters[0]}", logs)
        statuses = sorted(status for _seat, status, *_rest in SEAT.findall(own))
        if statuses != ["computer", "local", "remote", "remote"]:
            fail(f"{name} runs other players than its own and its computer: {statuses}", logs)
    if len(set(people.values())) != 2:
        fail(f"the two machines share a group: {rosters[0]}", logs)

    places = [
        {f"{first}-{last}": label for _seat, _status, _side, first, last, label in SEAT.findall(text)} for text in texts
    ]
    if places[0] != places[1] or len(set(places[0].values())) != PLAYERS:
        fail(f"the games placed the players at different starts: {places}", logs)

    units = [dict(FINAL.findall(text)) for text in texts]
    if units[0] != units[1]:
        apart = sorted(set(units[0].items()) ^ set(units[1].items()))
        fail(f"the games ended with different units: {apart}", logs)
    built = []
    for text in texts:
        for _seat, status, _side, first, last, _label in SEAT.findall(text):
            if status == "computer":
                built.append(sum(int(first) <= int(slot) <= int(last) for slot in units[0]) - 1)
    if len(built) != 2 or min(built) < 1:
        fail(f"a computer player built nothing: {built}", logs)
    print(
        f"Kingdoms LAN match with computers: both games played {args.ticks} ticks with four players, "
        f"the computers built {built[0]} and {built[1]} units, and both games ended with the same {len(units[0])}"
    )


if __name__ == "__main__":
    main()
