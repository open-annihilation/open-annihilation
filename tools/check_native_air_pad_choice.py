#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that damaged aircraft waiting for an occupied repair pad go to free ones.

A headless skirmish is staged with ten of the local player's stealth
fighters (CORVAMP), left with 30% of their health and sent on patrol beside
one Core air repair pad (CORASP), which seats one aircraft at a time. Each
breaks off for the only pad its owner's pad list holds. Two more pads are
placed beside it while they wait. An aircraft that finds its pad occupied as
it circles it, or is turned away from it, makes for the nearest free pad in
reach instead; 3.1c keeps the pad it drew and waits for it.

Every fighter must make for a pad, each of the two later pads must hold
fighters and repair them, and by the end of the run every fighter must have
been set down on a pad and repaired.
"""
from pathlib import Path
import tempfile

from check_native_air_pads import history, UNIT_LINE, VTOL_LANDING
from native_battle import play_stage
import native_check
from native_check import fail


SEED = 4242
TICKS = 3000
PAD = "CORASP"
FIGHTER = "CORVAMP"
FIGHTERS = 10
# The match tick the two later pads are placed on, after every fighter has
# made for the first.
LATER_PADS = 400


def run(arguments, workdir, name, stage, ticks):
    return play_stage(arguments.native, arguments.game_dir, workdir, name, stage, ticks,
                      "--seed", SEED)


def origin(arguments, workdir):
    """The local commander's map pixel, from where the stage's first unit stands."""
    result, _ = run(arguments, workdir, "origin", f"unit 0 {PAD} 0 0\n", 1)
    units = UNIT_LINE.findall(result.stdout)
    if not units:
        fail(result, "the origin run placed nothing")
    return int(units[0][2]), int(units[0][3])


def repaired_on(rows):
    """The pads a fighter was set down on and repaired by, in the order it used them."""
    pads = []
    for (_, health, parent, _), (_, later, still, _) in zip(rows, rows[1:]):
        if parent and still == parent and later > health and (not pads or pads[-1] != parent):
            pads.append(parent)
    return pads


def main():
    arguments = native_check.arguments(__doc__)
    with tempfile.TemporaryDirectory(dir=arguments.scratch_root) as scratch:
        workdir = Path(scratch)
        x, z = origin(arguments, workdir)
        fighters = [f"place 0 {FIGHTER} {x + 100 + 40 * (i % 5)} {z - 150 + 40 * (i // 5)}"
                    for i in range(FIGHTERS)]
        stage = "\n".join([
            "# Damaged fighters on patrol beside one pad; two more pads come later.",
            "group pad", f"place 0 {PAD} {x + 300} {z}",
            "group fighters", *fighters,
            "group", "health fighters 30", f"patrol fighters {x + 400} {z - 250}",
            f"at {LATER_PADS} group later",
            f"at {LATER_PADS} place 0 {PAD} {x + 420} {z}",
            f"at {LATER_PADS} place 0 {PAD} {x + 540} {z}",
            f"at {LATER_PADS} group", ""])
        result, units = run(arguments, workdir, "spread", stage, TICKS)
        placed = [(int(slot), name) for slot, name, _, _ in UNIT_LINE.findall(result.stdout)]
        pads = [slot for slot, name in placed if name == PAD]
        planes = [slot for slot, name in placed if name == FIGHTER]
        if len(pads) != 3 or len(planes) != FIGHTERS:
            fail(result, f"the stage placed {placed}, not 3 pads and {FIGHTERS} fighters")
        rows = history(units, planes)
    used = {pad: 0 for pad in pads}
    for plane in planes:
        if not any(kind == VTOL_LANDING for _, _, _, kind in rows[plane]):
            fail(result, f"fighter {plane} never made for a pad")
        landed = repaired_on(rows[plane])
        if not landed:
            fail(result, f"fighter {plane} was never set down on a pad and repaired")
        for pad in landed:
            used[pad] += 1
    for pad in pads[1:]:
        if not used[pad]:
            fail(result, f"no fighter was repaired on the later pad {pad}; the pads repaired "
                         f"{used}")
    print(f"air pad choice check: {FIGHTERS} damaged fighters waiting for one pad spread to "
          f"the two placed later; the pads repaired {', '.join(map(str, used.values()))}")


if __name__ == "__main__":
    native_check.run(main, "air pad choice")
