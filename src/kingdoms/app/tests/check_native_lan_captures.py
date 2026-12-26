#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Three live LAN battles whose traffic must be what the original game sends.

Each battle is a host and a guest that enter from the installed menus, each
presented in a window on the dummy driver. What each must send was recorded
from two copies of the original game doing the same thing:

- Speeds: the host presses Pause twice, then the faster key 12 times, the
  slower key 22 times and the faster key 10 times. A pause is record 0x18 with
  a clear second byte and the new state; a speed is the same record with the
  second byte set and the speed, from 20 down to 1. A press past either end
  sends nothing. The guest's battle stands still while the host has paused it.
- Defeat: the guest selects its monarch and orders it to destroy itself. Once
  the result has stood, each game asks for the other's scores (record 0x24 with
  its first flag set) and answers the other with record 0x25, until one has
  heard that its own were heard (0x25 with both flags) and leaves. Neither sends
  a finish record (0x2a). Both matches end with their result and its statistics,
  whichever left first.
- Map: the host chooses a map package the guest does not have. The guest's room
  says so once; the guest answers the message and readies. After the unit
  names the guest asks for it by its file name (record 0x2e, part 1). The host
  sends it in parts of 512 bytes, each with the whole size, and the last one
  with what is left. The guest keeps the same bytes, and both reach the battle.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import shutil
import sys
import time

from kingdoms_lan import DRIVERS, addresses, click, key, live_steps, start, text_of

PLAYING = re.compile(r"^Network battle at tick (\d+)", re.M)
SENT = re.compile(r"^Kingdoms sent frame ([0-9a-f]+) sealed ", re.M)
TICK = re.compile(r"^Tick (\d+): ", re.M)
FRAME_HEADER = 8  # hex digits of the frame number before the records
MANY_FRAMES = 10_000_000  # the most --frames takes; the check stops the games itself
MESSAGE = re.compile(r"^Kingdoms room message: (.*)$", re.M)
MESSAGE_ANSWER = 840  # the guest closes the room's message before it readies
READY = 900  # the guest's one press; the host presses Play once a second from then on
ACT = 6000  # the first frame of the battle's keys, after the last of the host's presses
PAUSE, FASTER, SLOWER = (72, 1073741896), (46, 61), (45, 45)  # scancode and keycode
CTRL, MONARCH, DESTRUCT = (224, 1073742048), (16, 109), (7, 100)
PACKAGE = " Adamantine Gate.kmp"
# The host opens the map chooser, goes to the end of its list, where packages stand, and takes that map.
CHOOSE_PACKAGE = {300: click(140, 434), 330: key((77, 1073741901)), 360: click(502, 411)}
# The guest answers the room's message about the map with the message's own button, over the room's.
ANSWER_MESSAGE = {MESSAGE_ANSWER: click(500, 308)}
REQUEST = "2e040101" + "MAPS\\ adamantine gate.KMP".encode().hex() + "00"
PART = 512


def with_ctrl(code):
    return key(CTRL, "key_down") + key(code) + key(CTRL, "key_up")


def presses(code, count, first, apart=12):
    return {first + apart * at: key(code) for at in range(count)}


def frames(path):
    """The records of every frame a game sent, in hex."""
    return [frame[FRAME_HEADER:] for frame in SENT.findall(text_of(path))]


def linked_game(folder, *packages, without=()):
    """A game folder that links to the installation, with copies of only these map packages.

    The files named in without, in lower case, are left out.

    A game sends no file that a link brings in from outside its folder.
    """
    installed = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    folder.mkdir(parents=True)
    for entry in installed.iterdir():
        if entry.name.lower() not in ("maps", *without):
            (folder / entry.name).symlink_to(entry)
    maps = folder / "Maps"
    maps.mkdir()
    for name in packages:
        shutil.copyfile(installed / "Maps" / name, maps / name)
    return folder


def battle(command, scratch, pair, finished, host_steps=None, guest_steps=None, games=(None, None),
           lengths=(MANY_FRAMES, MANY_FRAMES), arguments=((), ()), more_guests=()):
    """Plays one battle until finished(host, guest) is true; returns a problem and the logs.

    lengths, in frames, and arguments are the host's, then the guest's.
    more_guests holds the steps of each guest after the first, whose addresses
    are those of the pairs after this one.
    """
    extra = len(more_guests)
    host_address, *guest_addresses = addresses(pair, 2 + extra)
    running, paths = [], []
    try:
        for name, address, steps, game, length, more in zip(
                ("host", "join", *(f"join-{number}" for number in range(2, 2 + extra))),
                (host_address, *guest_addresses), (host_steps, guest_steps, *more_guests),
                (*games, *[None] * extra), (*lengths, *[MANY_FRAMES] * extra), (*arguments, *[()] * extra)):
            environment = {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": address}
            if name != "host":
                environment["OA_KINGDOMS_JOIN_ADDRESS"] = host_address
            if game:
                environment["OA_KINGDOMS_GAME_DIR"] = str(game)
            process, log, path = start(
                command, scratch / name, name,
                live_steps(name == "host", ready=READY) | (steps or {}), more, environment,
                frames=length,
            )  # fmt: skip
            running.append((process, log))
            paths.append(path)
            deadline = time.monotonic() + 60
            while name == "host" and "Kingdoms host listening" not in text_of(path):
                if process.poll() is not None or time.monotonic() > deadline:
                    return "the host did not start listening", paths
                time.sleep(0.1)
        deadline = time.monotonic() + 240
        while not finished(*paths):
            if any(process.poll() is not None for process, _log in running):
                return "a game stopped early", paths
            if time.monotonic() > deadline:
                return "the battle did not get as far as it should", paths
            time.sleep(0.2)
        return "", paths
    finally:
        for process, log in running:
            process.kill()
            process.wait()
            log.close()


def speeds(command, scratch, pair):
    steps = presses(PAUSE, 1, ACT) | presses(PAUSE, 1, ACT + 300)
    steps |= presses(FASTER, 12, ACT + 420) | presses(SLOWER, 22, ACT + 600)
    steps |= presses(FASTER, 10, ACT + 900)
    wanted = ["180001", "180000"]
    wanted += [f"1801{speed:02x}" for speed in [*range(11, 21), *range(19, 0, -1), *range(2, 12)]]

    def sent(path):
        return [frame for frame in frames(path) if re.fullmatch(r"18(00|01)[0-9a-f]{2}", frame)]

    problem, paths = battle(
        command, scratch, pair, lambda host, _guest: len(sent(host)) >= len(wanted), steps
    )
    if sent(paths[0]) != wanted:
        return f"the host sent {sent(paths[0])}, not {wanted}", paths
    return problem, paths


def defeat(command, scratch, pair):
    steps = {ACT: with_ctrl(MONARCH), ACT + 60: with_ctrl(DESTRUCT)}

    def sent(path, record):
        return any(re.match(f"(?:2401[0-9a-f]{{48}}|250[01]0[01])*{record}", frame) for frame in frames(path))

    def over(path, result):
        return re.search(f"^{result} at tick .*^Opened guis/{result}[A-Z]*.gui$", text_of(path), re.M | re.S)

    def ended(host, guest):
        return over(host, "Victory") and over(guest, "Defeat")

    problem, paths = battle(command, scratch, pair, ended, None, steps)
    if problem:
        return problem, paths
    if not all(sent(path, record) for path in paths for record in ("2401", "2501")):
        return "a game did not ask for the other's scores and answer it", paths
    if not any(sent(path, "250101") for path in paths):
        return "neither game heard that its scores were heard", paths
    if any(sent(path, "2a") for path in paths):
        return "a game sent a finish record", paths
    if any("Battle stopped" in text_of(path) for path in paths):
        return "a battle stopped without its result", paths
    return "", paths


def map_package(command, scratch, pair):
    package = Path(os.environ["OA_KINGDOMS_GAME_DIR"]) / "Maps" / PACKAGE
    size = package.stat().st_size
    games = linked_game(scratch / "host-game", PACKAGE), linked_game(scratch / "join-game")
    problem, paths = battle(
        command, scratch, pair,
        lambda host, guest: PLAYING.search(text_of(host)) and PLAYING.search(text_of(guest)),
        CHOOSE_PACKAGE, ANSWER_MESSAGE, games,
    )  # fmt: skip
    if problem:
        return problem, paths
    said = MESSAGE.findall(text_of(paths[1]))
    if said != ["The map,  adamantine gate, doesn't exist."] or MESSAGE.search(text_of(paths[0])):
        return f"the guest's room said {said}", paths
    if text_of(paths[1]).count("Message answer 1") != 1:
        return "the guest did not answer the message", paths
    host, guest = frames(paths[0]), frames(paths[1])
    asked = [at for at, frame in enumerate(guest) if REQUEST in frame]
    if len(asked) != 1:
        return f"the guest asked for the map {len(asked)} times", paths
    if not any(frame.startswith("2d") for frame in guest[: asked[0]]):
        return "the guest asked for the map before it sent its unit names", paths
    total = size.to_bytes(4, "little").hex()
    parts = [int.from_bytes(bytes.fromhex(count), "little")
             for frame in host for count in re.findall(f"2e0a0203{total}([0-9a-f]{{4}})", frame)]  # fmt: skip
    wanted = [PART] * (size // PART) + ([size % PART] if size % PART else [])
    if parts != wanted:
        return f"the host sent {len(parts)} parts, not {len(wanted)}: {parts[-3:]}", paths
    kept = [path for path in (scratch / "join").rglob("*") if path.name.lower().endswith(".kmp")]
    if len(kept) != 1 or kept[0].read_bytes() != package.read_bytes():
        return f"the guest did not keep the host's package: {kept}", paths
    return "", paths


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    scenes = {"speeds": speeds, "defeat": defeat, "map": map_package}
    # Only Linux gives each game an address of its own.
    with ThreadPoolExecutor(len(scenes) if sys.platform.startswith("linux") else 1) as pool:
        runs = {name: pool.submit(scene, command, args.scratch / name, pair)
                for pair, (name, scene) in enumerate(scenes.items(), 4)}  # fmt: skip
        results = {name: run.result() for name, run in runs.items()}
    failed = False
    for name, (problem, paths) in results.items():
        if not problem:
            print(f"Kingdoms LAN {name}: the traffic is what the original sends")
            continue
        failed = True
        print(f"{name}: {problem}")
        for path in paths:
            lines = [line for line in text_of(path).splitlines() if " frame " not in line]
            print(f"--- {path}\n" + "\n".join(lines[-30:]))
    if failed:
        sys.exit(1)


if __name__ == "__main__":
    main()
