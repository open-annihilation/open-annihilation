#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Pin three rectangles of a turned Kingdoms battle, and how an arrow key moves it.

base: the tower's base on the slope stays whole.
ground: the hill beside that tower meets the ground the units stand on.
tall: a tower whose classic anchor is just above the window is still drawn
when the camera tilts.
tap: three taps of an arrow key move a tilted and zoomed view three cells, and
one tap moves it one cell where it lies against the map's edge.

The dummy video driver is set and left set, so the picture is the CPU depth
fallback on a machine with no graphics device. The check does not skip.
"""

import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "tools"))
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "app" / "tests"))
import native_offline
from check_native_start import ppm_size, region_digest

# Abnar's Terrace, seed 7, the finished Aramon tower and the king beside it.
# Alt-drag from (200, 200) to (240, 270) is yaw 10, pitch 17.5.
BASE = (244, 184, 24, 24, "c04137896ef2f7096e0934612b15c3e2e3e22a8081ceb6b746ab386467697d43")
GROUND = (280, 248, 16, 16, "2ad2f947b8650f1295fba94ff9d7623eecd1c689fd5ef557d4c76ac01dcff2ea")
# The roof in the top rows. The classic anchor of that tower is at y -14.
TALL = (276, 0, 24, 16, "94866cd806ad1aecff0f39f3c3857f2e28f9be6a3fdb80030e4c5e73eb450166")

CAMERA = "Camera yaw 10 pitch 17.5 zoom 1 unlocked 0 focus 0,0."
STABLE = "Turned terrain: stable at the same focus."


def move(x, y):
    """A pointer move in game space."""
    return {"kind": "pointer_move", "x": x, "y": y, "space": "game"}


def button(kind, x, y):
    """A left-button edge in game space."""
    return {"kind": kind, "button": "left", "x": x, "y": y, "clicks": 1, "space": "game"}


def key(kind):
    """Alt, the chord the shared orbit action uses."""
    return {"kind": kind, "keycode": 1073742050, "scancode": 226}


def tilt_steps():
    """Turn and tilt the battle camera, then leave the pointer inside the map."""
    return [
        (1, [move(200, 200)]),
        (2, [key("key_down")]),
        (3, [button("button_down", 200, 200)]),
        (4, [move(240, 270)]),
        (5, [button("button_up", 240, 270)]),
        (6, [key("key_up")]),
    ]


def edge_steps():
    """The same tilt, then scroll until the tower's anchor sits just above the window."""
    held = [move(320, 479)]
    return tilt_steps() + [(frame, held) for frame in range(8, 13)] + [(13, [move(256, 200)])]


def pick_steps():
    """Tilt, then click the tower where the turned view holds it before the snapshot."""
    return tilt_steps() + [
        (1000, [move(342, 135)]),
        (1001, [button("button_down", 342, 135)]),
        (1002, [button("button_up", 342, 135)]),
    ]


def tap_steps(taps, at_edge=False):
    """Tilt, zoom in three notches, then tap the right arrow once the zoom has settled.

    At the edge, the pointer first scrolls the view to the map's left end.
    """
    notch = {"kind": "wheel", "x": 200, "y": 200, "dx": 0, "dy": 1, "space": "game"}
    right = {"keycode": 1073741903, "scancode": 79}
    tap = [{"kind": "key_down", **right}, {"kind": "key_up", **right}]
    steps = tilt_steps() + [(7, [notch] * 3)]
    if at_edge:
        steps += [(frame, [move(0, 200)]) for frame in range(20, 58)] + [(58, [move(256, 200)])]
    return steps + [(60 + 2 * index, tap) for index in range(taps)]


def script(home, steps, follow):
    """Write the battle input. The tower is ordered on the first tick."""
    path = home / "events.json"
    body = {
        "steps": [{"frame": frame, "events": events} for frame, events in steps],
        "moves": [{"tick": 1, "slot": 127, "x": 41, "z": 186, "build": "ARAAT"}],
    }
    if follow:
        body["view_unit"] = 131
    path.write_text(json.dumps(body), encoding="utf-8")
    return path


def preferences(home):
    """Offline preferences for one headless battle."""
    path = home / "preferences.conf"
    path.write_text(
        "open-annihilation-preferences 1\n"
        '"open-annihilation.update-check" "never"\n'
        '"open-annihilation.content-updates" "never"\n',
        encoding="utf-8",
    )
    native_offline.ensure(path)
    return path


def launch(game, home, steps, follow, ticks=1100):
    """Run the battle on the dummy driver and return the report and the picture."""
    picture = home / "frame.ppm"
    env = dict(os.environ)
    env["HOME"] = str(home)
    env["SDL_VIDEO_DRIVER"] = "dummy"
    env["SDL_AUDIO_DRIVER"] = "dummy"
    result = subprocess.run(
        [
            game,
            "--game",
            "kingdoms",
            "--headless-check",
            "--skip-intro",
            "--mute",
            "--renderer=full-3d",
            "--check-live-renderer",
            "--terrain",
            "Abnar's Terrace",
            "--resolution",
            "640x480",
            "--seed",
            "7",
            "--match-ticks",
            str(ticks),
            "--game-dir",
            os.environ["OA_KINGDOMS_GAME_DIR"],
            "--snapshot",
            str(picture),
            "--preferences-file",
            str(preferences(home)),
            "--input-events",
            str(script(home, steps, follow)),
        ],
        env=env,
        capture_output=True,
        timeout=240,
        check=False,
    )
    report = result.stdout.decode("cp1252", errors="replace")
    errors = re.sub(
        rb"^open-annihilation: device budget: [^\n]*\n",
        b"",
        result.stderr,
        count=1,
        flags=re.M,
    )
    if result.returncode or errors:
        sys.exit(f"battle exited {result.returncode}\n{report}\n{result.stderr!r}")
    if not picture.is_file():
        sys.exit(f"no picture\n{report}")
    return report, picture.read_bytes()


def require(report, *facts):
    """Each fact is a line the battle report must contain."""
    for fact in facts:
        if fact not in report:
            sys.exit(f"missing {fact!r}\n{report}")


def pin(name, data, box):
    """The named rectangle of the 640x480 picture must match the recorded digest."""
    x, y, width, height, expected = box
    if ppm_size(data) != (640, 480):
        sys.exit(f"{name} picture is not 640x480")
    actual = region_digest(data, 640, x, y, width, height)
    if actual != expected:
        sys.exit(f"{name} region {x},{y} {width}x{height} digest {actual}, expected {expected}")


def view(report):
    """The battle view's corner in map pixels."""
    found = re.search(r"^Battle view: 640x480 at (-?\d+),(-?\d+) pixels", report, re.M)
    if not found:
        sys.exit(f"no battle view\n{report}")
    return int(found[1]), int(found[2])


def king_column(report):
    """The screen column of the king, who stands still through these steps."""
    found = re.findall(r"^Slot 127 screen (-?\d+),", report, re.M)
    if not found:
        sys.exit(f"no king on the picture\n{report}")
    return int(found[-1])


def main(mode, game):
    """Draw one turned picture and pin its rectangle."""
    if "OA_KINGDOMS_GAME_DIR" not in os.environ:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        if mode == "base":
            report, data = launch(game, home, tilt_steps(), True)
            require(
                report,
                CAMERA,
                "Structure base slot 131.",
                "Battle view: 640x480 at 408,2737 pixels, visible units: 2.",
                "Posed triangles: 489.",
                STABLE,
            )
            pin(mode, data, BASE)
        elif mode == "ground":
            report, data = launch(game, home, tilt_steps(), True)
            require(
                report,
                CAMERA,
                "Battle view: 640x480 at 408,2737 pixels, visible units: 2.",
                "Standing pictures: 1.",
                "Posed triangles: 489.",
                STABLE,
            )
            pin(mode, data, GROUND)
        elif mode == "tall":
            report, data = launch(game, home, edge_steps(), False)
            require(
                report,
                CAMERA,
                "Model slot 131 at 303,-14 layers 277,-83..329,12 287,-86..319,-34 ",
                "Battle view: 640x480 at 361,2967 pixels, visible units: 2.",
                "Posed triangles: 317.",
                STABLE,
            )
            pin(mode, data, TALL)
        elif mode == "pick":
            report, data = launch(game, home, pick_steps(), True)
            require(
                report,
                CAMERA,
                "Structure base slot 131.",
                "Slot 131 screen 342,135 cell 41,186",
                "Selected slot 131",
            )
        elif mode == "tap":
            still, _ = launch(game, home, tap_steps(0), False, 100)
            report, data = launch(game, home, tap_steps(3), False, 100)
            require(report, "Camera yaw 10 pitch 17.5 zoom 1.52")
            start, end = view(still), view(report)
            if (end[0] - start[0], end[1] - start[1]) != (48, 0):
                sys.exit(f"three taps moved the view from {start} to {end}\n{report}")
            # Sixteen map pixels are 24 on the screen at this zoom and turn.
            still, _ = launch(game, home, tap_steps(0, True), False, 100)
            report, _ = launch(game, home, tap_steps(1, True), False, 100)
            if view(still)[0] != 0:
                sys.exit(f"the view did not reach the map's edge\n{still}")
            moved = king_column(still) - king_column(report)
            if moved != 24:
                sys.exit(f"one tap at the map's edge moved the picture {moved} pixels\n{report}")
        else:
            sys.exit(f"unknown mode {mode}")
    digest = hashlib.sha256(data).hexdigest()
    print(f"{mode} {digest}")


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] not in ("base", "ground", "tall", "pick", "tap"):
        sys.exit("usage: check_turned_picture.py base|ground|tall|pick|tap GAME")
    main(sys.argv[1], sys.argv[2])
