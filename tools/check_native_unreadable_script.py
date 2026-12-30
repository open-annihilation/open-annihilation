#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that a unit script the game cannot read stops neither its unit nor the load.

A unit whose script file is not a COB the game reads plays without a
script, as one whose script file is absent does: the match loads every unit
type, says once that the unit plays without a script, and plays on.

The game starts a headless skirmish twice, with --combat on the dummy SDL
drivers: once on the installation --game-dir names, and once with
--mod-dir naming a scratch mod folder that holds only a script for the Solar
Collector whose header puts its code past the end of the file. Both must end
with status 0 and load as many unit types; the second must say once that
ARMSOLAR plays without a script, and neither may report a simulation error.
"""
from pathlib import Path
import re
import struct
import tempfile

import native_check
from native_offline import Failure

# The unit whose script the mod folder replaces: a building with no weapon.
UNIT = "ARMSOLAR"
# A COB header of eleven words whose three code words would run past its own
# 44 bytes: no table lies where the offsets say.
UNREADABLE_SCRIPT = struct.pack("<11I", 4, 0, 0, 3, 0, 0, 44, 44, 44, 44, 44)
NO_SCRIPT = re.compile(rf"^open-annihilation: invalid unit script scripts/{UNIT}\.COB: .+; "
                       rf"{UNIT} plays without a script$")
PREPARED = re.compile(r"^Offline match world prepared for .+ with (\d+) unit runtimes")
TICKS = "120"
RUN_TIMEOUT = 900


def skirmish(native, game_dir, workdir, name, mod_dir=None):
    """Plays the headless skirmish; returns its output lines."""
    output = native_check.printed(native_check.play(
        native, game_dir, workdir, name, "--headless-check", "--match-ticks", TICKS, "--combat", 4,
        mod_dir=mod_dir, timeout=RUN_TIMEOUT))
    lines = output.splitlines()
    if any(line.startswith("simulation error") for line in lines):
        print(output, end="")
        raise Failure(f"the {name} run reported a simulation error")
    return lines


def unit_runtimes(lines, name):
    """Returns how many unit types the run's match loaded."""
    counts = [int(match.group(1)) for match in map(PREPARED.match, lines) if match]
    if len(counts) != 1:
        raise Failure(f"the {name} run prepared {len(counts)} matches instead of one")
    return counts[0]


def main():
    args = native_check.arguments(__doc__)
    native = args.native
    game_dir = args.game_dir
    with tempfile.TemporaryDirectory(prefix="native-unreadable-unit-script-", dir=args.scratch_root) as scratch:
        workdir = Path(scratch)
        mod_dir = workdir / "mod"
        (mod_dir / "scripts").mkdir(parents=True)
        (mod_dir / "scripts" / f"{UNIT}.COB").write_bytes(UNREADABLE_SCRIPT)
        installed = skirmish(native, game_dir, workdir, "installation")
        unreadable = skirmish(native, game_dir, workdir, "unreadable", mod_dir)
        if any(NO_SCRIPT.match(line) for line in installed):
            raise Failure(f"the installation's {UNIT} played without a script")
        said = sum(1 for line in unreadable if NO_SCRIPT.match(line))
        if said != 1:
            print("\n".join(unreadable))
            raise Failure(f"the unreadable script was reported {said} times, not once")
        expected = unit_runtimes(installed, "installation")
        loaded = unit_runtimes(unreadable, "unreadable")
        if loaded != expected:
            raise Failure(f"{loaded} unit types loaded beside the unreadable script, not {expected}")
    print(f"the unreadable unit script check passed: {expected} unit types, {UNIT} without a script")


if __name__ == "__main__":
    native_check.run(main, "unreadable script")
