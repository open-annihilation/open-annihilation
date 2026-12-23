#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Pin a turned, tilted and zoomed frame of a Total Annihilation battle.

The game turns the match's own camera and draws the frame as it draws any
frame of a turned match (--check-live-renderer with OA_TURNED_FRAME=1), but by
the processor, so the check never skips. The game itself fails when the ground
picked under a point does not show at that point.
"""

import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import native_offline

# The renderer that built its scene from Total Annihilation's own records drew
# this same frame before it read the frame both games share.
FRAME = "turned frame: 512x416 yaw 25 pitch -20 zoom 1.5 by the processor, digest e43e5ada10d7e7b9"
COMMANDER = "turned commander: 387,141..434,202"
PICKS = ("turned pick: 60,50 is ground 128,86,1718", "turned pick: 256,200 is ground 301,86,1781",
         "turned pick: 400,90 is ground 348,86,1654", "turned pick: 130,330 is ground 273,86,1919",
         "turned pick: 380,300 is ground 413,86,1825")


def main(game, data):
    """Draw the frame once and compare its lines."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        result = subprocess.run(
            [game, "--game-dir", data, "--check-live-renderer", "--skip-intro", "--mute",
             "--user-folder", home, "--data-dir", home / "data",
             "--preferences-file", native_offline.ensure(home / "preferences.conf")],
            env=dict(os.environ, HOME=folder, OA_TURNED_FRAME="1", SDL_VIDEO_DRIVER="dummy",
                     SDL_AUDIO_DRIVER="dummy"),
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=170, check=False,
        )
    report = result.stdout.decode("utf-8", errors="replace")
    lines = [line for line in report.splitlines() if line.startswith("turned ")]
    if result.returncode or lines != [FRAME, COMMANDER, *PICKS]:
        sys.exit(f"the game exited {result.returncode}\n{report}")
    print("\n".join(lines))


if __name__ == "__main__":
    main(*sys.argv[1:])
