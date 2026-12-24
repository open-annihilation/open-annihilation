#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Kingdoms LAN battles on maps that have a script of their own, and on one that has none.

Three matches run side by side. Every game is a program of its own that clicks
through the installed menus; the host opens Choose Map and goes down the list
with the arrow key.

- Three games play King of the Hill. Choosing the map turns Use Map Script on,
  and a press of Line of Sight, which is out of use beside a script, changes nothing.
  The map gives each player eight men, a flag and no monarch, and a swordsman every
  fourth second while fewer than nine stand in that player's corner.
- Two games play Varro Passage after the host clears the box again: the match
  starts with a monarch for each player, as on any other map.
- Two games stay on Abnar's Terrace, which has no script. The host presses the
  box, and it stays clear.

The check requires, of each match, that every game loads the same rules and
ends with the same units; of the first also that each player has the units the
map's script gives by then, and that every game's recording of it plays to the
same end.
"""

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

from check_native_lan_match import DIGEST, ENDED, TICKS, UNIT, watch
from kingdoms_lan import DRIVERS, HOST_BUTTONS, JOIN_BUTTONS, SEAT, addresses, click, fail, key, start, text_of

RULES = re.compile(r"^Kingdoms battle rules (.+)$", re.M)
SCRIPT = re.compile(r"^Map script: (.+)$", re.M)
SELECTED = re.compile(r"^Selected (.+)\.$", re.M)
TYPE = re.compile(r"^(\w+) ")
MAP_BUTTON, OK_BUTTON = (136, 420), (500, 411)
SCRIPT_BOX = (565, 72)  # Use Map Script, the room's first setting
SIGHT_BOX = (565, 94)  # Line of Sight, out of use beside a map's script
ROOM_RULES = (
    "MonarchDeath 0 StartLocations 1 Mapping 0 LineOfSight 1 CheatCodes 0 Watching 1 MapScript {} "
    "SlowGame 0 CrusadesBalance 0 units 150"
)
DOWN = (81, 1073741905)
HOLD = 900  # frames the first guest waits before it is ready, so that a second can sit down
SEATED = 3  # seconds for the first guest to sit down before the second starts
SPARE = HOLD + 400  # frames a guest has left once it is ready, while the others and the room are not

# Each player's units on King of the Hill after 30 seconds: the nine the map's script file lists for
# every seat, and a swordsman in each fourth second.
HILL_TICKS = 900
HILL_UNITS = {"ARAARCH": 4, "ARAAT": 2, "ARABROAD": 2, "NPCFLAG": 1, "ARASWORD": 7}


def choose(rows, name):
    """The host's steps to a map so many rows below the first, which must be the one named."""
    return [click(*MAP_BUTTON), *([key(DOWN)] * rows), click(*OK_BUTTON)], name


def play(command, scratch, pair, guests, steps, ticks, record=False):
    """Plays one match; returns each game's output and the logs."""
    names = ["host", *(f"guest{number}" for number in range(guests))]
    places = addresses(pair, len(names))
    running, logs = [], []
    try:
        for number, (name, place) in enumerate(zip(names, places)):
            buttons = [click(*button) for button in (JOIN_BUTTONS if number else HOST_BUTTONS)]
            waits = steps if number == 0 else [[]] * HOLD if number == 1 and guests > 1 else []
            environment = {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": place}
            if number:
                environment["OA_KINGDOMS_JOIN_ADDRESS"] = places[0]
            folder = scratch / name
            presses = [*buttons[:-1], *waits, buttons[-1]]
            process, log, path = start(
                command, folder, name, presses,
                ["--seed", "7", "--match-ticks", str(ticks),
                 *(["--net-record", str(folder / "match.tkd")] if record else [])],
                environment, frames=len(presses) + (SPARE if number else 2),
            )  # fmt: skip
            running.append((process, log))
            logs.append(path)
            deadline = time.monotonic() + 120
            while number == 0 and "Kingdoms host listening" not in text_of(path):
                if process.poll() is not None or time.monotonic() > deadline:
                    fail("the host did not start listening", logs)
                time.sleep(0.05)
            if number == 1 and guests > 1:
                time.sleep(SEATED)
        statuses = [process.wait(timeout=300) for process, _log in running]
    except subprocess.TimeoutExpired:
        fail("a game did not finish the match", logs)
    finally:
        for process, log in running:
            if process.poll() is None:
                process.kill()
                process.wait()
            log.close()
    if any(statuses):
        fail(f"the games exited {statuses}", logs)
    texts = [text_of(path) for path in logs]
    for text in texts:
        if TICKS.findall(text)[-1:] != [(str(ticks), str(ticks))]:
            fail(f"a game did not play {ticks} ticks", logs)
    return texts, logs


def units(text):
    """Each player's units at the end by type, known by the player's first slot."""
    final = [(int(slot), TYPE.match(unit)[1]) for slot, unit in UNIT.findall(text)]
    return {
        int(first): Counter(kind for slot, kind in final if int(first) <= slot <= int(last))
        for _seat, _status, _side, first, last, _label in SEAT.findall(text)
    }


def agreed(texts, logs, script, ticks):
    """Requires the same rules and the same units of every game; returns the units' digest."""
    rules = [RULES.findall(text) for text in texts]
    if rules != [[ROOM_RULES.format(script)]] * len(texts):
        fail(f"the games do not all start with Use Map Script {script} and a new room's settings: {rules}", logs)
    digests = [DIGEST.findall(text) for text in texts]
    if any(len(found) != 1 for found in digests) or len({found[0] for found in digests}) != 1:
        fail(f"the games ended with different units: {digests}", logs)
    if not digests[0][0].endswith(f"at tick {ticks}"):
        fail(f"the match did not end at tick {ticks}: {digests[0][0]}", logs)
    return digests[0][0]


def chosen(texts, logs, name):
    if SELECTED.findall(texts[0]) != [name]:
        fail(f"the host chose {SELECTED.findall(texts[0])}, not {name}", logs)


def hill(command, scratch, pair):
    """The script gives three players on three machines the same battle."""
    steps, name = choose(22, "King Of The Hill")
    texts, logs = play(command, scratch, pair, 2, [*steps, click(*SIGHT_BOX)], HILL_TICKS, record=True)
    chosen(texts, logs, name)
    digest = agreed(texts, logs, "1", HILL_TICKS)
    if any(len(SCRIPT.findall(text)) != 1 for text in texts):
        fail("a game did not read the map's script", logs)
    for text in texts:
        held = units(text)
        if len(held) != 3 or any(counts != HILL_UNITS for counts in held.values()):
            fail(f"the script gives each player {HILL_UNITS}, not {held}", logs)
    recordings = {path.stem: scratch / path.stem / "match.tkd" for path in logs}
    replayed, watched = watch(command, scratch, recordings, HILL_TICKS)
    for text, recording in zip(replayed, recordings):
        ended = ENDED.findall(text)
        if len(ended) != 1 or int(ended[0][0]) != HILL_TICKS or DIGEST.findall(text) != [digest]:
            fail(f"{recording}'s recording ended at {ended} with {DIGEST.findall(text)}, not {digest}", watched)
    return f"three machines and their three recordings end with the same units on {name}, {digest}"


def monarchs(texts, logs):
    """Requires one monarch for each player and nothing else."""
    for text in texts:
        held = units(text)
        if len(held) != 2 or any(sum(counts.values()) != 1 for counts in held.values()):
            fail(f"the players do not start with a monarch each: {held}", logs)


def cleared(command, scratch, pair):
    """The host clears the box that choosing the map ticked."""
    steps, name = choose(52, "Varro Passage")
    texts, logs = play(command, scratch, pair, 1, [*steps, click(*SCRIPT_BOX)], 60)
    chosen(texts, logs, name)
    digest = agreed(texts, logs, "0", 60)
    monarchs(texts, logs)
    return f"with the box cleared {name} starts as any other map, {digest}"


def refused(command, scratch, pair):
    """A map without a script leaves the box clear."""
    texts, logs = play(command, scratch, pair, 1, [click(*SCRIPT_BOX)], 60)
    digest = agreed(texts, logs, "0", 60)
    monarchs(texts, logs)
    return f"the box stays clear on a map without a script, {digest}"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    # Three games take the addresses of the pair after their own as well.
    matches = ((hill, 0), (cleared, 2), (refused, 3))
    with ThreadPoolExecutor() as pool:
        running = [pool.submit(match, command, args.scratch / match.__name__, pair) for match, pair in matches]
        for match in running:
            print(match.result())


if __name__ == "__main__":
    main()
