#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Home Levy is the Kingdoms example, measured against the built-in player.

Both matches are Alkhest Quadrille, seed 1. The example plays seat 1 on
side 0 against the built-in player on side 1, and seat 2 on side 2 against
the built-in player on side 1. These are the runs' own results. The example
does not win either match. A changed line fails the check.
"""

import argparse
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

# Importing wraps subprocess.run and adds an offline preferences file.
import native_offline

RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))
MAP = "Alkhest Quadrille"
MATCH_TICKS = "54000"
RUN_TIMEOUT_SECONDS = 240

# Measured on the running game. A second run of each pairing prints the same
# lines, including the digest.
SEAT_ONE = (
    "brain match: map Alkhest Quadrille seed 1 ticks 54000",
    "brain match: seat 1 home-levy 1.0 level levy side 0",
    "brain match: seat 2 built-in level hard side 1",
    "brain match: end tick 53156 winner seat 2 reason last-standing",
    "brain match: seat 1 units 0 built 0 lost 0 kills 0 metal 1 energy 0 "
    "metal-produced 0 energy-produced 0 instructions 3114946 status playing",
    "brain match: seat 2 units 55 built 0 lost 0 kills 0 metal 0 energy 0 "
    "metal-produced 0 energy-produced 0 instructions - status built-in",
    "brain match: digest 702c8f8b58b74beb",
)
SEAT_TWO = (
    "brain match: map Alkhest Quadrille seed 1 ticks 54000",
    "brain match: seat 1 built-in level hard side 1",
    "brain match: seat 2 home-levy 1.0 level levy side 2",
    "brain match: end tick 53112 winner seat 1 reason last-standing",
    "brain match: seat 1 units 47 built 0 lost 0 kills 0 metal 0 energy 0 "
    "metal-produced 0 energy-produced 0 instructions - status built-in",
    "brain match: seat 2 units 0 built 0 lost 0 kills 0 metal 1 energy 0 "
    "metal-produced 0 energy-produced 0 instructions 3805034 status playing",
    "brain match: digest 628b2b4058dc2d74",
)


def launch(native, game_dir, work, seats, sides, seed):
    """Runs one headless Kingdoms brain match. Returns status and output."""
    work.mkdir(parents=True, exist_ok=True)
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
        "--brain-match",
        seats,
        "--brain-sides",
        sides,
        "--brain-map",
        MAP,
        "--seed",
        seed,
        "--match-ticks",
        MATCH_TICKS,
    ]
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


def require_lines(output, expected, label):
    """Exits when any measured report line is missing."""
    lines = output.splitlines()
    for expected_line in expected:
        if expected_line not in lines:
            sys.exit(f"{label} did not print: {expected_line}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--native", required=True, type=Path)
    parser.add_argument("--brain", required=True, type=Path)
    parser.add_argument("--game", required=True)
    args = parser.parse_args()
    if args.game != "kingdoms":
        sys.exit(f"--game must be kingdoms, not {args.game}")
    game_dir = os.environ.get("OA_KINGDOMS_GAME_DIR")
    if not game_dir:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    if not args.brain.is_dir():
        sys.exit(f"brain package is missing: {args.brain}")
    cases = (
        ("seat 1 side 0", f"{args.brain},builtin", "0,1", "1", SEAT_ONE),
        ("seat 2 side 2", f"builtin,{args.brain}", "1,2", "1", SEAT_TWO),
    )
    with tempfile.TemporaryDirectory() as scratch:
        root = Path(scratch)
        for index, (label, seats, sides, seed, expected) in enumerate(cases, start=1):
            status, output = launch(
                args.native, game_dir, root / f"run-{index}", seats, sides, seed
            )
            print(output, end="" if output.endswith("\n") or output == "" else "\n")
            if status != 0:
                sys.exit(f"{label} exited {status}")
            report = [
                line for line in output.splitlines() if line.startswith("brain match:")
            ]
            if any("stopped" in line for line in report):
                sys.exit(f"{label} stopped the example brain")
            require_lines(output, expected, label)
        print("home levy: measured lines on side 0 seat 1 and side 2 seat 2")


if __name__ == "__main__":
    main()
