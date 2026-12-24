#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The player who is left in a match on fixed steps wins it, whoever hosted.

Four matches, each a host and a guest that enter one Kingdoms LAN battle from
the installed menus. One of the two seats a computer player and goes before
the match is over: the host in two of them, and the guest in the others. It
goes in one of two ways:

- beaten: it selects its own monarch and orders it to destroy itself. Its
  match ends with its defeat at the first look at the result, in tick 900,
  while its computer player still stands;
- gone: it plays 300 ticks of the match and leaves with every unit standing.

The check requires, of each match:

- a beaten game prints "Defeat" and one that is gone prints no result;
- the other game prints "Victory", and no "Defeat";
- it drops nobody before they have left, and a player who is gone is dropped
  with its computer within two seconds of play;
- both games end by themselves, without an error.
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
TICKS = 2400  # the match would go on for as long as this
GONE = 300  # the ticks a player plays who leaves with its units standing
SOON = 60  # ticks from a player's last one to its drop
NAMES = {"host": "Host", "join": "Join"}


def match(command, scratch, loser, way, pair):
    """Plays one match that the loser leaves; returns the tick it left at and the tick of the victory."""
    steps = [{"tick": 30, "events": with_ctrl(MONARCH)}, {"tick": 40, "events": with_ctrl(DESTRUCT)}]

    def arguments(_folder, name):
        return ["--seed", "7", "--match-ticks", str(GONE if (name, way) == (loser, "gone") else TICKS)]

    texts, logs = play(
        command, scratch, arguments,
        tuple(steps if (name, way) == (loser, "beaten") else None for name in NAMES),
        computers=(loser,), pair=pair,
    )  # fmt: skip
    case = f"{loser} {way}"
    lost, won = texts if loser == "host" else reversed(texts)
    results = [RESULT.findall(text) for text in (lost, won)]
    expected = [["Defeat"] if way == "beaten" else [], ["Victory"]]
    if [[name for name, _tick in found] for found in results] != expected:
        fail(f"{case}: it and the other game ended with {results}", logs)
    left = int(results[0][0][1]) if way == "beaten" else GONE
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
    with ThreadPoolExecutor(len(cases) if sys.platform.startswith("linux") else 1) as pool:
        runs = [pool.submit(match, command, args.scratch / f"{loser}-{way}", loser, way, pair)
                for pair, (loser, way) in enumerate(cases)]  # fmt: skip
        for (loser, way), run in zip(cases, runs, strict=True):
            left, victory = run.result()
            print(f"Kingdoms LAN match, {loser} {way} at tick {left}: the other player won at tick {victory}")


if __name__ == "__main__":
    main()
