#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that a raised weapon-types limit keeps a mod's weapons and logs the rest.

A headless skirmish over the ridge-wide fixture (limits.weapon-types 1024,
with one weapon section past that limit) must exit 0 and print, once, the
line that names the limit and the highest left-out ID. The same skirmish
over the installation alone must exit 0 and print no such line.
"""
from pathlib import Path
import tempfile

import native_check


TICKS = 30
SEED = 4242
# The fixture's ridge-wide profile leaves one section out: ID 2000, past 1024.
LEFT_OUT = (
    "open-annihilation: weapons: 1 weapon section has an ID past the limit of "
    "1024 weapon types and is left out; the highest ID is 2000"
)


def past_limit_lines(text):
    return [line for line in text.splitlines() if "weapons:" in line and "past the limit" in line]


def skirmish(native, game_dir, workdir, mod_dir):
    return native_check.play(
        native, game_dir, workdir, "preferences", "--headless-check", "--match-ticks", TICKS,
        "--seed", SEED, rows=(), mod_dir=mod_dir, status=None, timeout=600)


def require_ok(result, name):
    if result.returncode != 0:
        print(result.stdout + result.stderr, end="")
        raise SystemExit(f"{name} exited with {result.returncode}")
    return result.stdout + result.stderr


def main():
    args = native_check.arguments(__doc__, fixture_dir={"type": Path, "required": True})
    native = args.native
    game_dir = args.game_dir
    fixture = args.fixture_dir / "ridge-wide"
    if not fixture.is_dir():
        raise SystemExit(f"{fixture} is not a directory")
    with tempfile.TemporaryDirectory(
        prefix="native-weapon-table-", dir=args.scratch_root
    ) as temporary:
        workdir = Path(temporary)
        wide = require_ok(skirmish(native, game_dir, workdir, fixture), "ridge-wide")
        found = past_limit_lines(wide)
        if found != [LEFT_OUT]:
            raise SystemExit(f"ridge-wide logged {found}, not the one left-out line")
        stock = require_ok(skirmish(native, game_dir, workdir, None), "the installation")
        stock_lines = past_limit_lines(stock)
        if stock_lines:
            raise SystemExit(f"the installation logged {stock_lines}")
    print("native weapon table: ridge-wide logs ID 2000 past 1024 once; the installation does not")


if __name__ == "__main__":
    native_check.run(main, "weapon table")
