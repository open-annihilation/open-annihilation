#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check playback seeking and speed: --play-demo FILE --replay-seek FROM:TO and --replay-speed.

The game first records a network game of its own: its in-process loopback
check (--net-loopback-check) plays one headless over 127.0.0.1 and
--net-record keeps it. The recording is played to its end once, then with a
jump back and a jump forward that lands where the next jump starts, then at
--replay-speed 16 with no jump. Each playback must end on the digest, tick
and frame count the plain replay ends on, with the plain replay's exit
status. A windowed run on the dummy drivers then watches the same recording
at 16x with both jumps, and its trace is compared with a headless trace of
the same seed. The whole check then runs a second time, from a fresh folder.

Only one jump is armed at a time, in the order given. It fires when the play
head reaches or passes FROM, and a FROM already passed when the jump is
armed fires at once. FROM is never 0. The second FROM is the first jump's
TO, so the two run one after the other.

Every file is written under a scratch folder of its own, and the check sets
every preference it reads, so a second run starts from the same state.
"""
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

from check_native_automation import connect, wait_endpoint
import native_check
from native_check import Running
from native_offline import Failure, RUNNER
from native_recording import play, record

SEEK_LINE = re.compile(
    r"^demo seek (\d+) -> (\d+): digest ([0-9a-f]{16}) in (\d+) ms$", re.MULTILINE)
# A trace stream: four little-endian words, then records of six.
TRACE_MAGIC = 0x3154414F
TRACE_HEADER = 16
TRACE_RECORD = 24
KIND_SECTION = 0x10
# How long the window may play before the check ends it.
WINDOW_TIMEOUT = 180
# A play head that has not moved for this long, once both jumps have printed, has stopped.
TICK_STILL = 2.0


def ended_as(name, result, ended, plain, status, workdir):
    """The playback ended where the plain one did, and said nothing had failed."""
    page = workdir / (name + ".txt")
    if ended != plain:
        raise Failure(f"the playback {name} ended on {ended}, the plain replay on {plain}; "
                      f"see {page}")
    if result.returncode != status:
        raise Failure(f"the playback {name} exited with status {result.returncode}, the plain "
                      f"replay with {status}; see {page}")
    text = result.stdout + result.stderr
    for marker in ("keyframe fault", "replay seek failed", "replay seek stopped"):
        if marker in text:
            raise Failure(f"the playback {name} reported {marker}; see {page}")


def read_trace(path):
    """Returns the header seed and the records, each six little-endian words."""
    data = path.read_bytes()
    if len(data) < TRACE_HEADER or (len(data) - TRACE_HEADER) % TRACE_RECORD != 0:
        raise Failure(f"the trace {path.name} is {len(data)} bytes, not a header and records")
    magic, version, record_size, seed = struct.unpack_from("<IIII", data, 0)
    if magic != TRACE_MAGIC or version != 1 or record_size != TRACE_RECORD:
        raise Failure(
            f"the trace {path.name} has magic {magic:#x}, version {version}, record {record_size}")
    records = []
    for offset in range(TRACE_HEADER, len(data), TRACE_RECORD):
        records.append(struct.unpack_from("<IIIIII", data, offset))
    return seed, records


def compare_traces(plain_path, window_path):
    """Every window record equals the plain record of the same kind, tick and section."""
    plain_seed, plain = read_trace(plain_path)
    window_seed, window = read_trace(window_path)
    if plain_seed != 1 or window_seed != 1:
        raise Failure(f"the traces were seeded {plain_seed} and {window_seed}, not 1")
    if not window:
        raise Failure(f"the window wrote no trace records in {window_path.name}")
    indexed = {}
    for words in plain:
        section = words[2] if words[0] == KIND_SECTION else 0
        indexed[(words[0], words[1], section)] = words
    for words in window:
        section = words[2] if words[0] == KIND_SECTION else 0
        key = (words[0], words[1], section)
        expected = indexed.get(key)
        if expected is None:
            raise Failure(f"the window wrote a record the plain replay lacks: {key}")
        if words != expected:
            raise Failure(f"tick {key} differs: window {words}, plain {expected}")


class WindowRun(Running):
    """A replay in the window loop, ended through the automation endpoint."""

    def __init__(self, native, game_dir, workdir, recording, seeks):
        self.file = workdir / "window-automation.json"
        self.trace = workdir / "window.trace"
        super().__init__("window", [
            *RUNNER, str(native), "--game-dir", str(game_dir), "--skip-intro", "--mute",
            "--preferences-file", str(workdir / "window.conf"),
            "--user-folder", str(workdir / "window-user"),
            "--play-demo", str(recording), "--replay-speed", "16",
            "--replay-seek", seeks[0], "--replay-seek", seeks[1],
            "--seed", "1", "--trace-digest", str(self.trace),
            "--fark", "--fark-file", str(self.file)], cwd=workdir, timeout=WINDOW_TIMEOUT)

    def text(self):
        """Returns what the window has printed so far."""
        self.drain()
        return "\n".join(self.lines)


def watch_window(native, game_dir, workdir, recording, back_from, back_to, forward_to):
    """Plays the recording in the window at 16x with both jumps, and returns its trace."""
    seeks = (f"{back_from}:{back_to}", f"{back_to}:{forward_to}")
    window = WindowRun(native, game_dir, workdir, recording, seeks)
    client = None
    try:
        endpoint = wait_endpoint(window.file, window.process, window.text, WINDOW_TIMEOUT)
        address, token = endpoint.get("address", ""), endpoint.get("token", "")
        if endpoint.get("version") != 1 or not address.startswith("127.0.0.1:") or len(token) != 32:
            raise Failure(f"the endpoint file holds {endpoint}")
        client = connect(endpoint, "native-replay-seek")
        expected = [(str(back_from), str(back_to)), (str(back_to), str(forward_to))]
        deadline = time.monotonic() + WINDOW_TIMEOUT
        seen_match = False
        last_tick = None
        still_since = None
        while time.monotonic() < deadline:
            if window.process.poll() is not None:
                break
            jumps = [(jump[0], jump[1]) for jump in SEEK_LINE.findall(window.text())]
            answer = client.request("match")
            clock = answer.get("clock") or {}
            tick = clock.get("tick")
            if answer.get("in_match"):
                seen_match = True
            if tick != last_tick:
                last_tick = tick
                still_since = time.monotonic()
            both = jumps == expected
            stopped = still_since is not None and time.monotonic() - still_since >= TICK_STILL
            ended = seen_match and (
                not answer.get("in_match") or answer.get("game_over") or stopped)
            if both and ended:
                break
            time.sleep(0.2)
        else:
            raise Failure(
                f"the window did not finish both jumps; output:\n{window.text()[-4000:]}")
        if window.process.poll() is None:
            client.request("quit")
            status = window.process.wait(timeout=60)
        else:
            status = window.process.returncode
        if status != 0:
            raise Failure(f"the window exited with status {status}; output:\n{window.text()}")
        jumps = [(jump[0], jump[1]) for jump in SEEK_LINE.findall(window.text())]
        if jumps != expected:
            raise Failure(f"the window's jumps were {jumps}, expected {expected}")
        page = window.text()
        for marker in ("keyframe fault", "replay seek failed", "replay seek stopped"):
            if marker in page:
                raise Failure(f"the window reported {marker}")
        if not window.trace.is_file():
            raise Failure("the window wrote no trace")
        return window.trace
    finally:
        if client is not None:
            client.close()
        window.stop()
        (workdir / "window.txt").write_text(window.text(), encoding="utf-8")


def check(native, game_dir, workdir):
    """Runs every step; returns the plain replay's last tick and the two jumps."""
    recording = record(native, game_dir, workdir)
    first, plain = play(native, game_dir, workdir, recording, "plain")
    again, repeated = play(native, game_dir, workdir, recording, "again")
    if plain != repeated or first.returncode != again.returncode:
        raise Failure(f"two plain replays of one recording ended {plain} and {repeated}; "
                      f"see {workdir / 'plain.txt'}")
    last = plain[0]
    # The second jump starts where the first lands, and neither starts at 0: a FROM of 0 would
    # run at the first tick, before the replay had reached the earlier jump.
    back_from = last // 2
    back_to = max(last // 5, 1)
    forward_to = max(last * 4 // 5, back_to + 1)
    if back_from == 0 or back_from == back_to or forward_to <= back_to:
        raise Failure(f"the recording ends at tick {last}, too soon for a jump back and on")
    sought, sought_end = play(
        native, game_dir, workdir, recording, "seek",
        "--replay-seek", f"{back_from}:{back_to}", "--replay-seek", f"{back_to}:{forward_to}")
    ended_as("seek", sought, sought_end, plain, first.returncode, workdir)
    jumps = SEEK_LINE.findall(sought.stdout)
    expected = [(str(back_from), str(back_to)), (str(back_to), str(forward_to))]
    if [(jump[0], jump[1]) for jump in jumps] != expected:
        raise Failure(f"the jumps printed {jumps}, expected {expected}; "
                      f"see {workdir / 'seek.txt'}")
    paced, paced_end = play(
        native, game_dir, workdir, recording, "speed", "--replay-speed", "16")
    ended_as("speed", paced, paced_end, plain, first.returncode, workdir)
    if SEEK_LINE.search(paced.stdout):
        raise Failure(f"a playback at 16x printed a jump; see {workdir / 'speed.txt'}")
    traced_path = workdir / "plain.trace"
    traced, traced_end = play(
        native, game_dir, workdir, recording, "traced", "--seed", "1", "--trace-digest",
        str(traced_path))
    ended_as("traced", traced, traced_end, plain, first.returncode, workdir)
    window_trace = watch_window(
        native, game_dir, workdir, recording, back_from, back_to, forward_to)
    compare_traces(traced_path, window_trace)
    return last, expected


def main(argv=None):
    args = native_check.arguments(__doc__)
    if not args.game_dir.is_dir():
        print(f"native-replay-seek: no installed game at {args.game_dir}; skipped")
        return 77
    folders = []
    try:
        for _ in range(2):
            workdir = Path(tempfile.mkdtemp(prefix="replay-seek-", dir=args.scratch_root))
            folders.append(workdir)
            last, jumps = check(args.native, args.game_dir, workdir)
    except (Failure, subprocess.TimeoutExpired, OSError) as failure:
        kept = folders[-1] if folders else args.scratch_root
        print(f"native-replay-seek: {failure}; the runs are in {kept}", file=sys.stderr)
        return 1
    for workdir in folders:
        shutil.rmtree(workdir, ignore_errors=True)
    taken = ", ".join(f"{start} -> {land}" for start, land in jumps)
    print(f"native-replay-seek: a {last}-tick game jumped {taken} and played at 16x, and ended "
          f"on the plain replay's digest each time, twice, and the window's trace matched")
    return 0


if __name__ == "__main__":
    native_check.run(main, "replay seek")
