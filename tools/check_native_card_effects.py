#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Hold Full 3D's light and heat to the graphics card.

The bench's battle is drawn by the card, close up and zoomed out, with its
lights and its heat in view. No frame may read the battlefield back for the
processor to work on: that makes the processor wait for the card, and costs
more than everything else the card's frame does after its models. The frames
with the effects must also differ from those without, so that a battle with
nothing to light does not pass.

Skips, with status 77, where the machine has no graphics card to draw with.
"""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import native_offline

STAGE = Path(__file__).resolve().parent / "bench" / "battle.stage"
SKIPPED = 77
FIRST_TICK = 330
LAST_TICK = 339
NO_CARD = "graphics card"

SCRIPT = f"""oascript: 1
input:
  stage: battle.stage
output:
  resolution: {{ width: 1280, height: 720 }}
  framerate: 30
director:
  shots:
    - tick: {FIRST_TICK}
      cameraStart: {{ position: {{ x: 1980, y: HEIGHT, z: 2080 }} }}
      cameraEnd: {{ position: {{ x: 1980, y: HEIGHT, z: 2080 }} }}
  endTick: {LAST_TICK}
"""

NO_EFFECTS = [word for name in ("weapon-lighting", "nanolathe-lighting", "wreck-glow", "heat-distortion")
              for word in ("--effect", f"{name}=0")]


def draw(game, data, height, flags):
    """Draw the battle, and return each frame's battlefield reads and hash."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        shutil.copy(STAGE, home / "battle.stage")
        (home / "view.oascript").write_text(SCRIPT.replace("HEIGHT", str(height)), encoding="utf-8")
        (home / "preferences.conf").write_text(native_offline.preferences_text(), encoding="utf-8")
        environment = dict(os.environ, HOME=folder, OA_DIRECTOR_ENCODER="none", SDL_AUDIO_DRIVER="dummy")
        # A render opens no window; the dummy driver has no graphics card.
        environment.pop("SDL_VIDEO_DRIVER", None)
        result = subprocess.run(
            [game, "--game-dir", data, "--user-folder", home, "--data-dir", home / "data",
             "--preferences-file", home / "preferences.conf", "--hardware-acceleration=full",
             "--render-script", home / "view.oascript", "--output", home / "out",
             "--frame-times", home / "times.txt", *flags],
            env=environment, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=280, check=False,
        )
        report = result.stdout.decode("utf-8", errors="replace")
        if result.returncode:
            if NO_CARD in report:
                print(f"no graphics card draws here\n{report}")
                sys.exit(SKIPPED)
            sys.exit(f"the game exited {result.returncode}\n{report}")
        lines = (home / "times.txt").read_text(encoding="utf-8").splitlines()
        columns = lines[0].split()
        frames = [dict(zip(columns, line.split())) for line in lines[1:] if not line.startswith("#")]
        hashes = next((home / "out").glob("*.frames")).read_text(encoding="utf-8")
    if not frames:
        sys.exit(f"no frame was timed\n{report}")
    return [float(frame["world_reads"]) for frame in frames], hashes


def main(game, data):
    """Draw each view with its effects and without."""
    for view, height in (("close up", 540), ("zoomed out", 1000)):
        reads, lit = draw(game, data, height, ["--effect", "heat-distortion=200"])
        if any(reads):
            sys.exit(f"{view}: the battlefield was read back from the card: {reads} times, frame by frame")
        if lit == draw(game, data, height, NO_EFFECTS)[1]:
            sys.exit(f"{view}: the effects change nothing in the picture")
        print(f"{view}: {len(reads)} frames with light and heat, none read back")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_card_effects.py GAME GAME_DATA")
    main(sys.argv[1], sys.argv[2])
