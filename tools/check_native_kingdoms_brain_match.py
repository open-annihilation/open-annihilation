#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A Kingdoms brain match plays to a winner and agrees with itself.

One folder brain moves every unit on every tick against the built-in
computer player, on Alkhest Quadrille, seed 7. The same command runs
twice. Both end with seat 2 last standing at tick 23012 and digest
aabc7400ac7e70b7. With the seats swapped, the built-in player on seat 1
wins at tick 23482, digest 992502ae87355d80. A built-in pair at easy and
medium builds on both seats. A second brain has its monarch build a
Barracks and queues Swordsmen at it by name: the seat ends with more
units than it began with. Its turn at tick 15 never ends: that turn is cut
short and the brain plays on. The first brain is installed as the Library
leaves one it has updated, with an origin record at its top and a .backup
that keeps the version before it. The built-in pair on Zhon and Taros (sides 3
and 2 of the game's side list) prints those sides, builds on both seats
and plays otherwise than the pair on the first two sides. A side the list
does not have is refused before the match starts.
"""

import argparse
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile

import native_offline

RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))
MAP = "Alkhest Quadrille"
SEED = "7"
PAIR_TICKS = "54000"
BOTH_TICKS = "600"
RUN_TIMEOUT_SECONDS = 180
# Measured twice on this map and seed. The two runs agreed.
END_LINE = "brain match: end tick 23012 winner seat 2 reason last-standing"
DIGEST_TEXT = "aabc7400ac7e70b7"

SWAPPED_LINE = "brain match: end tick 23482 winner seat 1 reason last-standing"
SWAPPED_DIGEST = "992502ae87355d80"
BUILD_TICKS = "9000"
END = re.compile(r"^brain match: end tick (\d+) winner seat ([12]) reason last-standing$")
DIGEST = re.compile(r"^brain match: digest ([0-9a-f]{16})$")
UNITS = re.compile(r"^brain match: seat ([12]) units (\d+)\b")
# Zhon on seat 1 and Taros on seat 2.
SIDES = "3,2"
LACKED = re.compile(r"^brain match: seat 2: side 255 is not one of this game's \d+ sides$")

MANIFEST = """oabrain: 1
id: kingdoms-patrol
name: "Kingdoms Patrol"
version: "1.0"
author:
  name: "Ridge Testers"
description: "Moves every unit."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: patrol
    name: "Patrol"
    difficulty: easy
"""

SCRIPT = """local hooks = {}
function hooks.start()
  brain.interface(2)
end
function hooks.onTick(tick)
  local units = me:units()
  for i = 1, #units do
    local unit = units[i]
    unit:move({x = unit.x + 256, y = unit.y, z = unit.z})
  end
end
return hooks
"""


# The record the installer writes beside a package it installed from a file.
ORIGIN_RECORD = "oa-origin: 1\norigin: file\nsha256: " + "0" * 64 + "\ninstalled: 2026-12-20\n"


BUILD_SCRIPT = """local hooks = {}
function hooks.start()
  brain.interface(2)
end
function hooks.onTick(tick)
  local units = me:units()
  if tick == 15 then
    while true do end
  end
  if tick == 30 then
    local monarch = units[1]
    monarch:build("ARAKEEP", {x = monarch.x + 300, y = monarch.y, z = monarch.z + 300})
  end
  if tick % 300 == 150 then
    for i = 1, #units do
      units[i]:queue("ARASWORD", 2)
    end
  end
end
return hooks
"""


def plant(folder, script=SCRIPT, brain_id="kingdoms-patrol"):
    """Writes a brain package."""
    folder.mkdir(parents=True, exist_ok=True)
    manifest = MANIFEST.replace("id: kingdoms-patrol", f"id: {brain_id}")
    (folder / "oabrain.yaml").write_text(manifest, encoding="utf-8")
    (folder / "brain.lua").write_text(script, encoding="utf-8")


def keep_older_version(folder):
    """Writes what an update leaves: the origin record, and the version it replaced."""
    (folder / ".oa-origin.yaml").write_text(ORIGIN_RECORD, encoding="utf-8")
    kept = folder / ".backup"
    kept.mkdir()
    older = MANIFEST.replace('version: "1.0"', 'version: "0.9"')
    (kept / "oabrain.yaml").write_text(older, encoding="utf-8")
    (kept / "brain.lua").write_text('error("the older version")\n', encoding="utf-8")
    (kept / ".oa-origin.yaml").write_text(ORIGIN_RECORD, encoding="utf-8")


def launch(native, game_dir, work, user, preferences, seats, ticks, levels=None, sides=None):
    """Runs one headless Kingdoms brain match. Returns status and output."""
    environment = dict(
        os.environ,
        SDL_VIDEO_DRIVER="dummy",
        SDL_AUDIO_DRIVER="dummy",
        SDL_RENDER_DRIVER="software",
    )
    command = [
        *RUNNER,
        str(native),
        "--game",
        "kingdoms",
        "--game-dir",
        str(game_dir),
        "--headless-check",
        "--skip-intro",
        "--mute",
        "--preferences-file",
        str(preferences),
        "--user-folder",
        str(user),
        "--brain-match",
        seats,
        "--brain-map",
        MAP,
        "--seed",
        SEED,
        "--match-ticks",
        ticks,
    ]
    if levels is not None:
        command.extend(["--brain-levels", levels])
    if sides is not None:
        command.extend(["--brain-sides", sides])
    result = subprocess.run(
        command,
        cwd=work,
        env=environment,
        timeout=RUN_TIMEOUT_SECONDS,
        check=False,
        capture_output=True,
        text=True,
        errors="replace",
    )
    return result.returncode, result.stdout + result.stderr


def report_lines(output):
    """The lines the brain match printed."""
    return [line for line in output.splitlines() if line.startswith("brain match: ")]


def end_and_digest(lines):
    """The end line and the digest, or None when either is missing."""
    end = None
    digest = None
    for line in lines:
        if END.match(line):
            end = line
        found = DIGEST.match(line)
        if found:
            digest = found.group(1)
    if end is None or digest is None:
        return None
    return end, digest


def play(native, game_dir, work, seats, ticks=PAIR_TICKS):
    """One fresh home and one run of the two seats."""
    work.mkdir(parents=True, exist_ok=True)
    user = work / "user"
    user.mkdir()
    preferences = native_offline.ensure(work / "preferences.conf")
    return launch(native, game_dir, work, user, preferences, seats, ticks)


def built_in_pair(native, game_dir, work, sides=None):
    """Both seats are the built-in player, one easy and one medium."""
    work.mkdir(parents=True, exist_ok=True)
    user = work / "user"
    user.mkdir()
    preferences = native_offline.ensure(work / "preferences.conf")
    return launch(
        native,
        game_dir,
        work,
        user,
        preferences,
        "builtin,builtin",
        BOTH_TICKS,
        "easy,medium",
        sides,
    )


def unit_counts(lines):
    """Each seat's unit count from the report."""
    counts = {}
    for line in lines:
        found = UNITS.match(line)
        if found:
            counts[found.group(1)] = int(found.group(2))
    return counts


def digest_of(lines):
    """The report's digest, or None."""
    for line in lines:
        found = DIGEST.match(line)
        if found:
            return found.group(1)
    return None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--native", required=True)
    parser.add_argument("--game", required=True)
    args = parser.parse_args()
    if args.game != "kingdoms":
        sys.exit(f"--game must be kingdoms, not {args.game}")
    game_dir = os.environ.get("OA_KINGDOMS_GAME_DIR")
    if not game_dir:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    native = Path(args.native)
    with tempfile.TemporaryDirectory() as scratch:
        root = Path(scratch)
        package = root / "patrol"
        plant(package)
        keep_older_version(package)
        status, output = built_in_pair(native, game_dir, root / "both")
        print(output, end="" if output.endswith("\n") or output == "" else "\n")
        if status != 0:
            sys.exit(f"built-in pair exited {status}")
        both_lines = report_lines(output)
        if not any("level easy" in line for line in both_lines) or not any(
            "level medium" in line for line in both_lines
        ):
            sys.exit("built-in pair did not keep easy and medium")
        counts = {}
        for line in both_lines:
            found = UNITS.match(line)
            if found:
                counts[found.group(1)] = int(found.group(2))
        if counts.get("1", 0) < 2 or counts.get("2", 0) < 2:
            sys.exit(f"built-in pair did not build on both seats: {counts}")
        status, output = built_in_pair(native, game_dir, root / "sided", SIDES)
        print(output, end="" if output.endswith("\n") or output == "" else "\n")
        if status != 0:
            sys.exit(f"built-in pair on sides {SIDES} exited {status}")
        sided_lines = report_lines(output)
        for wanted in (
            "brain match: seat 1 built-in level easy side 3",
            "brain match: seat 2 built-in level medium side 2",
        ):
            if wanted not in sided_lines:
                sys.exit(f"built-in pair on sides {SIDES} did not print: {wanted}")
        sided_counts = unit_counts(sided_lines)
        if sided_counts.get("1", 0) < 2 or sided_counts.get("2", 0) < 2:
            sys.exit(f"built-in pair on sides {SIDES} did not build on both seats: {sided_counts}")
        if digest_of(sided_lines) is None or digest_of(sided_lines) == digest_of(both_lines):
            sys.exit(f"built-in pair on sides {SIDES} played as the pair on sides 0 and 1")
        status, output = built_in_pair(native, game_dir, root / "lacked", "0,255")
        print(output, end="" if output.endswith("\n") or output == "" else "\n")
        if status != 1:
            sys.exit(f"a missing side exited {status}, not 1")
        if not any(LACKED.match(line) for line in report_lines(output)):
            sys.exit("a missing side was not named")
        if any(END.match(line) for line in report_lines(output)):
            sys.exit("a missing side still played")
        runs = []
        for index in (1, 2):
            status, output = play(native, game_dir, root / f"run-{index}", f"{package},builtin")
            print(output, end="" if output.endswith("\n") or output == "" else "\n")
            if status != 0:
                sys.exit(f"run {index} exited {status}")
            found = end_and_digest(report_lines(output))
            if found is None:
                sys.exit(f"run {index} did not end last-standing with a digest")
            runs.append(found)
        if runs[0] != runs[1]:
            sys.exit(f"runs differ: {runs[0]} and {runs[1]}")
        if runs[0] != (END_LINE, DIGEST_TEXT):
            sys.exit(f"end is {runs[0]}, not {(END_LINE, DIGEST_TEXT)}")
        status, output = play(native, game_dir, root / "swapped", f"builtin,{package}")
        print(output, end="" if output.endswith("\n") or output == "" else "\n")
        if status != 0:
            sys.exit(f"swapped run exited {status}")
        swapped = end_and_digest(report_lines(output))
        if swapped != (SWAPPED_LINE, SWAPPED_DIGEST):
            sys.exit(f"swapped end is {swapped}, not {(SWAPPED_LINE, SWAPPED_DIGEST)}")
        builder = root / "builder"
        plant(builder, BUILD_SCRIPT, "kingdoms-builder")
        status, output = play(native, game_dir, root / "build", f"{builder},builtin", BUILD_TICKS)
        print(output, end="" if output.endswith("\n") or output == "" else "\n")
        if status != 0:
            sys.exit(f"build run exited {status}")
        build_lines = report_lines(output)
        built = {}
        for line in build_lines:
            found = UNITS.match(line)
            if found:
                built[found.group(1)] = int(found.group(2))
        if any("seat 1 stopped" in line for line in build_lines):
            sys.exit("the building brain stopped")
        # The monarch, the Barracks, and at least one Swordsman.
        if built.get("1", 0) < 3:
            sys.exit(f"the building brain's seat did not build: {built}")
        if "ARASWORD" not in output:
            sys.exit("no Swordsman was trained")
        print(f"kingdoms brain match: {runs[0][0]} digest {runs[0][1]}")


if __name__ == "__main__":
    main()
