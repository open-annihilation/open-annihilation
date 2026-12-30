#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Classic Kingdoms plays the match the built-in computer player plays.

Each battle is played headless four times from one seed: with the built-in
player in both seats, with Classic Kingdoms in shadow beside it, with the
Classic Kingdoms that travels beside the game in both seats, and with an
installed copy that has been altered, which this build's own copy replaces.
The four --trace-digest streams, one record of the world and the random state
for each tick, are the same bytes. The shadow says that both start the same
and that no section differs.

The control is a copy in shadow with one decision changed: a building replaces
the one drawn before it also when the draw is exactly its weight. The shadow has to name a tick where it
differs. The match it runs beside still plays unchanged.
"""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import struct
import sys
import tempfile

import native_check

RUN_TIMEOUT_SECONDS = 240
TICKS = 6000
BRAIN = "classic-kingdoms"

# The map, the two sides, and the seed.
BATTLES = (
    ("Athri Cay", ("Veruna", "Aramon"), 3),
    ("Alkhest Quadrille", ("Taros", "Zhon"), 12),
)

# A trace is a head of 16 bytes and one record of 24 bytes for each tick. A
# record begins with its frame and its tick.
TRACE_HEAD = 16
TRACE_RECORD = 24

SHADOW_SAME = re.compile(r"^brain shadow: seat (\d+): start same, \d+ ticks, no difference")
SHADOW_FOUND = re.compile(r"^brain shadow: seat (\d+): .*first difference at tick (\d+) in [a-z-]+")
# The decision the control changes, in lua/place.lua, and what it becomes.
DECISION = "if draw(total) < weight then"
OTHER_DECISION = "if draw(total) <= weight then"
OWN_COPY = "the Classic Kingdoms that comes with the game plays this seat"


def launch(native, game_dir, work, battle, seats, ticks, installed=None, extra=()):
    """Plays one battle. Returns its trace and what it printed."""
    level, (first, second), seed = battle
    user = work / "user"
    user.mkdir(parents=True)
    if installed is not None:
        shutil.copytree(installed, user / "Brains" / BRAIN)
    events = work / "events.json"
    sides = {"player": first, "computer": second, "both_computers": True}
    events.write_text(json.dumps({"steps": [], "sides": sides}), encoding="utf-8")
    trace = work / "match.trace"
    result = native_check.play(
        native, game_dir, work, "match", "--game", "kingdoms", "--headless-check",
        "--brain-match", f"{seats},{seats}", "--brain-map", level, "--seed", seed,
        "--match-ticks", ticks, "--trace-digest", trace, "--input-events", events, *extra,
        user_folder=user, timeout=RUN_TIMEOUT_SECONDS)
    return trace.read_bytes(), native_check.printed(result)


def first_difference(one, two):
    """The first tick two traces differ at, or None."""
    if one == two:
        return None
    for at in range(TRACE_HEAD, max(len(one), len(two)), TRACE_RECORD):
        ours, theirs = one[at : at + TRACE_RECORD], two[at : at + TRACE_RECORD]
        if ours != theirs:
            return struct.unpack_from("<2I", ours or theirs)[1]
    return 0


def last_tick(trace):
    """The tick of a trace's last record."""
    return struct.unpack_from("<2I", trace, len(trace) - TRACE_RECORD)[1]


def altered(package, folder):
    """A copy of the package that decides one thing otherwise."""
    shutil.copytree(package, folder)
    script = folder / "lua" / "place.lua"
    text = script.read_text(encoding="utf-8")
    if text.count(DECISION) != 1:
        sys.exit(f"lua/place.lua has {text.count(DECISION)} lines '{DECISION}', not one")
    script.write_text(text.replace(DECISION, OTHER_DECISION), encoding="utf-8")
    return folder


def check_battle(native, game_dir, root, package, changed, battle):
    """One battle, played the four ways."""
    level = battle[0]
    plain, _ = launch(native, game_dir, root / "built-in", battle, "builtin", TICKS)
    if last_tick(plain) != TICKS:
        sys.exit(f"{level} ended at tick {last_tick(plain)}, not {TICKS}")
    shadowed, output = launch(
        native, game_dir, root / "shadow", battle, "builtin", TICKS,
        extra=("--brain-shadow", package),
    )  # fmt: skip
    seats = {found.group(1) for found in map(SHADOW_SAME.match, output.splitlines()) if found}
    if len(seats) != 2:
        print(output, end="")
        sys.exit(f"{level}: the shadow does not say that both seats are the same")
    shipped, shipped_output = launch(native, game_dir, root / "shipped", battle, BRAIN, TICKS)
    if OWN_COPY in shipped_output:
        sys.exit(f"{level}: a seat with nothing installed says a copy was replaced")
    replaced, replaced_output = launch(
        native, game_dir, root / "replaced", battle, BRAIN, TICKS, installed=changed
    )
    if OWN_COPY not in replaced_output:
        print(replaced_output, end="")
        sys.exit(f"{level}: the altered copy was not replaced")
    for name, trace in (("shadow", shadowed), ("shipped", shipped), ("replaced", replaced)):
        tick = first_difference(plain, trace)
        if tick is not None:
            sys.exit(f"{level}: {name} differs from the built-in player at tick {tick}")
    print(f"classic kingdoms: {level}: {TICKS} ticks alike")


def check_control(native, game_dir, root, changed, battle):
    """An altered package in shadow is found out and changes nothing."""
    plain, _ = launch(native, game_dir, root / "plain", battle, "builtin", TICKS)
    trace, output = launch(
        native, game_dir, root / "control", battle, "builtin", TICKS,
        extra=("--brain-shadow", changed),
    )  # fmt: skip
    found = [SHADOW_FOUND.match(line) for line in output.splitlines()]
    ticks = [int(line.group(2)) for line in found if line]
    if not ticks:
        print(output, end="")
        sys.exit("the shadow did not find the altered package")
    if trace != plain:
        sys.exit("a shadow that differs changed the match")
    print(f"classic kingdoms: the altered package differs from tick {min(ticks)}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--native", required=True, type=Path)
    parser.add_argument("--game", required=True, choices=["kingdoms"])
    parser.add_argument("--brain", required=True, type=Path)
    args = parser.parse_args()
    game_dir = os.environ.get("OA_KINGDOMS_GAME_DIR")
    if not game_dir:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    with tempfile.TemporaryDirectory() as scratch:
        root = Path(scratch)
        changed = altered(args.brain, root / "altered")
        for index, battle in enumerate(BATTLES):
            check_battle(args.native, game_dir, root / f"battle-{index}", args.brain, changed, battle)
        check_control(args.native, game_dir, root / "control", changed, BATTLES[0])


if __name__ == "__main__":
    main()
