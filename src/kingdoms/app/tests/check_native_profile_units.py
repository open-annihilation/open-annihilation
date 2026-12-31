#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play matches with the unit limits of a mod's profile (limits.units-per-player).

Usage: check_native_profile_units.py GAME [ARGUMENT...]

Each case starts a match by its map's name from the command line, or from the
battle room with the Units slider left alone, dragged to its right end or to its
left one. The report of the match names its limit and its unit slots.
"""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import sys
import tempfile

from battle_steps import click, measured_run, native_offline

PROFILE = """oamod: 1
id: unit-limits
name: Unit Limits
version: "1"
requires: {{base: tak-30bb, catalogue: 1}}
author: {{name: unknown}}
packaging: {{revision: 1, date: 2027-01-01, packager: Open Annihilation}}
{limits}
"""
LIMITS = "limits: {{units-per-player: {}}}"
HIGH = LIMITS.format("{default: 500}")
LOW = LIMITS.format("{default: 20, max: 30}")
RANGE = LIMITS.format("{default: 90, min: 60, max: 120}")
UNIT_LIMIT = "open-annihilation.unit-limit"
SLIDER = 224
LEFT, RIGHT = 400, 571


def dragged(thumb, end):
    """Carries the slider's thumb from where it is to beyond one end of its track."""
    return [{"kind": "pointer_move", "x": thumb, "y": SLIDER}, {"kind": "button_down"},
            {"kind": "pointer_move", "x": 500, "y": SLIDER},
            {"kind": "pointer_move", "x": end, "y": SLIDER}, {"kind": "button_up"}]


# Where the thumb is at the left end of its track and half way along it.
AT_LEFT, HALF_WAY = 435, 494
# name, the profile's limits or None for no mod, the stored unit limit, how it starts, units a seat
CASES = (
    ("command line, no mod", None, None, "line", 150),
    ("command line, no limits", "", None, "line", 150),
    ("command line, 500", HIGH, None, "line", 500),
    ("command line, 20", LOW, None, "line", 20),
    ("room, no limits", "", None, None, 150),
    ("room, 500", HIGH, None, None, 500),
    ("room, 20", LOW, None, None, 20),
    ("room, up to 30", LOW, None, dragged(AT_LEFT, RIGHT), 30),
    ("room, up to 120", RANGE, None, dragged(HALF_WAY, RIGHT), 120),
    ("room, down to 60", RANGE, None, dragged(HALF_WAY, LEFT), 60),
    ("room, the player's 70", RANGE, 70, None, 70),
    ("room, the player's 1500", RANGE, 1500, dragged(HALF_WAY, RIGHT), 120),
    ("room, the player's 50", RANGE, 50, None, 60),
)


def play(command, case):
    """Plays one case and requires its unit limit."""
    name, limits, stored, how, units = case
    with tempfile.TemporaryDirectory(prefix="oa-profile-units-") as folder:
        home = Path(folder)
        extra = []
        if limits is not None:
            mod = home / "mod"
            mod.mkdir()
            (mod / "oamod.yaml").write_text(PROFILE.format(limits=limits), encoding="utf-8")
            extra = ["--mod-dir", mod]
        if stored is not None:
            (home / "preferences.conf").write_text(
                native_offline.preferences_text((UNIT_LIMIT, stored)), encoding="utf-8")
        if how == "line":
            extra += ["--terrain", "abnar's terrace"]
            script, frames = {"steps": [], "play_past_end": True}, 1
        else:
            steps = [None, click(121, 298), *([how] if how else []), click(563, 432)]
            script = {"steps": [{"frame": at, "events": step} for at, step in enumerate(steps, 1) if step]}
            frames = len(steps)
        measured_run([*command, "--match-ticks", "30", "--seed", "7", *extra], name, home, script, frames,
                     f"Unit pool: {units * 10 + 1} slots, {units} per seat, one spare\n")
    return f"{name}: {units} units a seat"


def main(command):
    with ThreadPoolExecutor(4) as pool:
        for line in pool.map(lambda case: play(command, case), CASES):
            print(line, flush=True)


if __name__ == "__main__":
    main(sys.argv[1:])
