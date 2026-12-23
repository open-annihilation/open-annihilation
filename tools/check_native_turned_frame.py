#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Pin a turned, tilted and zoomed frame of a Total Annihilation battle.

The game draws it through the table that draws every game's turned battle
(--check-live-renderer with OA_TURNED_FRAME=1). The dummy video driver is set,
so the picture is the processor's and the check never skips. The game itself
fails when the ground picked under a point does not show at that point.
"""

import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import native_offline

FRAME = ("turned frame: 512x416 yaw 25 pitch -20 zoom 1.5 by the processor, 17 models, 170 sprites, "
         "17 shadows, 0 points, 0 lines, digest 5df1e9f2ec68447d")
PICKS = ("turned pick: 60,50 is ground 127,86,1718", "turned pick: 256,200 is ground 301,86,1780",
         "turned pick: 400,90 is ground 347,86,1653", "turned pick: 130,330 is ground 272,86,1918",
         "turned pick: 380,300 is ground 412,86,1824")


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
    if result.returncode or lines != [FRAME, *PICKS]:
        sys.exit(f"the game exited {result.returncode}\n{report}")
    print("\n".join(lines))


if __name__ == "__main__":
    main(*sys.argv[1:])
