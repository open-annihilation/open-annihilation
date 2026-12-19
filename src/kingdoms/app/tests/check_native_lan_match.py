#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Two games, a host and a guest, enter one Kingdoms LAN battle and play it.

Each game is a program of its own on the dummy drivers. It clicks through the
installed menus into the battle room (Play an Opponent, then Host Game and
Play, or Update, Join and Play) and plays the match for --ticks ticks with
--give-orders. On Linux each game binds an address of its own in 127.0.0.0/8,
so the check runs beside anything else on the machine; elsewhere both use
127.0.0.1.

The check requires:

- both games load the mission and print the same start assignment, the line
  "Kingdoms loaded A B starts H G", which gives the host's start and the
  guest's start;
- both games place every player, known by its unit slots, at the same start,
  and that start is the one the assignment gives the player (StartPos H+1
  for the host, StartPos G+1 for the guest);
- with --ticks past the attack tick, each game orders its own monarch to
  attack the other player's monarch, and the two games agree on which unit
  attacks which;
- a clock record (0x02) goes out alone, as the original sends it: no frame
  carries one after the loading progress record (0x26), and a frame that
  starts with one holds nothing else;
- with --fight, each game's own monarch has lost health by the end of the
  match: the monarchs reached and hurt each other.
"""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline

HOST_BUTTONS = [(518, 300), (495, 435), (560, 430)]  # Play an Opponent, Host Game, Play
JOIN_BUTTONS = [(518, 300), (212, 389), (558, 430), (560, 430)]  # the same, Update, Join, Play
LOADED = re.compile(r"^Kingdoms loaded (\d+) (\d+) starts (\d+) (\d+)$", re.M)
SEAT = re.compile(r"^Seat (\d+) \((local|remote), ([A-Z]+)\), slots (\d+)-(\d+): (\S+) ", re.M)
ATTACK = re.compile(r"^ATTACK slot (\d+) \S+ target slot (\d+)$", re.M)
TICKS = re.compile(r"^Ticks run: (\d+) of (\d+)\.$", re.M)
FINAL = re.compile(r"^FINAL slot (\d+) .* health (\d+)$", re.M)
MAX_HEALTH = re.compile(r"^Seat \d+ .*, max health (\d+)$", re.M)
ATTACK_TICK = 60
SENT = re.compile(r"^Kingdoms sent frame ([0-9a-f]+) sealed ", re.M)
FRAME_HEADER = 8  # hex digits of the frame number before the records
PROGRESS = 3  # bytes of a loading progress record
CLOCK = 9  # bytes of a clock record


def addresses():
    """The host's and the guest's addresses."""
    if not sys.platform.startswith("linux"):
        return "127.0.0.1", "127.0.0.1"
    pid = os.getpid()
    return f"127.71.{(pid >> 8) & 255}.{pid & 255}", f"127.72.{(pid >> 8) & 255}.{pid & 255}"


def script(path, buttons):
    steps = [
        {
            "frame": frame,
            "events": [{"kind": kind, "x": x, "y": y} for kind in ("pointer_move", "button_down", "button_up")],
        }
        for frame, (x, y) in enumerate(buttons, 2)
    ]
    path.write_text(json.dumps({"steps": steps}), encoding="utf-8")


def start(command, folder, name, buttons, ticks, environment):
    folder.mkdir(parents=True)
    preferences = folder / "preferences.conf"
    preferences.write_text(native_offline.preferences_text(), encoding="utf-8")
    events = folder / f"{name}.json"
    script(events, buttons)
    log = (folder / f"{name}.log").open("w", encoding="utf-8")
    arguments = [
        *command,
        "--preferences-file", str(preferences),
        "--frames", str(len(buttons) + 2), "--input-events", str(events),
        "--seed", "7", "--match-ticks", str(ticks), "--give-orders",
        "--trace-digest", str(folder / f"{name}.trace"),
    ]  # fmt: skip
    env = dict(os.environ, HOME=str(folder), **environment)
    env.pop("XDG_CONFIG_HOME", None)
    env.pop("XDG_DATA_HOME", None)
    process = subprocess.Popen(arguments, env=env, stdout=log, stderr=subprocess.STDOUT, cwd=folder)
    return process, log, folder / f"{name}.log"


def fail(message, logs):
    tails = "\n".join(f"--- {path.name}\n" + "\n".join(path.read_text(errors="replace").splitlines()[-40:]) for path in logs)
    sys.exit(f"{message}\n{tails}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--ticks", type=int, default=90)
    parser.add_argument("--fight", action="store_true")
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    if args.fight and args.ticks <= ATTACK_TICK:
        sys.exit(f"--fight needs --ticks past the attack tick, {ATTACK_TICK}")
    shutil.rmtree(args.scratch, ignore_errors=True)
    host_address, guest_address = addresses()
    drivers = {"SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy", "SDL_RENDER_DRIVER": "software"}
    host, host_log, host_path = start(
        command, args.scratch / "host", "host", HOST_BUTTONS, args.ticks,
        {**drivers, "OA_KINGDOMS_BIND_ADDRESS": host_address},
    )  # fmt: skip
    deadline = time.monotonic() + 120
    while "Kingdoms host listening" not in host_path.read_text(errors="replace"):
        if host.poll() is not None or time.monotonic() > deadline:
            host.kill()
            fail("the host did not start listening", [host_path])
        time.sleep(0.05)
    guest, guest_log, guest_path = start(
        command, args.scratch / "join", "join", JOIN_BUTTONS, args.ticks,
        {**drivers, "OA_KINGDOMS_BIND_ADDRESS": guest_address, "OA_KINGDOMS_JOIN_ADDRESS": host_address},
    )  # fmt: skip
    logs = [host_path, guest_path]
    try:
        statuses = [process.wait(timeout=600) for process in (host, guest)]
    except subprocess.TimeoutExpired:
        for process in (host, guest):
            process.kill()
        fail("a game did not finish the match", logs)
    host_log.close()
    guest_log.close()
    if statuses != [0, 0]:
        fail(f"the games exited {statuses}", logs)
    texts = [path.read_text(errors="replace") for path in logs]
    for text in texts:
        ran = TICKS.findall(text)
        if not ran or ran[-1] != (str(args.ticks), str(args.ticks)):
            fail(f"a game did not play {args.ticks} ticks", logs)

    for text in texts:
        for frame in SENT.findall(text):
            records = frame[FRAME_HEADER:]
            if records.startswith("26") and records[2 * PROGRESS : 2 * PROGRESS + 2] == "02":
                fail(f"a clock record shares a frame with the loading progress: {frame}", logs)
            if records.startswith("02") and len(records) != 2 * CLOCK:
                fail(f"a clock record shares a frame with other records: {frame}", logs)

    loaded = [LOADED.findall(text) for text in texts]
    if any(len(found) != 1 for found in loaded) or loaded[0] != loaded[1]:
        fail(f"the games printed different start assignments: {loaded}", logs)
    host_start, guest_start = int(loaded[0][0][2]), int(loaded[0][0][3])
    places = []
    for text, hosting in zip(texts, (True, False)):
        seats = SEAT.findall(text)
        if len(seats) != 2:
            fail(f"expected two placed players, found {seats}", logs)
        place = {}
        for _seat, status, _side, first, last, label in seats:
            local_start = host_start if hosting else guest_start
            remote_start = guest_start if hosting else host_start
            wanted = f"StartPos{(local_start if status == 'local' else remote_start) + 1}"
            if label != wanted:
                fail(f"the {'host' if hosting else 'guest'} placed its {status} player at {label}, not {wanted}", logs)
            place[f"{first}-{last}"] = label
        places.append(place)
    if places[0] != places[1]:
        fail(f"the games placed the players at different starts: {places}", logs)

    if args.ticks > ATTACK_TICK:
        attacks = [ATTACK.findall(text) for text in texts]
        if any(len(found) != 1 for found in attacks):
            fail(f"each game must order one attack: {attacks}", logs)
        (host_unit, host_target), (guest_unit, guest_target) = attacks[0][0], attacks[1][0]
        if host_target != guest_unit or guest_target != host_unit:
            fail(f"the attacks do not cross: host {attacks[0]}, guest {attacks[1]}", logs)
    if args.fight:
        # Each game's own monarch: the owner applies the hits it takes.
        hurt = []
        for text, (unit, _target) in zip(texts, (attacks[0][0], attacks[1][0])):
            full = min(int(value) for value in MAX_HEALTH.findall(text))
            hurt += [int(health) < full for slot, health in FINAL.findall(text) if slot == unit]
        if not hurt or not all(hurt):
            fail("the monarchs did not hurt each other", logs)
    print(
        f"Kingdoms LAN match: both games played {args.ticks} ticks with the starts the host assigned "
        f"(host StartPos{host_start + 1}, guest StartPos{guest_start + 1})"
        + (", and each monarch was sent against the other" if args.ticks > ATTACK_TICK else "")
        + (", and both monarchs were hurt" if args.fight else "")
    )


if __name__ == "__main__":
    main()
