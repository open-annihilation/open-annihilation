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

- both loading screens show the other player's name and a percentage between
  zero and completion, matching a progress record that player sent;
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
- each game receives the other's update (0x2C) of the last tick before it
  closes, whichever of the two finishes first;
- with --fight, each game's own monarch has lost health by the end of the
  match: the monarchs reached and hurt each other;
- with --record, each game records the match with --net-record, the two games
  end with the same units, and each recording plays to its end with the same
  units again: the owner, slot, type, place and facing of every one. A unit's
  health reaches other machines only in its turn for a full state, so each
  recorded unit is held to the copy of it the other game ended with, down to
  the fraction of its place and its health.
"""

import argparse
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import time

from kingdoms_lan import DRIVERS, SEAT, fail, native_offline, play, text_of

LOADED = re.compile(r"^Kingdoms loaded (\d+) (\d+) starts (\d+) (\d+)$", re.M)
ATTACK = re.compile(r"^ATTACK slot (\d+) \S+ target slot (\d+)$", re.M)
TICKS = re.compile(r"^Ticks run: (\d+) of (\d+)\.$", re.M)
FINAL = re.compile(r"^FINAL slot (\d+) .* health (\d+)$", re.M)
MAX_HEALTH = re.compile(r"^Seat \d+ .*, max health (\d+)$", re.M)
ATTACK_TICK = 60
DIGEST = re.compile(r"^Unit digest ([0-9a-f]+ of \d+ units at tick \d+)\.$", re.M)
UNIT = re.compile(r"^FINAL slot (\d+) (.*)$", re.M)
ENDED = re.compile(r"^Recording ended at tick (\d+), (\d+) records played\.$", re.M)
SENT = re.compile(r"^Kingdoms sent frame ([0-9a-f]+) sealed ", re.M)
RECEIVED = re.compile(r"^Kingdoms received frame ([0-9a-f]+)$", re.M)
FRAME_HEADER = 8  # hex digits of the frame number before the records
PLAYER = re.compile(r"^Kingdoms seat 1 (.+) id \d+ host ", re.M)
LOADING = re.compile(r"^Loading screen players: (.+) (\d+)%$", re.M)
PROGRESS = 3  # bytes of a loading progress record
CLOCK = 9  # bytes of a clock record


def hold_loaders(games, logs):
    """Hold each game after its opening pass so even a fast load spans a progress sample."""
    deadline = time.monotonic() + 120
    for game, path in zip(games, logs):
        while "Kingdoms loading mission" not in text_of(path):
            if game.poll() is not None or time.monotonic() > deadline:
                fail("a game did not start loading the mission", logs)
            time.sleep(0.01)
        game.send_signal(signal.SIGSTOP)
    # The display samples every 60 ticks at 30 ticks per second.
    time.sleep(2.1)
    for game in games:
        game.send_signal(signal.SIGCONT)


def updates_at(frames, tick):
    """Counts frames with a unit update: 2C, a two-byte length and the four-byte tick."""
    update = re.compile(f"2c[0-9a-f]{{4}}{tick.to_bytes(4, 'little').hex()}")
    return sum(bool(update.search(frame, FRAME_HEADER)) for frame in frames)


def watch(command, scratch, recordings, ticks):
    """Plays the recordings at the same time, each to its end; returns their output and logs."""
    watching = []
    for name, recording in recordings.items():
        folder = scratch / f"watch-{name}"
        folder.mkdir()
        preferences = native_offline.ensure(folder / "preferences.conf")
        log = folder / "watch.log"
        launched = [
            *command, "--preferences-file", str(preferences), "--play-demo", str(recording),
            "--match-ticks", str(ticks),
        ]  # fmt: skip
        with log.open("w", encoding="utf-8") as out:
            process = subprocess.Popen(
                launched, env=dict(os.environ, HOME=str(folder), **DRIVERS),
                stdout=out, stderr=subprocess.STDOUT, cwd=folder,
            )  # fmt: skip
        watching.append((process, log))
    logs = [log for _process, log in watching]
    try:
        statuses = [process.wait(timeout=300) for process, _log in watching]
    except subprocess.TimeoutExpired:
        for process, _log in watching:
            process.kill()
        fail("a recording did not play to its end", logs)
    if any(statuses):
        fail(f"the recordings exited {statuses}", logs)
    return [log.read_text(errors="replace") for log in logs], logs


def check_recordings(command, scratch, texts, logs, ticks):
    """Compares the final units of the two games and of the two recordings."""
    live = [DIGEST.findall(text) for text in texts]
    if any(len(found) != 1 for found in live) or live[0] != live[1]:
        fail(f"the games ended with different units: {live}", logs)
    copies = {}
    for text in texts:
        for _seat, status, _side, first, last, _label in SEAT.findall(text):
            if status == "remote":
                copies |= {slot: unit for slot, unit in UNIT.findall(text) if int(first) <= int(slot) <= int(last)}
    recordings = {name: scratch / name / "match.tkd" for name in ("host", "join")}
    replayed, watch_logs = watch(command, scratch, recordings, ticks)
    for text, name in zip(replayed, recordings):
        ended = ENDED.findall(text)
        if len(ended) != 1 or int(ended[0][0]) != ticks:
            fail(f"the {name}'s recording did not play to tick {ticks}: {ended}", watch_logs)
        if DIGEST.findall(text) != live[0]:
            fail(f"the {name}'s recording ended with other units: {live[0]}", watch_logs)
        if not copies or dict(UNIT.findall(text)) != copies:
            fail(f"the {name}'s recording ended with other units than the copies: {copies}", watch_logs)
    return live[0][0]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--ticks", type=int, default=90)
    parser.add_argument("--fight", action="store_true")
    parser.add_argument("--record", action="store_true")
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    if args.fight and args.ticks <= ATTACK_TICK:
        sys.exit(f"--fight needs --ticks past the attack tick, {ATTACK_TICK}")
    shutil.rmtree(args.scratch, ignore_errors=True)
    can_hold = hasattr(signal, "SIGSTOP")
    texts, logs = play(
        command,
        args.scratch,
        lambda folder, name: [
            "--seed", "7", "--match-ticks", str(args.ticks), "--give-orders",
            "--trace-digest", str(folder / f"{name}.trace"),
            *(["--net-record", str(folder / "match.tkd")] if args.record else []),
        ],
        on_start=hold_loaders if can_hold else None,
    )  # fmt: skip
    for text in texts:
        ran = TICKS.findall(text)
        if not ran or ran[-1] != (str(args.ticks), str(args.ticks)):
            fail(f"a game did not play {args.ticks} ticks", logs)

    for text, name in zip(texts, ("host", "guest")):
        if not updates_at(RECEIVED.findall(text), args.ticks):
            fail(f"the {name} closed without the other game's update of tick {args.ticks}", logs)

    for text, peer, name in zip(texts, reversed(texts), ("host", "guest")):
        other = PLAYER.search(text)
        rows = LOADING.findall(text)
        sent = {
            int(frame[FRAME_HEADER + 2 : FRAME_HEADER + 4], 16)
            for frame in SENT.findall(peer)
            if frame.startswith("26", FRAME_HEADER)
        }
        if not other or not rows or any(player != other[1] for player, _ in rows):
            fail(f"the {name} did not show the other player while loading: {rows}", logs)
        shown = [int(percent) for _, percent in rows]
        intermediate = {value for value in sent if 0 < value < 100}
        if shown[0] != 0 or ((can_hold or intermediate) and intermediate.isdisjoint(shown)):
            fail(f"the {name} showed {shown} while the other player sent {sent}", logs)
        if "Loading screen: 0% to 100%," not in text:
            fail(f"the {name}'s own loading bar did not run from zero to completion", logs)
        print(f"Loading on the {name}: 0% to 100%, {other[1]} {shown}, sent {sorted(sent)}")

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
    digest = check_recordings(command, args.scratch, texts, logs, args.ticks) if args.record else ""
    print(
        f"Kingdoms LAN match: both games played {args.ticks} ticks with the starts the host assigned "
        f"(host StartPos{host_start + 1}, guest StartPos{guest_start + 1})"
        + (", and each monarch was sent against the other" if args.ticks > ATTACK_TICK else "")
        + (", and both monarchs were hurt" if args.fight else "")
        + (f", and both recordings end with the games' units, {digest}" if args.record else "")
    )


if __name__ == "__main__":
    main()
