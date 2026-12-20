#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Watch corpus recordings in the battle the game runs.

A relay log plays from --play-demo on its recorded map. The same log, listed on
the Recordings screen, plays from that screen. The playback menu holds the
battle, Resume goes on from the held tick, and Stop watching returns to where
the battle was started.
"""

import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline


def click(x, y):
    point = {"kind": "pointer_move", "x": x, "y": y}
    down = {"kind": "button_down", "x": x, "y": y, "button": "left"}
    up = {"kind": "button_up", "x": x, "y": y, "button": "left"}
    return [point, down, up]


def run(command, extra, home, frames=None, script=None):
    env = dict(os.environ, HOME=str(home), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    args = [*command, *extra]
    if frames is not None:
        args += ["--frames", str(frames)]
    if script is not None:
        args += ["--input-events", str(script)]
    return subprocess.run(args, env=env, capture_output=True, text=True, timeout=300, check=False)


def require(text, needles, label):
    missing = [needle for needle in needles if needle not in text]
    if missing:
        sys.exit(label + " missing " + ", ".join(missing) + "\n" + text)


def press_f1():
    return [{"kind": "key_down", "key": "F1", "scancode": 58, "keycode": 1073741882}]


def steps(path, events):
    """Write one input file from (frame, events) pairs."""
    path.write_text(
        json.dumps({"steps": [{"frame": frame, "events": item} for frame, item in events]}),
        encoding="utf-8",
    )
    return path


def stopped_tick(result, label):
    if result.returncode:
        sys.exit(f"{label} exited {result.returncode}\n{result.stdout}\n{result.stderr}")
    found = re.search(r"^Stopped at tick (\d+)\.$", result.stdout, re.MULTILINE)
    if not found:
        sys.exit(f"{label} did not stop\n{result.stdout}")
    return int(found.group(1))


# The playback menu's Resume and Stop watching, in game space.
RESUME = (454, 212)
STOP = (274, 139)
# The monarch's placement record in the relay log.
MONARCH = "WATCH slot 126 ARAKING #14 XYZ 382730240,4849664,217055232 "


def main(argv):
    args = list(argv)
    if "--" not in args or "--home" not in args:
        sys.exit("pass --home and the game after --")
    home = Path(args[args.index("--home") + 1])
    command = args[args.index("--") + 1 :]
    corpus = Path(os.environ["OA_KINGDOMS_CORPUS_DIR"])
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    profile = ["--preferences-file", str(native_offline.ensure(home / "preferences.conf"))]
    relay = corpus / "relay" / "513a65dedcef72" / "513a65dedcef72-steve-out.rec.zst"
    loaded = [
        "Terrain: Athri Cay,",
        "Loading screen players: steve 100% Player 2 100%",
        "Recorded player steve: ARAMON, colour 0, slots 1-200",
        "Recorded player Player 2: TAROS, colour 1, slots 201-400",
        "Recorded battle at tick 1,",
    ]
    watch = ["--headless-check", "--play-demo", str(relay), *profile]

    # One tick passes each frame. The menu opens on frame 20 in both runs. One
    # stops there 40 frames later, the other resumes first and stops later.
    held = run(
        command,
        watch,
        home,
        frames=70,
        script=steps(home / "held.json", [(20, press_f1()), (60, click(*STOP))]),
    )
    held_tick = stopped_tick(held, "held watch")
    require(
        held.stdout,
        [*loaded, "Playback menu oa_f2menu_replay", MONARCH, "OA screen mainmenu1"],
        "held watch",
    )
    resumed = run(
        command,
        watch,
        home,
        frames=70,
        script=steps(
            home / "resumed.json",
            [(20, press_f1()), (25, click(*RESUME)), (55, press_f1()), (60, click(*STOP))],
        ),
    )
    resumed_tick = stopped_tick(resumed, "resumed watch")
    if not 0 < held_tick <= 20 or not held_tick + 25 <= resumed_tick <= held_tick + 35:
        sys.exit(f"the menu did not hold the recording: ticks {held_tick} and {resumed_tick}")

    # The same log, listed on the Recordings screen and watched from it.
    user = home / "user"
    listed = user / "Recordings" / "default"
    listed.mkdir(parents=True)
    shutil.copyfile(relay, listed / "relay.tkd")
    script = steps(
        home / "watch.json",
        [
            (5, click(518, 300)),
            (8, click(570, 60)),
            (11, click(543, 397)),
            (30, press_f1()),
            (35, click(*STOP)),
        ],
    )
    screen = run(
        command,
        ["--headless-check", "--user-folder", str(user), *profile],
        home,
        frames=45,
        script=script,
    )
    stopped_tick(screen, "recordings watch")
    require(screen.stdout, [*loaded, MONARCH], "recordings watch")
    after = screen.stdout.split("Stop watching\n", 1)[1]
    require(after, ["Multiplayer screen oa_recordings"], "recordings screen after the battle")
    print("playback check: relay and recordings watch ok")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
