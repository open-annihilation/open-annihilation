#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The host of a Kingdoms LAN battle draws lots for a god.

A host and a guest enter a battle from the menus, both with a mod folder whose
gods definition brings a god to every game, three seconds in, and whose Aramon
monarch attracts gods as a priest does. The check requires:

- the host draws that second and the guest takes it over;
- each player's monarch is joined by the god of its side, and both games end
  with the same units;
- both games' recordings play to the same end, so they hold the second too.

A second battle has a fixed seed. It draws no lots, so that a check with a seed
plays the same battle every time.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import shutil
import sys

from check_native_lan_match import DIGEST, watch
from check_native_mod_unit import HEALTH, extract
from kingdoms_lan import SEAT, fail, play

# Minutes: the window opens and closes at three seconds.
GODS = "[TIMING]\n{\n\tGameChance = 1;\n\tAppearTimeMin = 0.05;\n\tAppearTimeMax = 0.05;\n}\n"
SECOND = 3
TICKS = 150  # the god comes at tick 90
DUE = re.compile(r"^Kingdoms god appearance second (\d+)$", re.M)
UNIT = re.compile(r"^FINAL slot (\d+) (\S+) ", re.M)


def seconds(texts):
    """The second each game holds for the god."""
    return [DUE.findall(text) for text in texts]


def gods(text):
    """The side of each seat, and the sides of the gods among its units at the end."""
    units = [(int(slot), kind) for slot, kind in UNIT.findall(text)]
    return [
        (side, [kind.removesuffix("GOD") for slot, kind in units
                if int(first) <= slot <= int(last) and kind.endswith("GOD")])
        for _seat, _status, side, first, last, _label in SEAT.findall(text)
    ]  # fmt: skip


def write_mod(tool, scratch):
    """A mod folder with the gods definition and the installed monarch, which now attracts gods."""
    install = os.environ.get("OA_KINGDOMS_GAME_DIR")
    if not install:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    mod = scratch / "mod"
    (mod / "gamedata").mkdir(parents=True)
    (mod / "gamedata" / "gods.tdf").write_text(GODS, encoding="ascii")
    stock = scratch / "ARAKING.fbi"
    extract(tool, Path(install), "units/ARAKING.fbi", stock)
    changed, count = HEALTH.subn(rb"\tattractsgods = 1;\r\n\g<0>", stock.read_bytes(), count=1)
    if count != 1:
        sys.exit("ARAKING.fbi has no maxdamage line")
    (mod / "units").mkdir()
    (mod / "units" / "ARAKING.fbi").write_bytes(changed)
    return mod


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--tool", required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    command = [*command, "--mod-dir", str(write_mod(args.tool, args.scratch))]
    ticks = ["--match-ticks", str(TICKS)]

    def drawn(folder, _name):
        return [*ticks, "--net-record", str(folder / "match.tkd")]

    with ThreadPoolExecutor(2 if sys.platform.startswith("linux") else 1) as pool:
        lots = pool.submit(play, command, args.scratch / "lots", drawn)
        seeded = pool.submit(
            play, command, args.scratch / "seeded", lambda _folder, _name: [*ticks, "--seed", "7"], pair=2
        )
        (texts, logs), (fixed, fixed_logs) = lots.result(), seeded.result()

    if seconds(texts) != [[str(SECOND)]] * 2:
        fail(f"the games hold {seconds(texts)} as the god's second, not {SECOND}", logs)
    for text in texts:
        found = gods(text)
        if len(found) != 2 or any(joined != [side] for side, joined in found):
            fail(f"not every player has the god of its side: {found}", logs)
    ends = [DIGEST.findall(text) for text in texts]
    if len(ends[0]) != 1 or ends[0] != ends[1]:
        fail(f"the games ended with different units: {ends}", logs)

    recordings = {name: args.scratch / "lots" / name / "match.tkd" for name in ("host", "join")}
    watched, watch_logs = watch(command, args.scratch, recordings, TICKS)
    if [DIGEST.findall(text) for text in watched] != ends:
        fail(f"a recording did not end as the games did: {ends}", watch_logs)

    if seconds(fixed) != [["0"]] * 2:
        fail(f"a battle with a fixed seed holds {seconds(fixed)} as the god's second", fixed_logs)
    print(f"Kingdoms LAN: the god came at second {SECOND} in both games and both recordings, {ends[0][0]}")


if __name__ == "__main__":
    main()
