#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Three and four games share one live Kingdoms LAN battle, and its host leaves.

Each game is a program of its own, presented in a window on the dummy driver,
so each match runs on its own clock. A host and its guests enter one battle
room from the installed menus: every guest presses Play once, after every
guest has had time to take its seat, and the host presses Play once a second
from then on. On Linux each game binds an
address of its own in 127.0.0.0/8, and the rooms play at the same time.

In a room of three and a room of four the host's window is closed. In another
room of three its process is killed, so it never says that it goes. The others
of that room wait for it as long as the option allows and then count down 20
seconds, as the original's players do.

The check requires, of each room:

- every game seats every player ("Kingdoms room abnar's terrace players N"),
  loads the mission and prints the same start assignment, the line
  "Kingdoms loaded" with each seat's acknowledgement and start, the host's
  first and the others in player id order;
- every game places every player, at a different start for each, and every
  game agrees on each player's start, known by the player's unit slots;
- every game reaches the battle;
- once the host's window is closed, its game leaves the session. Every other
  game drops the host's player, at once or after the wait for a killed host,
  and names the same new host: the
  remaining player with the highest player id, as the game's own hand-over
  picks it, which that player's game, and only that one, says is itself;
- a closing host's last words are the end of its own monarch, record 0x09
  with no killer and the original's removal kind, as in the captures of the
  original. Every remaining game tells the others that the host has left, record
  0x19 with the host's id and reason 1, or reason 6 for one that fell silent;
- every remaining game plays on, 300 ticks past the drop, ten seconds of play.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import shutil
import signal
import sys
import time

from check_native_lan_captures import start_guest
from kingdoms_lan import DRIVERS, SEAT, addresses, live_steps, start, text_of

PLAYING = re.compile(r"^Network battle at tick (\d+)", re.M)
ROOM = re.compile(r"^Kingdoms room abnar's terrace players (\d+)$", re.M)
LOADED = re.compile(r"^Kingdoms loaded ((?:\d+ )+)starts((?: \d+)+)$", re.M)
LOCAL = re.compile(r"^Kingdoms local (\d+) remote (\d+)$", re.M)
REMOVED = re.compile(r"^Kingdoms sent frame [0-9a-f]{8}[0-9a-f]*09[0-9a-f]{4}ffffffff000000a0", re.M)
DROPPED = re.compile(r"^Kingdoms dropped player (.+) at tick (\d+)\.$", re.M)
HOST = re.compile(r"^Kingdoms host is now .+ id (\d+)(, this machine)?\.$", re.M)
TICK = re.compile(r"^Tick (\d+): ", re.M)
TRAFFIC = re.compile(r"^Kingdoms (sent|received) frame ")
GUESTS = ["guesta", "guestb", "guestc"]  # the folders of each room's guests
READY = 900  # the guests' one press, fifteen seconds in, once every guest is seated
PLAY_ON = 300  # ticks every remaining game plays past the drop
TIMEOUT = 30  # the option's shortest wait for a silent player, in seconds
COUNTDOWN = 20  # seconds the window counts down before the player is dropped
SLACK = 6  # seconds allowed for a busy machine
OPTIONS = f'"GameOptions\\\\MultiTimeOutSecs" "{TIMEOUT}"\n'
LEFT, SILENT = "01", "06"  # why a player was dropped
MANY_FRAMES = 10_000_000  # the most --frames takes; the check stops the games itself


def wait_for(found, seconds, processes):
    """Polls until found() is true; false when the time runs out or a game has stopped."""
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if found():
            return True
        if any(process.poll() is not None for process in processes):
            return found()
        time.sleep(0.1)
    return False


def address(room, game):
    """Each game's address: one of its own in 127.0.0.0/8 on Linux, elsewhere the check's."""
    if not sys.platform.startswith("linux"):
        return addresses()[0]
    pid = os.getpid()
    return f"127.{101 + 10 * room + game}.{(pid >> 8) & 255}.{pid & 255}"


def shown(text, count=60):
    """The lines of a log from the room on, without traffic and without repeats."""
    lines = text.splitlines()
    begun = next((at for at, line in enumerate(lines) if ROOM.match(line)), 0)
    kept = []
    for line in lines[begun:]:
        if not TRAFFIC.match(line) and (not kept or kept[-1] != line):
            kept.append(line)
    return kept[:count]


def problem_of(paths, killed):
    """What is wrong with one room's games, empty for nothing; the host's log is first."""
    texts = [text_of(path) for path in paths]
    count = len(paths)
    for path, text in zip(paths, texts):
        if ROOM.findall(text) != [str(count)]:
            return f"{path.stem} did not seat {count} players: {ROOM.findall(text)}"
    loaded = [LOADED.findall(text) for text in texts]
    if any(len(found) != 1 for found in loaded) or any(found != loaded[0] for found in loaded):
        return f"the games printed different start assignments: {loaded}"
    acks, starts = loaded[0][0][0].split(), loaded[0][0][1].split()
    if len(acks) != count or len(starts) != count or acks != ["1"] * count or len(set(starts)) != count:
        return f"the start assignment does not give every player a start of its own: {loaded[0]}"
    places = []
    for path, text in zip(paths, texts):
        seats = SEAT.findall(text)
        if len(seats) != count:
            return f"{path.stem} placed {len(seats)} players, not {count}"
        place = {f"{first}-{last}": label for _seat, _status, _side, first, last, label in seats}
        if sorted(place.values()) != sorted(f"StartPos{int(start) + 1}" for start in starts):
            return f"{path.stem} placed the players at other starts: {place}"
        places.append(place)
    if any(place != places[0] for place in places):
        return f"the games placed the players at different starts: {places}"
    guests = texts[1:]
    ids = [int(LOCAL.search(text)[1]) for text in guests]
    heir = str(max(ids))
    if not killed and not REMOVED.search(texts[0]):
        return "the host left without the end of its monarch"
    gone = int(LOCAL.search(texts[0])[1]).to_bytes(4, "little").hex()
    left = re.compile(f"^Kingdoms sent frame [0-9a-f]{{8}}[0-9a-f]*19{gone}{SILENT if killed else LEFT}", re.M)
    for path, text, own in zip(paths[1:], guests, ids):
        dropped = DROPPED.findall(text)
        if [name for name, _tick in dropped] != ["host"]:
            return f"{path.stem} did not drop the host alone: {dropped}"
        if not left.search(text):
            return f"{path.stem} did not tell the others that player {gone} left"
        named = HOST.findall(text)
        if [player for player, _mine in named] != [heir]:
            return f"{path.stem} named {named} the new host, not {heir}, the highest player id of {ids}"
        if bool(named[0][1]) != (str(own) == heir):
            return f"{path.stem}, player {own}, is wrong about whether it hosts now: {named}"
        ticks = [int(tick) for tick in TICK.findall(text)]
        if not ticks or ticks[-1] < int(dropped[0][1]) + PLAY_ON:
            return f"{path.stem} did not play {PLAY_ON} ticks past the drop at {dropped[0][1]}: {ticks[-3:]}"
    return ""


def room(command, scratch, number, count, killed):
    """Plays one room of count games until the host has gone and the others have played on."""
    folders = [scratch / "host", *(scratch / name for name in GUESTS[: count - 1])]
    host_address = address(number, 0)
    games, paths = [], []
    try:
        host, host_log, host_path = start(
            command, folders[0], "host", live_steps(True, ready=READY), [],
            {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": host_address}, frames=MANY_FRAMES, options=OPTIONS,
        )  # fmt: skip
        games.append((host, host_log))
        paths.append(host_path)
        if not wait_for(lambda: "Kingdoms host listening" in text_of(host_path), 60, [host]):
            return "the host did not start listening", paths
        for game, folder in enumerate(folders[1:], 1):
            guest, guest_log, guest_path = start_guest(
                command, folder, folder.name, live_steps(False, ready=READY), [],
                {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": address(number, game),
                 "OA_KINGDOMS_JOIN_ADDRESS": host_address},
                frames=MANY_FRAMES, options=OPTIONS,
            )  # fmt: skip
            games.append((guest, guest_log))
            paths.append(guest_path)
        processes = [process for process, _log in games]
        for path in paths:
            if not wait_for(lambda path=path: PLAYING.search(text_of(path)), 150, processes):
                return f"{path.stem} did not reach the battle", paths
        time.sleep(2)
        host.send_signal(signal.SIGKILL if killed else signal.SIGTERM)
        host.wait()
        gone = time.monotonic()
        others = processes[1:]

        def played_on():
            for path in paths[1:]:
                text = text_of(path)
                dropped = DROPPED.search(text)
                ticks = TICK.findall(text)
                if not dropped or not ticks or int(ticks[-1]) < int(dropped[2]) + PLAY_ON:
                    return False
            return True

        if killed:
            wait = TIMEOUT + COUNTDOWN
            if not wait_for(lambda: any(DROPPED.search(text_of(path)) for path in paths[1:]), wait + SLACK, others):
                return f"nobody dropped the silent host {wait} seconds after its last word", paths
            if time.monotonic() - gone < wait - SLACK:
                return f"the silent host was dropped after {time.monotonic() - gone:.0f} seconds, not {wait}", paths
        if not wait_for(played_on, 60, others):
            return problem_of(paths, killed) or "the other games did not play on", paths
        return problem_of(paths, killed), paths
    finally:
        for process, log in games:
            process.kill()
            process.wait()
            log.close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    rooms = {"players-3": (3, False), "players-4": (4, False), "players-3-killed": (3, True)}
    # Only Linux gives each game an address of its own.
    with ThreadPoolExecutor(len(rooms) if sys.platform.startswith("linux") else 1) as pool:
        runs = [pool.submit(room, command, args.scratch / name, number, *plan)
                for number, (name, plan) in enumerate(rooms.items())]  # fmt: skip
        results = [run.result() for run in runs]
    failed = False
    for (name, (count, killed)), (problem, paths) in zip(rooms.items(), results):
        if not problem:
            print(f"Kingdoms LAN match of {count} players: every game played, the host "
                  f"{'fell silent' if killed else 'left'}, and the others named the same new host and played on")  # fmt: skip
            continue
        failed = True
        print(f"{name}: {problem}")
        for path in paths:
            print(f"--- {path}\n" + "\n".join(shown(text_of(path))))
    if failed:
        sys.exit(1)


if __name__ == "__main__":
    main()
