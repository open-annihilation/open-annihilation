#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Open the first Darien chapter and a skirmish from the main menu under a memory ceiling.

Usage: check_native_campaign_memory.py CHAPTER_KIB SKIRMISH_KIB GAME [ARGUMENT...]

Each run starts at the main menu, as a player does, and plays 300 ticks of its
battle. The ceilings are the most private memory each run may hold, in KiB. The
resident memory, which also counts the mapped pages of the program and moves
with what the machine has read before, is held to the smallest machine's whole
memory only.
"""

from pathlib import Path
import sys
import tempfile

from battle_steps import SMALLEST_MACHINE, click, darien_steps, key, measured_run

ENTER = key(13, 40)


def memory(command, name, steps, ticks, *facts):
    """Run the game once and return its peak resident and private memory in KiB."""
    events = [{"frame": i, "events": step} for i, step in enumerate(steps, 1) if step]
    with tempfile.TemporaryDirectory() as folder:
        return measured_run([*command, "--match-ticks", str(ticks), "--seed", "7"], name, Path(folder),
                            {"steps": events}, len(steps), *facts)[1:]


def main(arguments):
    chapter_ceiling, skirmish_ceiling = int(arguments[0]), int(arguments[1])
    command = arguments[2:]
    # Play Story, player Walk, OK, Play with the chapter's films skipped, Enter.
    chapter = memory(command, "Darien chapter 1", darien_steps() + [ENTER], 300,
                   "Book of Darien, chapter 1: All Hell Broken Loose",
                   "Mission started. Live units: 62.", "Ticks run: 300 of 300.")
    # Play the Machine, then Play: Aramon against Taros on Abnar's Terrace.
    skirmish = memory(command, "skirmish", [None, click(121, 298), None, click(563, 432)], 300,
                    "Terrain: Abnar's Terrace", "Skirmish battle at tick 301")
    over = False
    for name, (resident, private), ceiling in (("Darien chapter 1", chapter, chapter_ceiling),
                                               ("Skirmish", skirmish, skirmish_ceiling)):
        print(f"{name}: private memory {private} KiB of {ceiling}, "
              f"resident {resident} KiB of {SMALLEST_MACHINE}")
        if not private:
            sys.exit(f"{name}: the private memory was not measured")
        over = over or private > ceiling or resident > SMALLEST_MACHINE
    if over:
        sys.exit("A battle opened from the menu went over its memory ceiling")


if __name__ == "__main__":
    main(sys.argv[1:])
