#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Pin rectangles of a turned Kingdoms battle, and how an arrow key moves it.

base: the tower's base on the slope stays whole.
ground: the hill beside that tower meets the ground the units stand on.
tall: a tower whose classic anchor is just above the window is still drawn
when the camera tilts.
zoom: the turned and zoomed view shows the king's bolt and all that is drawn
with it: his ring, health plate and squad number, the marks of his order, the
bolt's explosion and ground explored before.
reach: the features that only the turned and zoomed view shows are drawn, far
past the cells the view from above walks.
scenery: a bush and two standing stones are whole when the camera is tilted
far down.
edge: the same for a dead tree and a rock where the map ends, with nothing of
them below its edge.
wake: the points of a ship's wake have their place in the turned view.
fail: a turned picture that fails is told once, and the same record is drawn from
above, as a battle that never turned shows it.
glow: the glow over a keep that is going up lies on its walls, from two sides,
and the ground beside it, where its picture from above would stand, is bare.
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
import battle_steps
import native_offline
from check_native_start import ppm_size, region_digest

# Abnar's Terrace, seed 7, the finished Aramon tower and the king beside it.
# Alt-drag from (200, 200) to (240, 270) is yaw 10, pitch 17.5.
BASE = (244, 184, 24, 24, "a67720638cf874fd82c14ad1c8078e341a5b1ce6317f84b69b4678adf29429b4")
GROUND = (280, 248, 16, 16, "b88f02f9c715bf454ceb0d56ccae00a9a5b860a6877dd4462dcd8e411cb48bf9")
# The roof in the top rows. The classic anchor of that tower is at y -14.
TALL = (276, 0, 24, 16, "6c3865e1a911af66555f551faa1ed20c57bbacb1db96a60c2fd9f195d244c7b4")

# The whole battlefield left of the panel and above the build buttons, at the
# tick the bolt strikes the ground two notches of zoom nearer.
ZOOM = (0, 0, 512, 380, "f076c504db57aa57b3ce321549b466760290d3a11d7bba866fa0c58810b99adf")
ZOOM_TICKS = 245

# Per Mare Per Terras, seed 7: two standing stones, a lodestone and two more
# features east of the king. The view from above ends west of all five.
# The stones follow the terrain height at their feet in the turned view.
REACH = (404, 160, 84, 120, "347c0bdd96b092215630d146081d331ad0afb396b4d158e8b34fa2ae9949eab2")

# Mithril Run, seed 7, turned by 30 and tilted 30 down: the bush, and the two
# stones with the fire between them, south of the king.
BUSH = (376, 234, 70, 64, "ef00df0c2b8ac68fa19972d285fb71037afb511377514976a43dd14ec0d66d78")
STONES = (170, 244, 184, 94, "822e81625683f555671af2bc3d8cbf629b657bdd4e33528e20916473f76d993b")
# The bottom of Terror Hamlet, seed 7, where the king walks to: a dead tree
# whose roots reach over the map's edge, a rock, and what is below the edge.
TREE = (8, 224, 120, 136, "353046783efa38713b7e606f51a9b33ef57ab79ccd004b1ce21f0f3fcae25c4e")
# The same on a Mac. The turned view takes lengths of three numbers from the C++ library, and
# Apple's rounds their last bit its own way: 33 pixels are one step of a colour off, none more.
TREE_ON_MAC = (*TREE[:4], "e2326a8a5b205b02459e33b580efc9ca722cd29c62b4faf4ebe6f756a29dbb20")
ROCK = (140, 114, 46, 48, "df363bb2714dc5d63c94274d50f4c0b8d452fdf3b92dad0231e6b1591dcfcd6d")
BELOW = (30, 352, 40, 40)
EDGE_WALK = (54, 30, 217)
EDGE_TICKS = 1500

# The water behind the ship, with the points of its wake.
WAKE = (190, 24, 130, 110, "05e632b5adbd792041a9472c9e213278eee9c6d7dbd3bf9c02b404fab019f833")
WAKE_TICKS = 90

# Abnar's Terrace, seed 7: the king's keep before it is half built, when its
# glow is all that shows of it, and once it is up. For two turns of the view,
# points of its walls, and points of the ground which its picture from above
# covers when it is stood up at the keep's place.
KEEP_TICKS = (700, 2000)
KEEP_VIEWS = {
    (60, -20): (((266, 104), (316, 183), (197, 259)), ((296, 84), (216, 174), (255, 255))),
    (-45, -20): (((267, 67), (213, 156), (236, 203)), ((308, 88), (209, 124), (249, 256))),
}
# How far apart the same ground may look in the two frames, in levels.
SAME_GROUND = 24

REFUSED = ("Full 3D needs graphics support this machine does not have. The classic view is used. "
           "(failed as asked)")

CAMERA = "Camera yaw 10 pitch 17.5 zoom 1 unlocked 0 focus 0,0."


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


def click(x, y):
    """A left click in game space."""
    return [move(x, y), button("button_down", x, y), button("button_up", x, y)]


def press(code, scan):
    """A key pressed and let go."""
    return [{"kind": kind, "keycode": code, "scancode": scan} for kind in ("key_down", "key_up")]


def bolt_steps():
    """Select the king, make him squad 1 and have his lightning strike the ground.

    The view turns as in the other pictures and zooms in two notches. Shift is
    then held, which shows the marks of his order.
    """
    control = {"keycode": 1073742048, "scancode": 224}
    notch = {"kind": "wheel", "x": 256, "y": 200, "dx": 0, "dy": 1, "space": "game"}
    squad = [{"kind": "key_down", **control}, *press(49, 30), {"kind": "key_up", **control}]
    return [
        (10, click(256, 185)),
        (12, squad),
        (200, click(543, 322)),
        (203, press(97, 4) + click(330, 150)),
        *[(203 + frame, events) for frame, events in tilt_steps()],
        (210, [move(256, 200), notch, notch]),
        (230, [{"kind": "key_down", "keycode": 1073742049, "scancode": 225}]),
    ]


def turn_steps(yaw, pitch):
    """Unlock the tilt with Alt+U, then drag the view round and down."""
    unlock = {"keycode": 117, "scancode": 24}
    # A pixel turns the view a quarter of a degree.
    x, y = 200 + yaw * 4, 200 + pitch * 4
    return [
        (3, [move(200, 200)]),
        (4, [key("key_down")]),
        (5, [{"kind": "key_down", **unlock}]),
        (6, [{"kind": "key_up", **unlock}]),
        (7, [button("button_down", 200, 200)]),
        (8, [move((200 + x) // 2, (200 + y) // 2)]),
        (9, [move(x, y)]),
        (10, [button("button_up", x, y)]),
        (11, [key("key_up"), move(20, 20)]),
    ]


def reach_steps():
    """Tilt, scroll west until the king is near the east edge, then zoom all the way out."""
    notch = {"kind": "wheel", "x": 256, "y": 200, "dx": 0, "dy": -1, "space": "game"}
    return tilt_steps() + [(frame, [move(0, 200)]) for frame in range(8, 16)] + [
        (16, [move(256, 200)]),
        (17, [notch] * 12),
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


def script(home, steps, follow, walk=None, raise_keep=False):
    """Write the battle input. The tower is ordered on the first tick.

    A battle that follows nothing (None) orders no tower, starts from the
    map's own places and shows its units' health. `walk` sends a unit, its
    slot, to a cell instead, and the view follows it. `raise_keep` has the king
    build a keep, which the view follows, and nothing else.
    """
    path = home / "events.json"
    body = {"steps": [{"frame": frame, "events": events} for frame, events in steps]}
    if raise_keep:
        body.update(random_start_locations=False, view_unit=22,
                    moves=[{"tick": 1, "slot": 54, "x": 33, "z": 190, "build": "ARAKEEP"}])
    elif walk:
        slot, x, z = walk
        body.update(random_start_locations=False, view_unit=slot,
                    moves=[{"tick": 1, "slot": slot, "x": x, "z": z}])
    elif follow is None:
        body.update(random_start_locations=False, show_damage=True)
    else:
        body["moves"] = [{"tick": 1, "slot": 127, "x": 41, "z": 186, "build": "ARAAT"}]
    if follow and not raise_keep:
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


def sail(game):
    """Start the first chapter of the Book of Darien and sail one of its ships.

    Returns the report and the picture, which follows the ship.
    """
    door, player, ok, start = battle_steps.darien_steps()
    pictures = []
    report = battle_steps.check(
        [game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute", "--seed", "7",
         "--renderer=full-3d", "--check-live-renderer", "--match-ticks", str(WAKE_TICKS)],
        "wake", [door, player + battle_steps.click(368, 236), ok, start], None,
        turned=True, pictures=pictures, moves=[(1, 162, 213, 86)], display={"view_unit": 162},
        timeout=240, without=["Without a place in the turned view"])
    return report, pictures[0]


def launch(game, home, steps, follow, ticks=1100, turned=True, extra=(),
           terrain="Abnar's Terrace", walk=None, raise_keep=False):
    """Run the battle on the dummy driver and return the report and the picture.

    `turned` is whether its last frame shows the turned view.
    """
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
            *(["--check-live-renderer"] if turned else []),
            "--terrain",
            terrain,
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
            str(script(home, steps, follow, walk, raise_keep)),
            *extra,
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
    if ("Turned view: " in report) != turned or "Without a place in the turned view" in report:
        sys.exit(f"the view was not turned, or something of it was left out\n{report}")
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


def glows(colour):
    """Tells whether a pixel has the green and gold of Aramon's glow, which no sand or stone has."""
    red, green, blue = colour
    return green > 100 and green >= red - 15 and green - blue > 70


def hold_glow(game, home):
    """The keep's glow covers its walls from each side, and not the ground beside them.

    Returns the last picture of the glow.
    """
    for (yaw, pitch), (walls, ground) in KEEP_VIEWS.items():
        begun, done = (launch(game, home, turn_steps(yaw, pitch), None, ticks, raise_keep=True)
                       for ticks in KEEP_TICKS)
        require(begun[0], f"Camera yaw {yaw} pitch {pitch} ", "Viewing seat 0, slot 22, build remaining 0.63")
        require(done[0], "Viewing seat 0, slot 22, build remaining 0.")
        for point in walls:
            colour = battle_steps.ppm_pixel(begun[1], *point)
            if not glows(colour):
                sys.exit(f"yaw {yaw}: no glow on the wall at {point}: {colour}")
        for point in ground:
            early, late = (battle_steps.ppm_pixel(frame, *point) for _, frame in (begun, done))
            if max(abs(a - b) for a, b in zip(early, late)) > SAME_GROUND:
                sys.exit(f"yaw {yaw}: the ground at {point} is {early}, and {late} once the keep is up")
    return begun[1]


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
                "Battle view: 640x480 at 408,2737 pixels, visible units: 2.",
                " ground triangles, 2 models, 5 sprites, 2 shadows, 0 points, 0 lines.",
            )
            pin(mode, data, BASE)
        elif mode == "ground":
            report, data = launch(game, home, tilt_steps(), True)
            require(
                report,
                CAMERA,
                "Battle view: 640x480 at 408,2737 pixels, visible units: 2.",
                " ground triangles, 2 models, 5 sprites, 2 shadows, 0 points, 0 lines.",
            )
            pin(mode, data, GROUND)
        elif mode == "tall":
            report, data = launch(game, home, edge_steps(), False)
            require(
                report,
                CAMERA,
                "Model slot 131 at 303,-14 layers 277,-83..329,12 287,-86..319,-34 ",
                "Battle view: 640x480 at 361,2967 pixels, visible units: 2.",
                " ground triangles, 2 models, 5 sprites, 2 shadows, 0 points, 0 lines.",
            )
            pin(mode, data, TALL)
        elif mode == "pick":
            report, data = launch(game, home, pick_steps(), True)
            require(
                report,
                CAMERA,
                "Slot 131 screen 342,135 cell 41,186",
                "Selected slot 131",
            )
        elif mode == "zoom":
            report, data = launch(game, home, bolt_steps(), None, ZOOM_TICKS)
            # Four pictures stand on the ground in view. The order adds its
            # cursor and three pips, and the bolt its explosion. The ring is
            # twelve lines, and the rest are the bolt's.
            require(
                report,
                "Selected slot 54",
                "ORDER slot 54 Suppress ",
                "Camera yaw 10 pitch 17.5 zoom 1.3225",
                "Mixed shroud cells: 46.",
                "Turned view: 512x432 at zoom 1.3225, ",
                " ground triangles, 1 models, 10 sprites, 1 shadows, 0 points, 642 lines.",
            )
            pin(mode, data, ZOOM)
        elif mode == "reach":
            report, data = launch(game, home, reach_steps(), None, 60,
                                  terrain="Per Mare Per Terras")
            # Two of the seven sprites are inside the cells the view from
            # above walks.
            require(
                report,
                "Camera yaw 10 pitch 17.5 zoom 0.5",
                "Turned view: 512x432 at zoom 0.5, ",
                " ground triangles, 1 models, 7 sprites, 1 shadows, 0 points, 0 lines.",
            )
            pin(mode, data, REACH)
        elif mode == "scenery":
            report, data = launch(game, home, turn_steps(30, -30), None, 60,
                                  terrain="Mithril Run")
            require(report, "Camera yaw 30 pitch -30 zoom 1 unlocked 1")
            pin("bush", data, BUSH)
            pin("stones", data, STONES)
        elif mode == "edge":
            report, data = launch(game, home, turn_steps(30, -30), None, EDGE_TICKS,
                                  terrain="Terror Hamlet", walk=EDGE_WALK)
            require(report, "Camera yaw 30 pitch -30 zoom 1 unlocked 1")
            # The turned view's places come from the C library's sines, whose last bit is
            # Windows' own: a few of the tree's pixels there are one step of a colour off.
            if os.name != "nt":
                pin("tree", data, TREE_ON_MAC if sys.platform == "darwin" else TREE)
            pin("rock", data, ROCK)
            black = hashlib.sha256(bytes(BELOW[2] * BELOW[3] * 3)).hexdigest()
            pin("below the edge", data, (*BELOW, black))
        elif mode == "wake":
            report, data = sail(game)
            require(
                report,
                "The Iron Plague, chapter 1",
                " ground triangles, 1 models, 0 sprites, 0 shadows, 80 points, 0 lines.",
            )
            pin(mode, data, WAKE)
        elif mode == "glow":
            data = hold_glow(game, home)
        elif mode == "fail":
            report, data = launch(game, home, tilt_steps(), True, turned=False,
                                  extra=["--fail-full-3d-check"])
            require(report, CAMERA, "Card scene: 640x480, ")
            if report.count(REFUSED) != 1:
                sys.exit(f"the failure was not told once\n{report}")
            plain, straight = launch(game, home, [(4, [move(240, 270)])], True, turned=False)
            require(plain, "Card scene: 640x480, ")
            # Outside this the shroud's last cells fade against the ones the wider
            # walk of the turned view knows, and the radar still outlines that view.
            inside = (640, 32, 32, 480, 368)
            if region_digest(data, *inside) != region_digest(straight, *inside):
                sys.exit("the record drawn from above differs from a battle that never turned")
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
    if len(sys.argv) != 3 or sys.argv[1] not in (
            "base", "ground", "tall", "pick", "zoom", "reach", "scenery", "edge", "wake", "fail", "glow",
            "tap"):
        sys.exit("usage: check_turned_picture.py "
                 "base|ground|tall|pick|zoom|reach|scenery|edge|wake|fail|glow|tap GAME")
    main(sys.argv[1], sys.argv[2])
