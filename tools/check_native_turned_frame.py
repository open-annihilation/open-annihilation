#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Pin a turned, tilted and zoomed frame of a Total Annihilation battle.

The game turns the match's own camera and draws the frame as it draws any
frame of a turned match (--check-live-renderer with OA_TURNED_FRAME=1), but by
the processor, so the check never skips. The game itself fails when the ground
picked under a point does not show at that point.

The frame is drawn three times: with no graphics pack, with one that holds the
map's sun and nothing else, and with that pack turned off. The sun changes the
picture and not what is in it, and a pack that is off changes nothing.
"""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import native_offline

# The leafy plant at the lower left faces the camera, and the outline of the
# chosen commander lies on the ground. The game holds the outline to that.
FRAME = "turned frame: 512x416 yaw 25 pitch -20 zoom 1.5 by the processor, digest e40baaed0f760988"
COMMANDER = "turned commander: 360,186..406,247"
PICKS = ("turned pick: 60,50 is ground 128,86,1675", "turned pick: 256,200 is ground 301,86,1738",
         "turned pick: 400,90 is ground 348,86,1611", "turned pick: 130,330 is ground 273,85,1876",
         "turned pick: 380,300 is ground 413,86,1782")
LINES = [FRAME, COMMANDER, *PICKS]
SIZE = 512 * 416 * 3

# The match is played on Canal Crossing, the map a new player's setup shows.
SUN = """oagfx: 1
id: only-a-sun
name: Only a sun
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: Original work.
supportedGames: [totala]
suns:
  - map: "maps/canal crossing.tnt"
    direction: [192, 192, 128]
"""


def draw(game, data, pack, on=True):
    """Draw the frame once, and return its lines and its pixels.

    With `pack` the player has the pack of a sun, and `on` is its switch.
    """
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        preferences = native_offline.preferences_text() + '"open-annihilation.sun-shadows" "1"\n'
        if pack:
            (home / "Graphics" / "only-a-sun").mkdir(parents=True)
            (home / "Graphics" / "only-a-sun" / "oagfx.yaml").write_text(SUN, encoding="utf-8")
            preferences += f'"open-annihilation.graphics-pack.only-a-sun" "{int(on)}"\n'
        (home / "preferences.conf").write_text(preferences, encoding="utf-8")
        (home / "shots").mkdir()
        result = subprocess.run(
            [game, "--game-dir", data, "--check-live-renderer", "--skip-intro", "--mute",
             "--user-folder", home, "--data-dir", home / "data", "--snapshot", home / "shots",
             "--preferences-file", home / "preferences.conf"],
            env=dict(os.environ, HOME=folder, OA_TURNED_FRAME="1", OA_LIGHT_MACHINE="0",
                     SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=170, check=False,
        )
        report = result.stdout.decode("utf-8", errors="replace")
        if result.returncode:
            sys.exit(f"the game exited {result.returncode}\n{report}")
        picture = (home / "shots" / "turned-frame.ppm").read_bytes()[-SIZE:]
    return [line for line in report.splitlines() if line.startswith("turned ")], picture, report


def main(game, data):
    """Draw the frame each way and compare the lines and the pictures."""
    with ThreadPoolExecutor(max_workers=3) as pool:
        plain, lit, off = pool.map(lambda run: draw(game, data, *run), ((False,), (True,), (True, False)))
    for name, (lines, _, report) in (("no pack", plain), ("the pack turned off", off)):
        if lines != LINES:
            sys.exit(f"{name}: not the frame expected\n{report}")
    lines, picture, report = lit
    if lines[1:] != LINES[1:]:
        sys.exit(f"the pack of a sun moves what is in the frame\n{report}")
    before, after = (memoryview(shown) for shown in (plain[1], picture))
    changed = sum(before[at:at + 3] != after[at:at + 3] for at in range(0, SIZE, 3))
    if changed < 100:
        sys.exit(f"the sun of a pack that holds nothing else changes {changed} pixels\n{report}")
    print("\n".join(LINES))
    print(f"the sun of a pack that holds nothing else changes {changed} of {SIZE // 3} pixels")


if __name__ == "__main__":
    main(*sys.argv[1:])
