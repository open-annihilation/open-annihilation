#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""What a player sees when the other player of a live LAN match goes away.

Two pairs of games enter a LAN battle from the menus, each presented in a
window on the dummy driver, so each match runs on its own clock. Every game
sets the shortest wait for a silent player, 30 seconds. The pairs play at the
same time on Linux.

- Silent: the guest's process is stopped, its connection still open. The host
  plays on, slows its clock and names the player it waits for, then shows
  "<name> will be rejected in N seconds", counts every second down and drops
  the player 50 seconds after the guest's last word: the 30 of the option and
  20 of the countdown. The rejection (record 0x19 with the guest's player ID
  and reason 6) still goes out to the stopped guest.
- Gone: the guest's window is closed, so its game leaves the session. The host
  is told that the player has left and drops the player at once.

In both the host's match ends by its own result, not by a network error. The
result is not looked at in the first 900 ticks, 30 seconds of play, and the
match plays on for about four seconds after it is decided.
The silent player takes 50 seconds by the host's clock, so the check does too.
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

from kingdoms_lan import DRIVERS, addresses, live_steps, start

TIMEOUT = 30  # the option's shortest wait
COUNTDOWN = 20  # seconds the window counts down
SLACK = 4  # seconds allowed for a busy machine
RESULT = 45  # seconds allowed for the first look at the result, at tick 900
OPTIONS = f'"GameOptions\\\\MultiTimeOutSecs" "{TIMEOUT}"\n'
PLAYING = re.compile(r"^Network battle at tick (\d+)", re.M)
COUNT = re.compile(r"^(.+) will be rejected in (-?\d+) seconds$", re.M)
DROPPED = re.compile(r"^Kingdoms dropped player (.+) at tick (\d+)\.$", re.M)
PEER = re.compile(r"^Kingdoms local \d+ remote (\d+)$", re.M)
LEFT = "The other Kingdoms player left the game."
MANY_FRAMES = 10_000_000  # the most --frames takes; the check stops the games itself
TRAFFIC = re.compile(r"^Kingdoms (sent|received) frame ")


def text_of(path):
    return path.read_text(errors="replace")


def wait_for(found, seconds, process):
    """Polls until found() is true; false when the time or the process runs out."""
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if found():
            return True
        if process.poll() is not None:
            return found()
        time.sleep(0.1)
    return False


def scenario(command, scratch, pair, leave, seconds):
    """Plays one pair until the host's match ends. Returns the host's log and how long the drop took."""
    host_address, guest_address = addresses(pair)
    host, host_log, host_path = start(
        command, scratch / "host", "host", live_steps(True), [],
        {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": host_address}, frames=MANY_FRAMES, options=OPTIONS,
    )  # fmt: skip
    games = [(host, host_log)]
    try:
        if not wait_for(lambda: "Kingdoms host listening" in text_of(host_path), 60, host):
            return None, "the host did not start listening", host_path
        guest, guest_log, guest_path = start(
            command, scratch / "join", "join", live_steps(False), [],
            {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": guest_address, "OA_KINGDOMS_JOIN_ADDRESS": host_address},
            frames=MANY_FRAMES, options=OPTIONS,
        )  # fmt: skip
        games.append((guest, guest_log))
        for process, path in ((host, host_path), (guest, guest_path)):
            if not wait_for(lambda path=path: PLAYING.search(text_of(path)), 90, process):
                return None, f"{path.stem} did not reach the battle", path
        time.sleep(2)
        os.kill(guest.pid, leave)
        began = time.monotonic()
        if not wait_for(lambda: DROPPED.search(text_of(host_path)), seconds, host):
            return None, "the host did not drop the player", host_path
        took = time.monotonic() - began
        if not wait_for(lambda: len(PLAYING.findall(text_of(host_path))) > 1, RESULT, host):
            return None, "the host's match did not end", host_path
        # The report of the next hundredth tick shows the match still running.
        decided = int(PLAYING.findall(text_of(host_path))[1])
        later = f"\nTick {(decided // 100 + 1) * 100}: "
        if not wait_for(lambda: later in text_of(host_path), 8, host):
            return None, "the host's match stopped when it was decided", host_path
        return took, "", host_path
    finally:
        for process, log in games:
            process.kill()
            process.wait()
            log.close()


def silent(command, scratch):
    took, problem, path = scenario(command, scratch, 1, signal.SIGSTOP, TIMEOUT + COUNTDOWN + 3 * SLACK)
    text = text_of(path)
    if not problem:
        counts = [int(number) for _name, number in COUNT.findall(text)]
        names = {name for name, _number in COUNT.findall(text)} | {DROPPED.search(text)[1]}
        missing = set(range(1, COUNTDOWN)) - set(counts)
        if counts != sorted(counts, reverse=True) or len(missing) > 1 or counts[-1] > 0:
            problem = f"the countdown does not run down by seconds: {counts}"
        elif len(names) != 1:
            problem = f"the countdown and the drop name different players: {sorted(names)}"
        elif abs(took - TIMEOUT - COUNTDOWN) > SLACK:
            problem = f"the player was dropped after {took:.1f} seconds"
        else:
            peer = int(PEER.search(text)[1]).to_bytes(4, "little").hex()
            if not re.search(rf"^Kingdoms sent frame [0-9a-f]*19{peer}06", text, re.M):
                problem = "no rejection with reason 6 went out"
    return "silent", took, problem, path


def gone(command, scratch):
    took, problem, path = scenario(command, scratch, 2, signal.SIGTERM, 15)
    text = text_of(path)
    if not problem and (LEFT not in text or COUNT.search(text)):
        problem = "the host was not told that the player left"
    return "gone", took, problem, path


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    # Only Linux gives each pair addresses of its own.
    with ThreadPoolExecutor(2 if sys.platform.startswith("linux") else 1) as pool:
        runs = [pool.submit(run, command, args.scratch / run.__name__) for run in (silent, gone)]
        results = [run.result() for run in runs]
    failed = [result for result in results if result[2]]
    for name, _took, problem, path in failed:
        lines = [line for line in text_of(path).splitlines() if not TRAFFIC.match(line)]
        print(f"{name}: {problem}\n--- {path}\n" + "\n".join(lines[-40:]))
    if failed:
        sys.exit(1)
    for name, took, _problem, _path in results:
        print(f"Kingdoms LAN failure: {name} player dropped after {took:.1f} seconds, and the match ended")


if __name__ == "__main__":
    main()
