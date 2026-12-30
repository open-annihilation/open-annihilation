#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A skirmish seats a remembered brain, the default, or the built-in player.

Run A has no brain key and no default: the log has no brains line, and the
preferences file gains no open-annihilation.brains. key. Run B remembers
Steady Commander at firm on place 1. Run C names that brain as the default
and seats it at firm, the level hard takes. Run D remembers Ridge Raider
with no mod played, so the built-in player stays and the log names Ridge.
Run E remembers tide-keeper, which is not installed. Steady Commander is
installed as the Library leaves a brain it has updated: an origin record at
its top, and a .backup that keeps version 1.1 with that version's own origin
record, so runs B and C also show that an updated brain still seats.

Every run is a headless skirmish of 60 ticks, with --skip-intro --mute, its
own preferences file and SkirmishDifficulty 2. Content updates are never, so
the run does not reach a server. Run F plants this build's Classic with one
byte changed in lua/profile.lua and requires that seat still playing. The
script exits 77 when no game data is installed.
"""

from pathlib import Path
import shutil
import tempfile

import native_check
from native_check import require


RUN_TIMEOUT_SECONDS = 900
PLAYS = "brains: player 1 plays steady-commander 1.2 at firm"
RIDGE = "brains: player 1: ridge-raider: Made for ridge; the built-in player plays"
MISSING = "brains: player 1: tide-keeper: it is not installed; the built-in player plays"
CLASSIC_TREE = Path(__file__).resolve().parent.parent / "brains" / "classic"
CLASSIC_SWAP = (
    "brains: player 1: classic: the installed copy is not this build's Classic; "
    "the Classic that comes with the game plays this seat"
)

STEADY_MANIFEST = """oabrain: 1
id: steady-commander
name: "Steady Commander"
version: "1.2"
author:
  name: "Ridge Testers"
description: "Holds the line."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: calm
    name: "Calm"
    difficulty: easy
  - id: steady
    name: "Steady"
    difficulty: medium
  - id: firm
    name: "Firm"
    difficulty: hard
options:
  aggression:
    type: "choice"
    label: "Aggression"
    values: ["low", "high"]
    default: "low"
"""

RIDGE_MANIFEST = """oabrain: 1
id: ridge-raider
name: "Ridge Raider"
version: "2.0"
author:
  name: "Ridge Testers"
description: "Raids early."
tags: ["rush"]
works-with: ["ridge >= 28"]
levels:
  - id: raid
    name: "Raid"
    difficulty: hard
"""

BRAIN_SCRIPT = "local hooks = {}\nreturn hooks\n"

# The record the installer writes beside a package it installed from a file.
ORIGIN_RECORD = "oa-origin: 1\norigin: file\nsha256: " + "0" * 64 + "\ninstalled: 2026-12-20\n"


def install_brains(user):
    """Writes the two scratch brains, each a manifest and an empty hook table.

    Steady Commander also holds what an update leaves: its origin record, and
    a .backup of version 1.1 with that version's origin record.
    """
    packages = {
        "steady-commander": STEADY_MANIFEST,
        "ridge-raider": RIDGE_MANIFEST,
    }
    for brain_id, manifest in packages.items():
        folder = user / "Brains" / brain_id
        folder.mkdir(parents=True)
        (folder / "oabrain.yaml").write_text(manifest, encoding="utf-8")
        (folder / "brain.lua").write_text(BRAIN_SCRIPT, encoding="utf-8")
    steady = user / "Brains" / "steady-commander"
    (steady / ".oa-origin.yaml").write_text(ORIGIN_RECORD, encoding="utf-8")
    kept = steady / ".backup"
    kept.mkdir()
    older = STEADY_MANIFEST.replace('version: "1.2"', 'version: "1.1"')
    (kept / "oabrain.yaml").write_text(older, encoding="utf-8")
    (kept / "brain.lua").write_text(BRAIN_SCRIPT, encoding="utf-8")
    (kept / ".oa-origin.yaml").write_text(ORIGIN_RECORD, encoding="utf-8")


def seat_line(brain_id, level):
    """One remembered seat, place 1, as a preferences row."""
    if level:
        text = (
            '{"seats":[{"brain":"' + brain_id + '","level":"' + level + '","place":1}]}'
        )
    else:
        text = '{"seats":[{"brain":"' + brain_id + '","place":1}]}'
    return "open-annihilation.brains.skirmish", text


def launch(native, game_dir, work, user, *rows, ticks="60", extra=()):
    """Runs one headless skirmish at hard in a folder. Returns the status and the combined log."""
    work.mkdir()
    return native_check.launch(
        native, game_dir, work, "skirmish", "--headless-check", "--match-ticks", ticks, *extra,
        rows=[("Total Annihilation|SkirmishDifficulty", "2"), *rows], user_folder=user,
        timeout=RUN_TIMEOUT_SECONDS)


def lines_with(output, phrase):
    """The log lines that hold a phrase."""
    return [line for line in output.splitlines() if phrase in line]


def main():
    args = native_check.arguments(__doc__)
    game_dir = args.game_dir
    if not game_dir.is_dir():
        print("brain seats: skipped, no installed game")
        return 77
    native = args.native
    scratch_root = args.scratch_root
    with tempfile.TemporaryDirectory(prefix="native-brain-seats-", dir=scratch_root) as temporary:
        work = Path(temporary)
        user = work / "user"
        install_brains(user)

        none = work / "none"
        status, output = launch(native, game_dir, none, user)
        require(status == 0, output, f"run A exited with {status}")
        require(not lines_with(output, "brains:"), output, "run A logged a brain seat")
        stored = (none / "skirmish.conf").read_text(encoding="utf-8", errors="replace")
        require(
            "open-annihilation.brains." not in stored,
            output,
            "run A wrote a brains key",
        )
        print("brain seats: run A seated none")

        firm = work / "firm"
        status, output = launch(native, game_dir, firm, user, seat_line("steady-commander", "firm"))
        require(status == 0, output, f"run B exited with {status}")
        require(len(lines_with(output, PLAYS)) == 1, output, "run B did not play Steady Commander at firm")
        print(f"brain seats: run B {PLAYS}")

        default = work / "default"
        status, output = launch(native, game_dir, default, user,
                                ("open-annihilation.brain.default", "steady-commander"))
        require(status == 0, output, f"run C exited with {status}")
        require(len(lines_with(output, PLAYS)) == 1, output, "run C did not play the default at firm")
        print(f"brain seats: run C {PLAYS}")

        ridge = work / "ridge"
        status, output = launch(native, game_dir, ridge, user, seat_line("ridge-raider", ""))
        require(status == 0, output, f"run D exited with {status}")
        require(len(lines_with(output, RIDGE)) == 1, output, "run D did not leave the built-in player")
        require(
            not lines_with(output, "plays ridge-raider"),
            output,
            "run D seated Ridge Raider",
        )
        print(f"brain seats: run D {RIDGE}")

        missing = work / "missing"
        status, output = launch(native, game_dir, missing, user, seat_line("tide-keeper", ""))
        require(status == 0, output, f"run E exited with {status}")
        require(len(lines_with(output, MISSING)) == 1, output, "run E did not say tide-keeper is not installed")
        print(f"brain seats: run E {MISSING}")

        profile = CLASSIC_TREE / "lua" / "profile.lua"
        require(profile.is_file(), "", f"brains/classic is not at {CLASSIC_TREE}")
        classic_user = work / "classic-user"
        shutil.copytree(CLASSIC_TREE, classic_user / "Brains" / "classic")
        stale_profile = classic_user / "Brains" / "classic" / "lua" / "profile.lua"
        stale_profile.write_bytes(stale_profile.read_bytes() + b"\n")
        classic = work / "classic"
        trace = classic / "trace.txt"
        status, output = launch(native, game_dir, classic, classic_user, seat_line("classic", "hard"),
                                ticks="300", extra=["--brain-trace", trace])
        require(status == 0, output, f"run F exited with {status}")
        require(len(lines_with(output, CLASSIC_SWAP)) == 1, output, "run F did not say the game's Classic plays")
        require("plays classic " in output, output, "run F did not seat classic")
        traced = trace.read_text(encoding="utf-8", errors="replace")
        require("tick 200 seat 1 brain" in traced, output + traced, "run F was not still playing at tick 200")
        print("brain seats: run F stale classic still playing")
    return 0


if __name__ == "__main__":
    native_check.run(main, "brain seats")
