#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A player of a live LAN battle queues three buildings with Shift held.

The host and the guest enter the battle from the menus, each presented in a
window on the dummy driver, so the host's game draws the outlines Shift shows.
The host's monarch puts up two walls and then a tower, and both games play on.
Each game records the match, and the two recordings end with the same units: the
finished tower and both monarchs. A finished wall is a part of the map.
"""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

from kingdoms_lan import DRIVERS, addresses, click, fail, live_steps, start

MANY_FRAMES = 10_000_000  # the most --frames takes; the check stops the games itself
LAST_PLAY = 1200  # the frame after which the host stops pressing Play, once both are in
ACT = 1800  # the first frame of the battle's own input
SHIFT = (225, 1073742049)
CTRL, MONARCH = (224, 1073742048), (16, 109)
WALL, TOWER = (32, 405), (224, 405)  # buttons of the monarch's menu
BUILDINGS = [(WALL, (160, 185)), (WALL, (160, 250)), (TOWER, (330, 250))]
EMPTY = (420, 300)  # open ground
TICK = re.compile(r"^Tick (\d+): ", re.M)
BEGUN = re.compile(r"^Construction slot (\d+) (?:ARAWALL|ARAAT) .* at tick (\d+)$", re.M)
BUILD_TICKS = 1000  # more than the tower takes once it is begun
TOWER_HEALTH = 4700  # a finished tower's
UNITS = re.compile(r"^FINAL slot (\d+) (\S+) (.*) health (\d+)$", re.M)
WAIT = 200  # seconds the buildings may take


def key(code, *kinds):
    scancode, keycode = code
    return [{"kind": kind, "scancode": scancode, "keycode": keycode}
            for kind in kinds or ("key_down", "key_up")]  # fmt: skip


def host_steps():
    """Into the battle, then three buildings with Shift held."""
    steps = {frame: events for frame, events in live_steps(True).items() if frame <= LAST_PLAY}
    steps[ACT] = key(CTRL, "key_down") + key(MONARCH) + key(CTRL, "key_up")
    steps[ACT + 30] = key(SHIFT, "key_down")
    for at, (button, site) in enumerate(BUILDINGS):
        steps[ACT + 40 + 40 * at] = click(*button)
        steps[ACT + 55 + 40 * at] = click(*site)[:1]
        steps[ACT + 65 + 40 * at] = click(*site)
        # A secondary click ends the placement, so the next button takes.
        steps[ACT + 72 + 40 * at] = [{**event, "button": "right"} for event in click(*EMPTY)]
    steps[ACT + 200] = key(SHIFT, "key_up")
    return steps


def text_of(path):
    return path.read_text(errors="replace")


def last_tick(path):
    ticks = TICK.findall(text_of(path))
    return int(ticks[-1]) if ticks else 0


def battle(command, scratch):
    """Plays until the tower has had its time; returns both logs."""
    host_address, guest_address = addresses()
    running, paths = [], []
    try:
        for name, steps in (("host", host_steps()), ("join", live_steps(False))):
            environment = {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": host_address}
            if name == "join":
                environment["OA_KINGDOMS_BIND_ADDRESS"] = guest_address
                environment["OA_KINGDOMS_JOIN_ADDRESS"] = host_address
            process, log, path = start(
                command, scratch / name, name, steps, [], environment, frames=MANY_FRAMES
            )
            running.append((process, log))
            paths.append(path)
            deadline = time.monotonic() + 60
            while name == "host" and "Kingdoms host listening" not in text_of(path):
                if process.poll() is not None or time.monotonic() > deadline:
                    fail("the host did not start listening", paths)
                time.sleep(0.1)
        deadline = time.monotonic() + WAIT
        while True:
            begun = BEGUN.findall(text_of(paths[0]))
            if len(begun) == len(BUILDINGS) and min(map(last_tick, paths)) > int(begun[-1][1]) + BUILD_TICKS:
                return paths
            stopped = [process.poll() for process, _log in running]
            if stopped != [None, None]:
                fail(f"a game ended in the battle: {stopped}", paths)
            if time.monotonic() > deadline:
                fail(f"the host began {len(begun)} of {len(BUILDINGS)} buildings in {WAIT} seconds", paths)
            time.sleep(0.2)
    finally:
        for process, log in running:
            process.kill()
            process.wait()
            log.close()


def watched(command, scratch, name, ticks):
    """Plays one game's recording for some ticks."""
    found = list((scratch / name).rglob("*.tkd"))
    if len(found) != 1:
        sys.exit(f"the {name} left {found} as its recordings")
    return subprocess.run(
        [*command, "--headless-check", "--preferences-file", str(scratch / name / "preferences.conf"),
         "--play-demo", str(found[0]), "--match-ticks", str(ticks)],
        env=dict(os.environ, HOME=str(scratch / name), **DRIVERS),
        capture_output=True, text=True, errors="replace", timeout=120, check=False,
    )  # fmt: skip


def recorded_ticks(command, scratch, name):
    """How far a recording goes: asked for more, the game says so."""
    told = re.search(r"The recording ends at tick (\d+)\.", watched(command, scratch, name, MANY_FRAMES).stderr)
    if not told:
        sys.exit(f"the {name}'s recording does not tell its last tick")
    return int(told[1])


def recorded_units(command, scratch, name, ticks):
    """The units one game's recording has at a tick: each one's slot, kind, place and health."""
    result = watched(command, scratch, name, ticks)
    units = UNITS.findall(result.stdout)
    if result.returncode or not units:
        sys.exit(f"the {name}'s recording did not play {ticks} ticks\n{result.stdout[-3000:]}{result.stderr}")
    return units


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    paths = battle(command, args.scratch)
    ticks = min(recorded_ticks(command, args.scratch, name) for name in ("host", "join"))
    host, guest = (recorded_units(command, args.scratch, name, ticks) for name in ("host", "join"))
    if host != guest:
        sys.exit(f"the games ended with different units: {host} and {guest}")
    tower, _tick = BEGUN.findall(text_of(paths[0]))[-1]
    if [(slot, int(health)) for slot, kind, _place, health in host if kind != "ARAKING"] != [(tower, TOWER_HEALTH)]:
        sys.exit(f"the walls and the tower {tower} are not all up: {host}")
    print(f"Kingdoms LAN: {len(BUILDINGS)} queued buildings are up in both games at tick {ticks}")


if __name__ == "__main__":
    main()
