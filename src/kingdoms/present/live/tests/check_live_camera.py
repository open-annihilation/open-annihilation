#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive a Kingdoms battle's live camera and read the pose from its report.

pose, pick and digest need a graphics device and skip with status 77 when the
battle refuses Full 3D. refuse checks that refusal with no device.
"""

import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "tools"))
import native_offline

REFUSAL = (
    "Full 3D needs graphics support this machine does not have. "
    "The classic view is used."
)
CAMERA = re.compile(
    r"Camera yaw ([-\d.]+) pitch ([-\d.]+) zoom ([-\d.]+) "
    r"unlocked (\d+) focus ([-\d.]+),([-\d.]+)\."
)
SLOT = re.compile(
    r"Slot (\d+) screen (-?\d+),(-?\d+) cell (-?\d+),(-?\d+)"
)
TICK = re.compile(r"^Tick \d+:")


def near(value, expected, tolerance=0.05):
    """True when two printed floats are close enough for the default format."""
    return abs(float(value) - expected) <= tolerance


def preferences(home):
    """Offline preferences. A scripted match keeps the default order button."""
    path = home / "preferences.conf"
    path.write_text(
        "open-annihilation-preferences 1\n"
        '"open-annihilation.update-check" "never"\n'
        '"open-annihilation.content-updates" "never"\n',
        encoding="utf-8",
    )
    native_offline.ensure(path)
    return path


def move(x, y):
    """A pointer move in game space."""
    return {"kind": "pointer_move", "x": x, "y": y, "space": "game"}


def button(kind, name, x, y):
    """A pointer button edge in game space."""
    return {
        "kind": kind,
        "button": name,
        "x": x,
        "y": y,
        "clicks": 1,
        "space": "game",
    }


def key(kind, code, scan):
    """A key edge with the position the shared chord matches."""
    return {"kind": kind, "keycode": code, "scancode": scan}


def wheel(x, y, dy):
    """One wheel notch at a playfield point."""
    return {"kind": "wheel", "x": x, "y": y, "dx": 0, "dy": dy, "space": "game"}


ALT_DOWN = key("key_down", 1073742050, 226)
ALT_UP = key("key_up", 1073742050, 226)


def turn_steps():
    """Alt-drag, then release Alt, leaving the camera off the classic pose."""
    return [
        (1, [move(200, 200)]),
        (2, [ALT_DOWN]),
        (3, [button("button_down", "left", 200, 200)]),
        (4, [move(240, 216)]),
        (5, [button("button_up", "left", 240, 216)]),
        (6, [ALT_UP]),
    ]


def pose_steps():
    """Turn, zoom, reset, unlock, then a drag past the locked range."""
    return turn_steps() + [
        (7, [wheel(100, 150, 1)]),
        (8, [ALT_DOWN]),
        (9, [key("key_down", 114, 21)]),
        (10, [key("key_up", 114, 21)]),
        (11, [key("key_down", 117, 24)]),
        (12, [key("key_up", 117, 24)]),
        (13, [button("button_down", "left", 200, 200)]),
        (14, [move(400, 300)]),
        (15, [button("button_up", "left", 400, 300)]),
        (16, [ALT_UP]),
    ]


def plain_steps():
    """The same interior pointer path, with no button and no camera chord."""
    return [(1, [move(200, 200)]), (4, [move(240, 216)])]


def script(home, steps):
    """Write one input file. Frames increase, and the start locations stay fixed."""
    path = home / "events.json"
    path.write_text(
        json.dumps(
            {
                "steps": [{"frame": frame, "events": events} for frame, events in steps],
                "random_start_locations": False,
            }
        ),
        encoding="utf-8",
    )
    return path


def launch(game, home, steps, ticks, renderer, fail):
    """Run one headless Kingdoms battle. No video driver is selected."""
    report_path = home / "battle-out.txt"
    command = [
        game,
        "--game",
        "kingdoms",
        "--headless-check",
        "--skip-intro",
        "--mute",
        f"--renderer={renderer}",
        "--terrain",
        "Inner Circle",
        "--resolution",
        "640x480",
        "--seed",
        "7",
        "--match-ticks",
        str(ticks),
        "--game-dir",
        os.environ["OA_KINGDOMS_GAME_DIR"],
        "--snapshot",
        str(home / "frame.ppm"),
        "--preferences-file",
        str(preferences(home)),
        "--input-events",
        str(script(home, steps)),
    ]
    if fail:
        command.append("--fail-full-3d-check")
    env = dict(os.environ)
    env["HOME"] = str(home)
    env["SDL_AUDIO_DRIVER"] = "dummy"
    # A dummy video driver is not a graphics device. The parent shell may set
    # one; this check has to see the machine's own device, without a window.
    env.pop("SDL_VIDEO_DRIVER", None)
    result = subprocess.run(
        command,
        env=env,
        capture_output=True,
        text=True,
        timeout=80,
        check=False,
    )
    report_path.write_text(result.stdout, encoding="utf-8")
    return result


def cameras(report):
    """Every camera line, in order."""
    return CAMERA.findall(report)


def turned(lines):
    """True when a line leaves the classic projection."""
    for yaw, pitch, zoom, _unlocked, focus_x, focus_z in lines:
        if not near(yaw, 0) or not near(pitch, 0) or not near(zoom, 1):
            return True
        if not near(focus_x, 0) or not near(focus_z, 0):
            return True
    return False


def quiet_stderr(text):
    """The start path names the machine's device budget on every run."""
    return re.sub(
        r"^open-annihilation: device budget: [^\n]*\n", "", text, count=1, flags=re.M
    )


def skip_without_device(result):
    """77 when this machine refused Full 3D. Any other failure is the battle."""
    if REFUSAL in result.stdout:
        sys.exit(77)
    if result.returncode:
        sys.exit(f"battle exited {result.returncode}\n{result.stdout}\n{result.stderr}")


def require_pose(report):
    """The shared chords turn, zoom, reset and unlock, and the report says so."""
    lines = cameras(report)
    if "Reset view: classic projection." not in report or not turned(lines):
        sys.exit(f"missing the turned pose\n{report}")
    saw_drag = saw_zoom = saw_reset = saw_wide = False
    for yaw, pitch, zoom, unlocked, focus_x, focus_z in lines:
        if near(yaw, 10) and near(pitch, 4) and near(zoom, 1, 0.02) and unlocked == "0":
            saw_drag = True
        if near(zoom, 1.15, 0.02) and near(focus_x, 0) and near(focus_z, 0):
            saw_zoom = True
        if near(yaw, 0) and near(pitch, 0) and near(zoom, 1.15, 0.02) and unlocked == "0":
            if saw_zoom:
                saw_reset = True
        if (
            near(yaw, 50, 0.2)
            and 21 < float(pitch) < 22
            and unlocked == "1"
            and not near(pitch, 20, 0.2)
        ):
            saw_wide = True
    if "Scrolled view" in report:
        sys.exit(f"the camera chords moved the view\n{report}")
    if not (saw_drag and saw_zoom and saw_reset and saw_wide):
        sys.exit(
            "pose "
            f"drag={saw_drag} zoom={saw_zoom} reset={saw_reset} wide={saw_wide}\n{report}"
        )


def pick_target(report):
    """The latest interior screen point of one local unit, and its cell."""
    latest = {}
    for slot, x, y, cell_x, cell_z in SLOT.findall(report):
        latest[int(slot)] = (int(x), int(y), int(cell_x), int(cell_z))
    best = None
    for slot, (x, y, cell_x, cell_z) in latest.items():
        if not (40 <= x <= 600 and 40 <= y <= 430):
            continue
        distance = abs(x - 256) + abs(y - 216)
        if best is None or distance < best[0]:
            best = (distance, slot, x, y, cell_x, cell_z)
    if best is None:
        sys.exit(f"no interior unit on the turned picture\n{report}")
    return best[1:]


def require_pick(sample, acted):
    """The box selects the reported unit and the move names the next cell south."""
    slot, x, y, cell_x, cell_z = pick_target(sample)
    selected = f"Selected slot {slot}"
    if selected not in acted:
        sys.exit(f"click missed slot {slot} at {x},{y}\n{acted}")
    # The commander stands on the north edge of his cell, and his picture covers
    # that cell. Twenty pixels down the turned view is open ground in the next
    # cell. Screen down follows map +z, so the order names that cell.
    cells = re.findall(r"Order target cell (-?\d+),(-?\d+)", acted)
    if not cells:
        sys.exit(f"no order cell after selecting slot {slot}\n{acted}")
    got_x, got_z = cells[-1]
    expect = (cell_x, cell_z + 1)
    if (int(got_x), int(got_z)) != expect:
        sys.exit(
            f"order cell {got_x},{got_z} is not the cell south of slot {slot} "
            f"{expect[0]},{expect[1]}\n{acted}"
        )


def radar_bounds(snapshot):
    """The yellow radar outline's bounds in the right panel of a snapshot."""
    data = snapshot.read_bytes()
    header, _, pixels = data.partition(b"255\n")
    size = header.split()
    width = int(size[1])
    points = []
    for index in range(0, len(pixels) - 2, 3):
        if pixels[index:index + 3] == b"\xff\xfb\x00":
            offset = index // 3
            x, y = offset % width, offset // width
            if x >= 512:
                points.append((x, y))
    if not points:
        sys.exit("no radar outline in the snapshot")
    xs = [point[0] for point in points]
    ys = [point[1] for point in points]
    return min(xs), max(xs), min(ys), max(ys)


def tick_lines(report):
    """The match digest lines."""
    return [line for line in report.splitlines() if TICK.match(line)]


def main(mode, game):
    """Run the named camera check."""
    if "OA_KINGDOMS_GAME_DIR" not in os.environ:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        if mode == "refuse":
            result = launch(game, home, pose_steps(), 20, "software", True)
            if result.returncode or quiet_stderr(result.stderr):
                sys.exit(f"refuse exited {result.returncode}\n{result.stdout}\n{result.stderr}")
            if result.stdout.count(REFUSAL) != 1 or turned(cameras(result.stdout)):
                sys.exit(result.stdout)
            print("refused Full 3D and kept the classic view")
            return
        if mode == "pose":
            result = launch(game, home, pose_steps(), 20, "full-3d", False)
            skip_without_device(result)
            require_pose(result.stdout)
            print("turned, zoomed, reset and unlocked the battle camera")
            # The turned view's outline on the small map has the shape of the
            # ground in view, laid at the height the view turns about: at zoom
            # 1 it spans x 519-543, y 101-122 of the 640x480 snapshot.
            radar_home = home / "radar"
            radar_home.mkdir()
            turned_result = launch(game, radar_home, turn_steps(), 20, "full-3d", False)
            skip_without_device(turned_result)
            bounds = radar_bounds(radar_home / "frame.ppm")
            if bounds != (519, 543, 101, 122):
                sys.exit(f"turned radar outline spans {bounds}, expected (519, 543, 101, 122)")
            print("turned radar outline at 519-543,101-122")
            return
        if mode == "pick":
            sample = launch(game, home, turn_steps(), 12, "full-3d", False)
            skip_without_device(sample)
            slot, x, y, _cell_x, _cell_z = pick_target(sample.stdout)
            drag_x = x + 40 if x + 40 <= 470 else x - 40
            drag_y = y + 40 if y + 40 <= 390 else y - 40
            # His picture covers the cell he stands on. Twenty pixels down is
            # open ground in the next cell, and the left button orders the move.
            order_x = x
            order_y = y + 20
            steps = turn_steps() + [
                (8, [move(x, y)]),
                (9, [button("button_down", "left", x, y)]),
                (10, [move(drag_x, drag_y)]),
                (11, [button("button_up", "left", drag_x, drag_y)]),
                (12, [move(order_x, order_y)]),
                (13, [button("button_down", "left", order_x, order_y)]),
                (14, [button("button_up", "left", order_x, order_y)]),
            ]
            acted_home = home / "acted"
            acted_home.mkdir()
            acted = launch(game, acted_home, steps, 16, "full-3d", False)
            skip_without_device(acted)
            require_pick(sample.stdout, acted.stdout)
            print(f"selected slot {slot} and ordered its cell")
            # Turn, wheel-zoom, then select a unit at its reported screen point.
            zoom_steps = turn_steps() + [(7, [wheel(200, 200, 1)])]
            zoom_home = home / "zoomed"
            zoom_home.mkdir()
            zoom_sample = launch(game, zoom_home, zoom_steps, 12, "full-3d", False)
            skip_without_device(zoom_sample)
            zslot, zx, zy, _cx, _cz = pick_target(zoom_sample.stdout)
            zoom_act_home = home / "zoomed-acted"
            zoom_act_home.mkdir()
            zoom_acted = launch(
                game,
                zoom_act_home,
                zoom_steps
                + [
                    (8, [move(zx, zy)]),
                    (9, [button("button_down", "left", zx, zy)]),
                    (10, [button("button_up", "left", zx, zy)]),
                ],
                16,
                "full-3d",
                False,
            )
            skip_without_device(zoom_acted)
            if f"Selected slot {zslot}" not in zoom_acted.stdout:
                sys.exit(f"zoomed click missed slot {zslot} at {zx},{zy}\n{zoom_acted.stdout}")
            print(f"selected slot {zslot} while turned and zoomed")
            return
        if mode == "digest":
            probe = launch(game, home, turn_steps(), 8, "full-3d", False)
            skip_without_device(probe)
            if not turned(cameras(probe.stdout)):
                sys.exit(f"the probe did not turn the camera\n{probe.stdout}")
            plain = launch(game, home, plain_steps(), 100, "full-3d", False)
            skip_without_device(plain)
            turned_run = launch(game, home, turn_steps(), 100, "full-3d", False)
            skip_without_device(turned_run)
            if not turned(cameras(turned_run.stdout)):
                sys.exit(77)
            left = tick_lines(plain.stdout)
            right = tick_lines(turned_run.stdout)
            if not left or left != right:
                sys.exit(f"digests differ\nplain:\n{left}\nturned:\n{right}")
            print(f"match digest agrees across {len(left)} ticks")
            return
    sys.exit(f"unknown mode {mode}")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: check_live_camera.py pose|pick|digest|refuse GAME")
    main(sys.argv[1], sys.argv[2])
