#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Open the first Darien chapter and a skirmish from the main menu under a memory ceiling.

Usage: check_native_campaign_memory.py CHAPTER_KIB SKIRMISH_KIB GAME [ARGUMENT...]

Each run starts at the main menu, as a player does, and plays 300 ticks of its
battle. The ceilings are the most resident memory each run may reach, in KiB.
"""

import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from battle_steps import click, darien_steps, key, native_offline

ENTER = key(13, 40)


def peak(command, name, steps, ticks, *facts):
    """Run the game once and return its peak resident set in KiB."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        inputs = home / "events.json"
        events = [{"frame": i, "events": step} for i, step in enumerate(steps, 1) if step]
        inputs.write_text(json.dumps({"steps": events}), encoding="utf-8")
        profile = native_offline.ensure(home / "preferences.conf")
        output = home / "report.txt"
        with output.open("wb") as report_file:
            child = subprocess.Popen(
                [*command, "--preferences-file", profile, "--frames", str(len(steps)),
                 "--match-ticks", str(ticks), "--seed", "7", "--input-events", inputs],
                env=dict(os.environ, HOME=folder, SDL_VIDEO_DRIVER="dummy",
                         SDL_AUDIO_DRIVER="dummy"),
                stdout=report_file, stderr=subprocess.STDOUT,
            )
            _, status, usage = os.wait4(child.pid, 0)
        report = output.read_bytes().decode("cp1252", errors="replace")
        if os.waitstatus_to_exitcode(status):
            sys.exit(f"{name} exited {os.waitstatus_to_exitcode(status)}\n{report}")
        for fact in facts:
            if fact not in report:
                sys.exit(f"{name} missing {fact!r}\n{report}")
        return usage.ru_maxrss


def main(arguments):
    chapter_ceiling, skirmish_ceiling = int(arguments[0]), int(arguments[1])
    command = arguments[2:]
    # Play Story, player Walk, OK, Play with the chapter movie skipped, Enter.
    chapter = peak(command, "Darien chapter 1", darien_steps() + [ENTER], 300,
                   "Book of Darien, chapter 1: All Hell Broken Loose",
                   "Mission started. Live units: 62.", "Ticks run: 300 of 300.")
    # Play the Machine, then Play: Aramon against Taros on Abnar's Terrace.
    skirmish = peak(command, "skirmish", [None, click(121, 298), None, click(563, 432)], 300,
                    "Terrain: Abnar's Terrace", "Skirmish battle at tick 301")
    print(f"Darien chapter 1 peak {chapter} KiB of {chapter_ceiling}; "
          f"skirmish peak {skirmish} KiB of {skirmish_ceiling}")
    if chapter > chapter_ceiling or skirmish > skirmish_ceiling:
        sys.exit("A battle opened from the menu went over its memory ceiling")


if __name__ == "__main__":
    main(sys.argv[1:])
