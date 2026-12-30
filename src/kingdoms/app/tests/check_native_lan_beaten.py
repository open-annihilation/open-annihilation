#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Kingdoms players on fixed steps play on when another machine leaves.

Six matches, each a host and a guest that enter one Kingdoms LAN battle from
the installed menus. One of the two seats a computer player and goes before
the match is over: the host in three of them, and the guest in the others. It
goes in one of three ways:

- beaten: it selects its own monarch and orders it to destroy itself. It is
  defeated at the first look at the result, in tick 900, while its computer
  player still stands. It plays on for the 120 ticks that "Defeat" stands
  over the battle, and leaves;
- hurried: it is beaten in the same way and presses Escape ten ticks later,
  which ends the wait there;
- gone: it plays 300 ticks of the match and leaves with every unit standing.

The check requires, of each match:

- a beaten or hurried game prints "Defeat" and one that is gone prints no result;
- the other game prints "Victory", and no "Defeat";
- it drops nobody before they have left, and a player who is gone is dropped
  with its computer within two seconds of play;
- both games end by themselves, without an error.

A host with a computer player also goes silent. The guest waits for the
countdown, removes both players and plays on to victory. With two guests,
both must play on together after the same interruption. In rooms of three
and eight the host leaves after 300 ticks. The survivors must agree on the
new host, exchange updates and end with the same surviving monarchs.

A winner presses Escape immediately after Victory and sees no further tick.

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
import time

from check_native_lan_captures import DESTRUCT, MONARCH, with_ctrl
from check_native_lan_failure import COUNT, COUNTDOWN, OPTIONS, SLACK, TIMEOUT, wait_for
from check_native_lan_match import RECEIVED, SENT, UNIT, updates_at
from check_native_lan_players import HOST, LOCAL, PLAY_ON
from check_native_map_scripts import agreed, choose, chosen
from kingdoms_lan import SEAT, fail, fixed_games, key, play, text_of

# The English battle messages choose one of four notices.
HOST_NOTICE = re.compile(r"^Chat Host (?:is no more|has fallen|has been defeated|has been vanquished)\.$", re.I | re.M)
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
FINISH = 700  # a common tick at least ten seconds of play after the drop
NAMES = {"host": "Host", "join": "Join"}


STEPS = [{"tick": 30, "events": with_ctrl(MONARCH)}, {"tick": 40, "events": with_ctrl(DESTRUCT)}]
HURRY = 10  # ticks under the word before a player in a hurry presses Escape
ESCAPE = key((41, 27))
# The keys of a tick come before it runs.
BEATEN = {"beaten": STEPS, "hurried": [*STEPS, {"tick": DEFEAT + HURRY + 1, "events": ESCAPE}]}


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
        tuple(BEATEN.get(way) if name == loser else None for name in NAMES),
        computers=(loser,), pair=pair,
    )  # fmt: skip
    case = f"{loser} {way}"
    lost, won = texts if loser == "host" else reversed(texts)
    results = [RESULT.findall(text) for text in (lost, won)]
    expected = [["Defeat"] if way in BEATEN else [], ["Victory"]]
    if [[name for name, _tick in found] for found in results] != expected:
        fail(f"{case}: it and the other game ended with {results}", logs)
    left = int(RAN.search(lost)[1])
    waited = left - (int(results[0][0][1]) if way in BEATEN else GONE)
    if waited not in {"beaten": (WAIT, WAIT + 1), "hurried": (HURRY,), "gone": (0,)}[way]:
        fail(f"{case}: it left at tick {left}", logs)
    seated = SEATED.findall(lost)
    dropped = {name: int(tick) for name, tick in DROPPED.findall(won)}
    # A beaten game's last records can tell the other one of every unit's death. Nobody is left to drop then.
    if len(seated) != 1 or (set(dropped) != {NAMES[loser], *seated} and (way == "gone" or dropped)):
        fail(f"{case}: the other game dropped {dropped}, not {NAMES[loser]} and {seated}", logs)
    if not all(left < tick <= left + SOON for tick in dropped.values()):
        fail(f"{case} at tick {left}: the other game dropped them at {dropped}", logs)
    return left, int(results[1][0][1])


def handover_problem(text, heir, departed):
    """What went wrong on one guest, or nothing if it saw the departure and agreed on the host."""
    notices = HOST_NOTICE.findall(text)
    if len(notices) != 1:
        return f"saw host notices {notices}"
    dropped = DROPPED.findall(text)
    if sorted(name for name, _ in dropped) != sorted(departed):
        return f"dropped {dropped} instead of {departed}"
    # The departing computer can have the highest id until its own seat goes.
    elected = HOST.findall(text)
    local = LOCAL.search(text)[1]
    if not elected or elected[-1][0] != heir or bool(elected[-1][1]) != (local == heir):
        return f"named {elected} as host instead of {heir}"
    return ""


def continued(texts, logs, departed):
    """Every surviving machine must still exchange updates and hold each guest's monarch."""
    guests = texts[1:]
    heir = str(max(int(LOCAL.search(text)[1]) for text in guests))
    digest = agreed(guests, logs, "0", FINISH)
    # Each guest owns one range of slots, the same on every machine.
    survivors = [(int(first), int(last)) for text in guests
                 for _, status, _, first, last, _ in SEAT.findall(text) if status == "local"]
    if len(survivors) != len(guests) or len(set(survivors)) != len(guests):
        fail(f"guests did not start with distinct slots: {survivors}", logs)
    drops = []
    for path, text in zip(logs[1:], guests, strict=True):
        problem = handover_problem(text, heir, departed)
        if problem:
            fail(f"{path.stem} {problem}", logs)
        last_drop = list(DROPPED.finditer(text))[-1]
        drops.append(int(last_drop[2]))
        if len(departed) == 1 and not GONE < drops[-1] <= GONE + SOON:
            fail(f"{path.stem} dropped the host at tick {drops[-1]} after it left at {GONE}", logs)
        if RESULT.search(text) or RAN.findall(text) != [str(FINISH)] or drops[-1] + PLAY_ON > FINISH:
            fail(f"{path.stem} did not play on after tick {drops[-1]}", logs)
        later = text[last_drop.end():]
        sent = updates_at(SENT.findall(later), FINISH)
        received = updates_at(RECEIVED.findall(later), FINISH)
        if not sent or received != len(guests) - 1:
            fail(f"{path.stem} updates at tick {FINISH}: sent {sent}, received {received}", logs)
        slots = [int(slot) for slot, _ in UNIT.findall(text)]
        if len(slots) != len(guests) or any(sum(a <= slot <= b for slot in slots) != 1 for a, b in survivors):
            fail(f"{path.stem} held slots {slots} for survivors {survivors}", logs)
    print(f"Kingdoms LAN, {len(texts)} machines: {HOST_NOTICE.search(guests[0])[0]} "
          f"All guests dropped {departed} at ticks {drops}, elected {heir}, exchanged updates "
          f"and agreed on {digest}")


def host_leaves(command, scratch, pair, players):
    """A host plays fewer fixed steps than its guests and leaves with its units standing."""
    steps, name = choose(2, "Angvir's Maze") if players == 8 else ([], None)
    def arguments(_folder, game):
        return ["--seed", "7", "--match-ticks", str(GONE if game == "host" else FINISH)]

    texts, logs = play(command, scratch, arguments, room=(steps, None), pair=pair, guests=players - 1)
    if name:
        chosen(texts, logs, name)
    if RAN.findall(texts[0]) != [str(GONE)] or RESULT.search(texts[0]):
        fail(f"the host did not leave at tick {GONE}", logs)
    continued(texts, logs, ["Host"])


def silent_host(command, scratch, pair, guests=1):
    """A fixed step must not end the match before the silent host's countdown finishes."""
    ticks = TICKS if guests == 1 else FINISH
    with fixed_games(
        command, scratch, lambda _folder, _name: ["--seed", "7", "--match-ticks", str(ticks)],
        computers=("host",), pair=pair, guests=guests, options=OPTIONS,
    ) as (games, logs):
        host = games[0]
        update = re.compile(r"^Kingdoms received frame [0-9a-f]{8}2c", re.M)
        if not wait_for(lambda: all(update.search(text_of(path)) for path in logs), 90, host):
            fail("not every machine reached play", logs)
        host.kill()
        host.wait()
        began = time.monotonic()
        waited = TIMEOUT + COUNTDOWN
        if not wait_for(lambda: all(DROPPED.search(text_of(path)) for path in logs[1:]),
                        waited + 3 * SLACK, games[1]):
            fail("a guest stopped or never dropped the silent host", logs)
        elapsed = time.monotonic() - began
        statuses = [guest.wait(timeout=90) for guest in games[1:]]
        texts = [text_of(path) for path in logs]
        if abs(elapsed - waited) > SLACK or not all(COUNT.search(text) for text in texts[1:]):
            fail(f"silent host: wrong countdown, dropped after {elapsed:.1f}s", logs)
        seats = SEATED.findall(texts[0])
        if len(seats) != 1 or any(statuses):
            fail(f"silent host: computers {seats}, guests exited {statuses}", logs)
        if guests > 1:
            print(f"Kingdoms LAN: {guests} guests waited {elapsed:.1f}s for the silent host")
            continued(texts, logs, ["Host", *seats])
            return
        text = texts[1]
        if "Victory at tick " not in text or len(HOST_NOTICE.findall(text)) != 1:
            fail("silent host: missing notice or victory", logs)
        if sorted(name for name, _ in DROPPED.findall(text)) != sorted(["Host", *seats]):
            fail("the guest did not remove the host and its computer", logs)
        print(f"Kingdoms LAN match: {HOST_NOTICE.search(text)[0]} Computer gone, guest won after a {elapsed:.1f}s wait")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    # With only the two monarchs, the first result decides both seats.
    texts, logs = play(
        command, args.scratch / "winner", lambda *_: ["--seed", "7", "--match-ticks", str(TICKS)],
        (STEPS, [{"tick": DEFEAT + 1, "events": ESCAPE}]),
    )
    if (RESULT.findall(texts[0]) != [("Defeat", str(DEFEAT))]
            or RESULT.findall(texts[1]) != [("Victory", str(DEFEAT))]
            or RAN.findall(texts[1]) != [str(DEFEAT)]):
        fail("Escape after Victory did not end the winner's wait on the deciding tick", logs)
    print(f"Kingdoms LAN: Escape after Victory ended play at tick {DEFEAT}")
    cases = list(product(NAMES, (*BEATEN, "gone")))
    # Only Linux gives each game an address of its own.
    with ThreadPoolExecutor(len(cases) + len(NAMES) + 1 if sys.platform.startswith("linux") else 1) as pool:
        pair = len(cases) + len(NAMES)
        silent = pool.submit(silent_host, command, args.scratch / "silent", pair)
        interrupted = pool.submit(silent_host, command, args.scratch / "silent-three", pair + 1, 2)
        runs = [pool.submit(match, command, args.scratch / f"{loser}-{way}", loser, way, pair)
                for pair, (loser, way) in enumerate(cases)]  # fmt: skip
        under = [pool.submit(agree, command, args.scratch / f"{loser}-under", loser, len(cases) + pair)
                 for pair, loser in enumerate(NAMES)]  # fmt: skip
        # Three machines take two pairs of addresses, eight take four.
        three = pool.submit(host_leaves, command, args.scratch / "three", pair + 3, 3)
        eight = pool.submit(host_leaves, command, args.scratch / "eight", pair + 5, 8)
        for (loser, way), run in zip(cases, runs, strict=True):
            left, victory = run.result()
            print(f"Kingdoms LAN match, {loser} {way} at tick {left}: the other player won at tick {victory}")
        for loser, run in zip(NAMES, under, strict=True):
            print(f"Kingdoms LAN match, {loser} beaten: both games hold the same {run.result()} units at tick {UNDER}")

        failures = []
        for name, run in (("silent pair", silent), ("silent three", interrupted), ("three", three), ("eight", eight)):
            try:
                run.result()
            except SystemExit as error:
                failures.append(f"{name}: {error}")
        if failures:
            sys.exit("\n".join(failures))


if __name__ == "__main__":
    main()
