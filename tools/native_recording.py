# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Makes, plays and reads TA Demo recordings for the checks that need them."""
import os
from pathlib import Path
import re

import native_check
from native_offline import Failure

RECORDED = re.compile(r"^multiplayer: recorded the game to (.+)$", re.MULTILINE)
LAST_LINE = re.compile(
    r"^demo tick (\d+): digest ([0-9a-f]{16}), (\d+) live units, frames (\d+)/(\d+)(, finished)?$",
    re.MULTILINE)
SHOW_DOWN = "720 - Show Down*.tad"
# More ticks than a recorded game has, so that a playback runs to its end.
PLAY_TICKS = 100000
# Seconds a run may take.
RUN_TIMEOUT = 600

# The type word of the sector that holds Enhanced Mode.
ENHANCED_SECTOR = 0x4F414531


def fixture_folder(argument):
    """Returns the folder that holds the archive recordings, or None.

    A --fixtures argument wins, then OA_REPLAY_FIXTURES, then the recordings
    of OA_SUITE.
    """
    environment = os.environ
    candidates = [Path(folder) for folder in (argument, environment.get("OA_REPLAY_FIXTURES")) if folder]
    if environment.get("OA_SUITE"):
        candidates.append(Path(environment["OA_SUITE"]) / "fixtures" / "recordings")
    return next((folder for folder in candidates if any(folder.glob(SHOW_DOWN))), None)


def show_down_recording(argument):
    """Returns the one Show Down recording of the fixtures folder, or None."""
    folder = fixture_folder(argument)
    found = [path for path in folder.glob(SHOW_DOWN) if path.is_file()] if folder else []
    return found[0] if len(found) == 1 else None


def recording_sectors(data, name="the recording"):
    """Returns the sectors of a recording's bytes as (type, data) pairs, in order."""
    position = 0

    def chunk():
        nonlocal position
        length = int.from_bytes(data[position:position + 2], "little")
        body = data[position + 2:position + length]
        if length < 2 or len(body) != length - 2:
            raise Failure(f"{name}: a chunk of {length} bytes at {position} is not whole")
        position += length
        return body

    if not chunk().startswith(b"TA Demo\0"):
        raise Failure(f"{name}: no recording header")
    count_bytes = chunk()
    count = int.from_bytes(count_bytes, "little")
    if len(count_bytes) != 4 or count > 256:
        raise Failure(f"{name}: a sector count of {len(count_bytes)} bytes, {count}")
    sectors = [chunk() for _ in range(count)]
    if any(len(sector) < 4 for sector in sectors):
        raise Failure(f"{name}: a sector without a type")
    return [(int.from_bytes(sector[:4], "little"), sector[4:]) for sector in sectors]


def enhanced_sectors(path):
    """Returns every Enhanced Mode sector of a recording: revision, feature bits, needed version."""
    found = [body for kind, body in recording_sectors(path.read_bytes(), path.name)
             if kind == ENHANCED_SECTOR]
    if any(len(body) != 16 for body in found):
        raise Failure(f"{path.name}: invalid Enhanced Mode sector")
    return [tuple(int.from_bytes(body[start:end], "little") for start, end in ((0, 4), (4, 12), (12, 16)))
            for body in found]


def run(native, game_dir, workdir, name, *arguments, timeout=RUN_TIMEOUT):
    """Runs a game with a user folder of its own, whatever its end; workdir/name.txt keeps its output."""
    return native_check.play(native, game_dir, workdir, name, *arguments,
                             user_folder=workdir / f"{name}-user", status=None, timeout=timeout)


def record(native, game_dir, workdir, ticks=900, timeout=RUN_TIMEOUT):
    """Records a network game the game plays with itself; returns the recording."""
    recording = workdir / "loopback.tad"
    result = run(native, game_dir, workdir, "record", "--headless-check", "--net-loopback-check", ticks,
                 "--net-record", recording, timeout=timeout)
    if result.returncode != 0 or not recording.is_file() or not RECORDED.search(result.stdout):
        raise Failure(f"the loopback game was not recorded (status {result.returncode}); "
                      f"see {workdir / 'record.txt'}")
    return recording


def play(native, game_dir, workdir, recording, name, *extra):
    """Plays a recording to its end.

    Returns the process, and the last `demo tick` line's tick, digest, live
    units, frames delivered and frames in all.
    """
    result = run(native, game_dir, workdir, name, "--headless-check", "--play-demo", recording,
                 "--match-ticks", PLAY_TICKS, *extra)
    seen = f"see {workdir / (name + '.txt')}"
    lines = LAST_LINE.findall(result.stdout)
    if not lines:
        raise Failure(f"the playback {name} printed no `demo tick` line; {seen}")
    tick, digest, live, delivered, frames, ended = lines[-1]
    if not ended or delivered != frames:
        raise Failure(f"the playback {name} did not finish: {lines[-1]}; {seen}")
    return result, (int(tick), digest, int(live), int(delivered), int(frames))
