#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Campaign missions open exactly as the original game recorded them.

Each mission is opened from the book with a progress file that names it, and
runs its first ticks without orders. The trace digests the units, players and
shots of every tick and the state of both random streams. The expected value
digests the original game's own trace of the same ticks.

- sight: Darien 4. The mission file asks for no line of sight, and a campaign
  plays with it all the same.
- yard: Darien 2. A building without a yard map stands on it.
- effects: The Iron Plague 10. Buildings placed by the mission file start
  their effects from the loading stream.
- height: Darien 38. The map script makes a building and then animals, which
  keep the building's height until they move.
- pose: The Iron Plague 14. Archers aim at a priest's body, where the last
  picture showed it.
"""

import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from battle_steps import click, darien_steps
from check_native_match_trace import digests, native_offline

TICKS = 5
DARIEN = ("book of darien.tdf", "highwater.tak")
IRON = ("the iron plague.tdf", "highwaterEXPthe iron plague.tdf.tak")

OPENINGS = {
    "sight": (DARIEN, "takmission04_ph", "f1462c891f52bf24"),
    "yard": (DARIEN, "takmission02_mt", "fd79387cf2bb6c53"),
    "effects": (IRON, "takx10_mt", "9fcf9901e3e0e6d5"),
    "height": (DARIEN, "takmission38_mt", "ac340d39152ccda7"),
    "pose": (IRON, "takx14_mt", "374a2339fd160270"),
}


def progress_file(campaign, mission):
    """A player's progress that leaves the book open on one mission."""
    texts = ("Kingdoms Saved Game v1", "Summary", "Victory", "Campaign", "Mission", campaign, mission)
    pool, places = b"", []
    for text in texts:
        places.append(len(pool))
        pool += text.encode("latin-1") + b"\0"
    title, account, victory, campaign_key, mission_key, campaign_at, mission_at = places
    values = struct.pack("<2I", victory, 1)
    values += struct.pack("<4I", campaign_key, campaign_at, mission_key, mission_at)
    record = struct.pack("<8I", 32 + len(values), account, 1, 0, 2, 0, 0, 0)
    start = 0x22
    head = struct.pack("<8s5I", b"HAPIBANK", title, start + len(record) + len(values), start, 1, 0)
    return head.ljust(start, b"\0") + record + values + pool


def main():
    name, game = sys.argv[1:3]
    (campaign, progress), mission, expected = OPENINGS[name]
    door, player, ok, start = darien_steps()
    steps = [door, player, *([click(368, 236)] if campaign == IRON[0] else []), ok, start]
    script = {"steps": [{"frame": at, "events": events} for at, events in enumerate(steps, 1)]}
    with tempfile.TemporaryDirectory(prefix="oa-opening-") as folder:
        folder = Path(folder)
        install = folder / "game"
        saves = install / "SavedGames" / "Walk"
        saves.mkdir(parents=True)
        for item in Path(os.environ["OA_KINGDOMS_GAME_DIR"]).iterdir():
            if item.name.lower() != "savedgames":
                (install / item.name).symlink_to(item)
        (saves / progress).write_bytes(progress_file(campaign, mission))
        events, trace = folder / "events.json", folder / "opening.oat"
        events.write_text(json.dumps(script), encoding="utf-8")
        result = subprocess.run(
            [game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check",
             "--resolution", "640x480", "--frames", str(len(steps) + 3), "--seed", "7",
             "--match-ticks", str(TICKS), "--input-events", str(events), "--trace-digest", str(trace),
             "--preferences-file", native_offline.ensure(folder / "preferences.conf")],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding="cp1252", errors="replace",
            env=dict(os.environ, HOME=str(folder), OA_KINGDOMS_GAME_DIR=str(install),
                     SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            timeout=240, check=False)
        if result.returncode or not trace.is_file() or f"missions/{mission}.ota" not in result.stdout:
            print(result.stdout)
            sys.exit(f"{mission} did not open: exit {result.returncode}")
        found, = digests(trace.read_bytes(), TICKS, TICKS)
    if found != expected:
        sys.exit(f"{mission}, ticks 1 to {TICKS}: digest {found}, the original's is {expected}")
    print(f"{mission}: {TICKS} ticks as recorded")


if __name__ == "__main__":
    main()
