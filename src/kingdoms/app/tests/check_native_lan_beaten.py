#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The player who is left in a match on fixed steps wins it, whoever hosted.

Four matches, each a host and a guest that enter one Kingdoms LAN battle from
the installed menus. One of the two seats a computer player and goes before
the match is over: the host in two of them, and the guest in the others. It
goes in one of two ways:

- beaten: it selects its own monarch and orders it to destroy itself. It is
  defeated at the first look at the result, in tick 900, while its computer
  player still stands. It plays on for the 120 ticks that "Defeat" stands
  over the battle, and leaves;
- gone: it plays 300 ticks of the match and leaves with every unit standing.

The check requires, of each match:

- a beaten game prints "Defeat" and one that is gone prints no result;
- the other game prints "Victory", and no "Defeat";
- it drops nobody before they have left, and a player who is gone is dropped
  with its computer within two seconds of play;
- both games end by themselves, without an error.

Two more matches, each lost by one of the two in the same way, are stopped
100 ticks after the defeat, while the word still stands over the battle. Both
games must have played every tick and hold the same units in the same places.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import re
import shutil
import sys

from check_native_lan_captures import DESTRUCT, MONARCH, with_ctrl
from kingdoms_lan import fail, play

RESULT = re.compile(r"^(Victory|Defeat) at tick (\d+)\.$", re.M)
DROPPED = re.compile(r"^Kingdoms dropped player (.+) at tick (\d+)\.$", re.M)
SEATED = re.compile(r"^Kingdoms computer (.+) id \d+ seated$", re.M)
RAN = re.compile(r"^Ticks run: (\d+) of \d+\.$", re.M)
UNITS = re.compile(r"^Unit digest [0-9a-f]+ of (\d+) units at tick (\d+)\.$", re.M)
DEFEAT = 900  # the tick of the first look at the result
WAIT = 120  # ticks a decided match plays on for; a frame can hold one more
UNDER = DEFEAT + 100  # a tick under the word
TICKS = 2400  # the match would go on for as long as this
GONE = 300  # the ticks a player plays who leaves with its units standing
SOON = 60  # ticks from a player's last one to its drop
NAMES = {"host": "Host", "join": "Join"}


STEPS = [{"tick": 30, "events": with_ctrl(MONARCH)}, {"tick": 40, "events": with_ctrl(DESTRUCT)}]


def agree(command, scratch, loser, pair):
    """Stops a match under the loser's "Defeat"; returns the number of units both games hold."""
    texts, logs = play(
        command, scratch, lambda _folder, _name: ["--seed", "7", "--match-ticks", str(UNDER)],
        tuple(STEPS if name == loser else None for name in NAMES), computers=(loser,), pair=pair,
    )  # fmt: skip
    lost = texts[list(NAMES).index(loser)]
    if RESULT.findall(lost) != [("Defeat", str(DEFEAT))]:
        fail(f"{loser} under the word: it ended with {RESULT.findall(lost)}", logs)
    units = [UNITS.search(text) for text in texts]
    if not all(units) or units[0][0] != units[1][0] or int(units[0][2]) != UNDER:
        fail(f"{loser} under the word: the games hold {[found and found[0] for found in units]}", logs)
    return int(units[0][1])


def match(command, scratch, loser, way, pair):
    """Plays one match that the loser leaves; returns the tick it left at and the tick of the victory."""

    def arguments(_folder, name):
        return ["--seed", "7", "--match-ticks", str(GONE if (name, way) == (loser, "gone") else TICKS)]

    texts, logs = play(
        command, scratch, arguments,
        tuple(STEPS if (name, way) == (loser, "beaten") else None for name in NAMES),
        computers=(loser,), pair=pair,
    )  # fmt: skip
    case = f"{loser} {way}"
    lost, won = texts if loser == "host" else reversed(texts)
    results = [RESULT.findall(text) for text in (lost, won)]
    expected = [["Defeat"] if way == "beaten" else [], ["Victory"]]
    if [[name for name, _tick in found] for found in results] != expected:
        fail(f"{case}: it and the other game ended with {results}", logs)
    left = int(RAN.search(lost)[1])
    waited = left - int(results[0][0][1]) if way == "beaten" else left - GONE
    if waited not in ((WAIT, WAIT + 1) if way == "beaten" else (0,)):
        fail(f"{case}: it left at tick {left}", logs)
    seated = SEATED.findall(lost)
    dropped = {name: int(tick) for name, tick in DROPPED.findall(won)}
    # A beaten game's last records can tell the other one of every unit's death. Nobody is left to drop then.
    if len(seated) != 1 or (set(dropped) != {NAMES[loser], *seated} and (way == "gone" or dropped)):
        fail(f"{case}: the other game dropped {dropped}, not {NAMES[loser]} and {seated}", logs)
    if not all(left < tick <= left + SOON for tick in dropped.values()):
        fail(f"{case} at tick {left}: the other game dropped them at {dropped}", logs)
    return left, int(results[1][0][1])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    cases = list(product(NAMES, ("beaten", "gone")))
    # Only Linux gives each game an address of its own.
    with ThreadPoolExecutor(len(cases) + len(NAMES) if sys.platform.startswith("linux") else 1) as pool:
        runs = [pool.submit(match, command, args.scratch / f"{loser}-{way}", loser, way, pair)
                for pair, (loser, way) in enumerate(cases)]  # fmt: skip
        under = [pool.submit(agree, command, args.scratch / f"{loser}-under", loser, len(cases) + pair)
                 for pair, loser in enumerate(NAMES)]  # fmt: skip
        for (loser, way), run in zip(cases, runs, strict=True):
            left, victory = run.result()
            print(f"Kingdoms LAN match, {loser} {way} at tick {left}: the other player won at tick {victory}")
        for loser, run in zip(NAMES, under, strict=True):
            print(f"Kingdoms LAN match, {loser} beaten: both games hold the same {run.result()} units at tick {UNDER}")


if __name__ == "__main__":
    main()
