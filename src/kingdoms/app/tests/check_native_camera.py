#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drag a skirmish's view with the middle button, zoom it with the wheel and scroll it by keys.

A windowed run posts each step to SDL's own event queue under the dummy video
driver, so a button or a wheel turn takes the path a player's mouse takes. A
run without a window steps the same battle by frames, which makes the distance
a pan covers exact.
"""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import sys
import tempfile

from battle_steps import check, click, key, ppm_pixel, without_seed
from check_native_skirmish import fixed_start

PAN = "open-annihilation.middle-click-pan"
WHEEL = "open-annihilation.wheel-zoom"
INVERT = "open-annihilation.invert-mouse-zoom"
LAYOUT = "open-annihilation.keys.layout"
EDGE = "open-annihilation.access.edge-scroll"
PAST = "open-annihilation.kingdoms.view-past-map-edge"

RIGHT, LEFT = key(1073741903, 79), key(1073741904, 80)
DOWN, UP = key(1073741905, 81), key(1073741906, 82)
ENTER, ESCAPE = key(13, 40), key(27, 41)

ANCHOR = (256, 190)
KING = (256, 185)
# Display frames that let a zoom arrive, at a window's pace or a stepped run's.
SETTLE = [None] * 130
# One wheel notch multiplies the scale by this much.
NOTCH = 1.15
# The playfield is 512 by 432 pixels; the panels lie beside and below it.
FIELD = (512, 432)

LAYOUT_TEXT = """oakeys: 1
id: camera-moved
name: "Camera moved"
version: "1.0"
author: {name: "Open Annihilation"}
description: "The view pans on the right button and zooms with Control held."
tags: [mouse]
base: oa-default
bindings:
  pointer.pan: ["MouseRight"]
  camera.zoom-in: ["Ctrl+WheelUp"]
  camera.zoom-out: ["Ctrl+WheelDown"]
"""


def require(condition, message, report=""):
    """Leaves the check when a condition fails."""
    if not condition:
        lines = [line for line in report.splitlines() if line.startswith(("Camera", "Skirmish", "Selected"))]
        sys.exit("\n".join([message, *lines[-40:]]))


def move(x, y):
    """Moves the pointer."""
    return {"kind": "pointer_move", "x": x, "y": y}


def turn(notches, at=ANCHOR):
    """Turns the wheel over a point, a notch in each event."""
    step = 1 if notches > 0 else -1
    return [move(*at)] + [{"kind": "wheel", "x": at[0], "y": at[1], "dx": 0, "dy": step}] * abs(notches)


def drag(across, down, frames, button="middle"):
    """Holds a button, moves the pointer away and lets go some frames later."""
    return [[move(*ANCHOR)], [{"kind": "button_down", "button": button}],
            [move(ANCHOR[0] + across, ANCHOR[1] + down)], *[None] * frames,
            [{"kind": "button_up", "button": button}], None, None, None]


def pans(report):
    """The view each pan started and ended at."""
    found = re.findall(r"^Camera pan (started|ended) at view (-?\d+),(-?\d+)\.", report, re.M)
    places = [(int(x), int(y)) for _, x, y in found]
    require([word for word, _, _ in found] == ["started", "ended"] * (len(found) // 2),
            f"Unexpected pans {found}", report)
    return list(zip(places[::2], places[1::2]))


def views(report):
    """Every view the camera drew after it changed: column, row and scale."""
    return [(int(x), int(y), float(zoom)) for x, y, zoom in
            re.findall(r"^Camera view (-?\d+),(-?\d+) zoom ([\d.]+) at tick", report, re.M)]


def drags(run, name):
    """A held middle button moves the view the way the pointer went."""
    for way, (across, down) in {"right": (100, 0), "left": (-60, 0), "up": (0, -100)}.items():
        report = check(run, f"{name} drag {way}", fixed_start() + drag(across, down, 30), None)
        (before, after), = pans(report)
        went = after[0] - before[0], after[1] - before[1]
        print(f"{name}: drag {way} from {before} to {after}")
        for moved, pulled in zip(went, (across, down)):
            require(moved * pulled > 0 if pulled else moved == 0,
                    f"{name}: a drag {way} moved the view by {went}", report)
        # The view rests once the button is up.
        require(views(report)[-1][:2] == after, f"{name}: the view went on after the drag", report)


def zooms(run, name):
    """Two notches in enlarge the battlefield, two more bring it back, and out the same."""
    for way, sign in (("in", 1), ("out", -1)):
        report = check(run, f"{name} zoom {way}",
                       fixed_start() + [turn(2 * sign), *SETTLE, turn(-2 * sign), *SETTLE], None)
        shown = views(report)
        require(shown, f"{name}: the wheel zoomed nothing", report)
        scales = [scale for _, _, scale in shown]
        furthest = max(scales) if sign > 0 else min(scales)
        print(f"{name}: zoom {way} to {furthest}, back to {scales[-1]}")
        require(abs(furthest - NOTCH ** (2 * sign)) < 0.001,
                f"{name}: two notches gave a scale of {furthest}", report)
        require(scales[-1] == 1, f"{name}: the view stayed at a scale of {scales[-1]}", report)
        if name == "full-3d":
            # The card of a run without a window draws the zoomed battle itself. A scaled picture of
            # Software's has no line of the card's at that scale.
            carded = [float(zoom) for zoom in
                      re.findall(r"^Card scene: \d+x\d+ at zoom ([\d.]+), [1-9]\d* terrain quads, ",
                                 report, re.M)]
            require(any(abs(zoom - NOTCH ** (2 * sign)) < 0.001 for zoom in carded),
                    f"{name}: the card drew no picture at the zoom, only {carded}", report)


def switched_off(run, name):
    """With both settings off neither gesture reaches the view."""
    report = check(run, f"{name} settings off",
                   fixed_start() + drag(100, 0, 20) + [turn(2), *[None] * 30], None,
                   preferences={PAN: 0, WHEEL: 0})
    require("Camera " not in report, f"{name}: a gesture that is off moved the view", report)
    # Each setting holds its own gesture only.
    report = check(run, f"{name} pan off", fixed_start() + drag(100, 0, 10) + [turn(1), *SETTLE],
                   None, preferences={PAN: 0})
    require("Camera pan" not in report and views(report), f"{name}: Middle-click pans off", report)
    report = check(run, f"{name} zoom off", fixed_start() + [turn(1), *[None] * 10] + drag(100, 0, 10),
                   None, preferences={WHEEL: 0})
    require(pans(report) and all(scale == 1 for _, _, scale in views(report)),
            f"{name}: Mouse wheel zoom off", report)


def inverted(run, name):
    """Invert mouse zoom turns the wheel round."""
    report = check(run, f"{name} inverted wheel", fixed_start() + [turn(1), *SETTLE], None,
                   preferences={INVERT: 1})
    require(abs(views(report)[-1][2] - 1 / NOTCH) < 0.001, f"{name}: the wheel was not inverted", report)


def moved_layout(run, name):
    """The player's key layout names the pan's button and the wheel's modifier."""
    with tempfile.TemporaryDirectory() as folder:
        installed = Path(folder) / "Keys" / "camera-moved"
        installed.mkdir(parents=True)
        (installed / "oakeys.yaml").write_text(LAYOUT_TEXT, encoding="utf-8")
        def played(what, steps):
            return check(run, f"{name} {what}", fixed_start() + steps, None,
                         preferences={LAYOUT: "camera-moved"}, extra=["--user-folder", folder])

        stock = played("stock chords", drag(100, 0, 10) + [turn(2), *SETTLE])
        right = played("pan on the right button", drag(100, 0, 10, button="right"))
        down, up = key(1073742048, 224)
        held = played("zoom with Control", [[down] + turn(2) + [up], *SETTLE])
    require("Camera " not in stock, f"{name}: a chord the layout moved still answered", stock)
    (before, after), = pans(right)
    require(after[0] > before[0], f"{name}: the layout's pan button did not pan", right)
    require(views(held) and abs(views(held)[-1][2] - NOTCH ** 2) < 0.001,
            f"{name}: the layout's zoom chord did not zoom", held)


def scrolls(run, name):
    """Arrow keys and the screen's edges scroll the battle, but not under an open typed line."""
    rest = [move(300, 185)]
    # A display frame is a tick here, so ten frames are ten steps of a scroll.
    wait = [None] * 10
    right_edge = [move(639, 230)]

    def held(*keys, first=()):
        return [[*first, *(each[0] for each in keys)], *wait, [*(each[1] for each in keys), *rest], None]

    def played(what, steps, **preferences):
        return check(run, f"{name} {what}", fixed_start() + [rest, None] + steps, None, **preferences)

    def steps_of(report):
        return [(int(x), int(y)) for x, y in
                re.findall(r"^Scrolled view to (-?\d+),(-?\d+) at tick", report, re.M)]

    # The same presses before the line opens and after Escape prove that each one scrolls.
    presses = [step for each in (RIGHT, LEFT, DOWN, UP) for step in held(each)]
    presses += [right_edge, *wait, rest, None]
    report = played("typed line", presses + [ENTER, None] + presses + [ESCAPE, None] + presses)
    parts = re.split(r"^Console line (?:at|closed at tick) .*$", report, flags=re.M)
    require(len(parts) == 3, f"{name}: the typed line did not open and close once", report)
    before, typing, after = map(steps_of, parts)
    print(f"{name}: scroll steps before, under and after the typed line: "
          f"{len(before)}, {len(typing)}, {len(after)}")
    require(len(before) >= 40 and len(after) >= 40, f"{name}: a held key or an edge scrolled nothing", report)
    require(not typing, f"{name}: the view scrolled under the typed line: {typing}", report)

    # Left and Up win on their axes, whether the key or the edge asks for them.
    for what, steps, axis in (
            ("left and right", held(LEFT, RIGHT), 0),
            ("up and down", held(UP, DOWN), 1),
            ("left against the right edge", held(LEFT, first=right_edge), 0),
            ("right against the left edge", held(RIGHT, first=[move(0, 230)]), 0),
            ("up against the bottom edge", held(UP, first=[move(300, 479)]), 1),
            ("down against the top edge", held(DOWN, first=[move(300, 0)]), 1)):
        report = played(what, steps)
        places = steps_of(report)
        require(len(places) >= 2 and places[-1][axis] < places[0][axis] and
                places[-1][1 - axis] == places[0][1 - axis],
                f"{name}: {what} scrolled to {places}", report)

    # Edge scroll off leaves the keys.
    report = played("edge scroll off", [right_edge, *wait, rest, None], preferences={EDGE: 0})
    require(not steps_of(report), f"{name}: an edge scrolled with Edge scroll off", report)
    report = played("keys with edge scroll off", held(RIGHT), preferences={EDGE: 0})
    require(steps_of(report), f"{name}: Edge scroll off stopped the arrow keys", report)


def distances(run, name):
    """The pan's speed grows with the distance past its 12-pixel dead zone, up to 128 pixels more."""
    went = {}
    for across in (12, 12 + 64, 12 + 128, 12 + 180):
        report = check(run, f"{name} pan by {across}", fixed_start() + drag(across, 0, 24), None)
        (before, after), = pans(report)
        went[across] = after[0] - before[0]
    print(f"{name}: distances {went}")
    require(went[12] == 0, f"{name}: the dead zone moved the view: {went}")
    require(went[76] > 0 and abs(went[140] - 2 * went[76]) <= 2 and went[192] == went[140],
            f"{name}: the pan's speed does not follow the pointer: {went}")


def picked(run, name):
    """A click while the view is zoomed lands on the unit drawn under the pointer."""
    about = (100, 100)
    scale = NOTCH ** 2
    drawn = [round(at + (king - at) * scale) for at, king in zip(about, KING)]
    def slot(place, *zoom):
        report = check(run, f"{name} click at {place}",
                       fixed_start() + [*zoom, click(*place), None, None], None)
        return re.findall(r"^Selected slot (\d+)", report, re.M)

    king = slot(KING)
    require(len(king) == 1, f"{name}: no unit at {KING}: {king}")
    zoomed = [turn(2, about), *SETTLE]
    require(slot(drawn, *zoomed) == king, f"{name}: a click at {drawn} while zoomed missed the king")
    require(slot(KING, *zoomed) == [], f"{name}: a click where the king was drawn before still took it")


def turned(run, name):
    """An order given in the turned view goes to the ground the picture shows there."""
    def alt(kind):
        return {"kind": kind, "keycode": 1073742050, "scancode": 226}

    turn_view = [[move(200, 200)], [alt("key_down")], [{"kind": "button_down"}], [move(240, 270)],
                 [{"kind": "button_up"}], [alt("key_up")], None]
    target = (330, 250)
    report = check(run, f"{name} turned order", fixed_start() + [click(*KING), None, None] + turn_view +
                   [click(*target), None, None, *[None] * 200, [move(20, 20)], None], None)
    require("Camera yaw 10 pitch 17.5" in report, f"{name}: the view did not turn", report)
    require("Order target on the drawn ground" in report,
            f"{name}: the order's place was not read from the picture", report)
    require("Turned view: " in report and "Without a place in the turned view" not in report,
            f"{name}: the turned view was not drawn whole", report)
    # The king stops where the picture showed the ground under the pointer.
    screens = re.findall(r"^Slot (\d+) screen (-?\d+),(-?\d+) cell", report, re.M)
    require(screens, f"{name}: no unit on the turned picture", report)
    _, column, row = screens[-1]
    require(abs(int(column) - target[0]) <= 12 and abs(int(row) - target[1]) <= 12,
            f"{name}: the king stopped at {column},{row}, not under {target}", report)


def straightened(run, name):
    """Alt+R keeps the ground in the middle of the view, whatever moved the turned view before."""
    alt_down, alt_up = key(1073742050, 226)
    right_down, right_up = key(1073741903, 79)
    middle = (FIELD[0] // 2, FIELD[1] // 2)

    def orbit(across, down):
        return [[move(200, 200)], [alt_down], [{"kind": "button_down"}], [move(200 + across, 200 + down)],
                [{"kind": "button_up"}], [alt_up], None]

    unlock = [[alt_down], key(117, 24), [alt_up], None]

    def held(down, up, frames):
        return [down, *[None] * frames, up, None]

    def corner(across, down):
        """The arrow keys held until the view stops in a corner of the map, zoomed in."""
        keys = [key(1073741903, 79) if across > 0 else key(1073741904, 80),
                key(1073741905, 81) if down > 0 else key(1073741906, 82)]
        return [turn(4, middle), *SETTLE, *held([each[0] for each in keys], [each[1] for each in keys], 400)]

    moves = {"turn": orbit(80, 0), "tilt": orbit(0, -70),
             # All the way round in five drags, and a little more: the view must still be turned.
             "round": unlock + [step for _ in range(5) for step in orbit(292, 0)],
             "down": orbit(0, 150),
             "bottom right": corner(1, 1), "top left": corner(-1, -1),
             "zoom": [turn(2, (330, 160)), *SETTLE],
             "scroll": [[move(*middle)], [right_down], *[None] * 24, [right_up], None]}
    order = [click(*middle), None, None, None]
    reset = [[alt_down], key(114, 21), [alt_up], None, None]

    def places(steps):
        report = check(run, f"{name} straightened after {' '.join(steps)}",
                       fixed_start() + [click(*KING), None, None] +
                       [step for word in steps for step in moves[word]] + order + reset + order, None)
        require("Reset view: classic projection." in report, f"{name}: Alt+R did nothing", report)
        found = re.findall(r"target XYZ (-?\d+),(-?\d+),(-?\d+)", report)
        require(len(found) == 2, f"{name}: {len(found)} orders were given, not 2, after {steps}", report)
        return [[int(word) / 65536 for word in place] for place in found]

    apart = {}
    for steps in (("turn", "tilt", "zoom", "scroll"), ("scroll", "zoom", "tilt", "turn"),
                  ("tilt", "scroll", "turn", "zoom"), ("zoom", "turn", "scroll", "tilt"),
                  ("bottom right", "round", "tilt"), ("tilt", "round", "bottom right"),
                  ("top left", "round", "down"), ("turn", "top left", "tilt"),
                  ("bottom right", "turn", "scroll", "down")):
        before, after = places(steps)
        apart[" ".join(steps)] = [round(abs(before[at] - after[at]), 1) for at in (0, 2)]
    print(f"{name}: map pixels the middle moved at Alt+R: {apart}")
    require(all(far <= 2 for pair in apart.values() for far in pair),
            f"{name}: Alt+R moved the middle of the view, by {apart}")


def boxed(run, name):
    """A selection box dragged onto the side panel reaches the zoomed view's edge."""
    king = re.findall(r"^Selected slot (\d+)",
                      check(run, f"{name} king", fixed_start() + [click(*KING), None, None], None), re.M)
    # The pan and the zoom put the king past the map pixels an unzoomed playfield shows.
    steps = drag(-60, 0, 30) + [turn(-2, (500, 190)), *SETTLE]
    steps += [[move(350, 120)], [{"kind": "button_down"}], [move(600, 300)], None, None,
              [{"kind": "button_up"}], None, None]
    report = check(run, f"{name} box", fixed_start() + steps, None)
    (before, _), = pans(report)
    column = KING[0] + before[0] - views(report)[-1][0]
    require(FIELD[0] < column < FIELD[0] * NOTCH ** 2, f"{name}: the king is at column {column}", report)
    require(len(king) == 1 and re.findall(r"^Selected slot (\d+)", report, re.M) == king,
            f"{name}: a box over the king at column {column} did not take it", report)


def past_edges(run, name):
    """View past the map's edge moves the ground from each edge, and a press lands on the ground it is on."""
    order = (150, 150)
    # With the setting at 50, half the playfield lies past the edge the view was scrolled to.
    for what, scroll, moved in (("left", LEFT, (FIELD[0] // 2, 0)), ("right", RIGHT, (-(FIELD[0] // 2), 0)),
                                ("top", UP, (0, FIELD[1] // 2)), ("bottom", DOWN, (0, -(FIELD[1] // 2)))):
        def played(past, press):
            """The battle at the edge with its whole map revealed, and where an order from `press` went."""
            pictures = []
            steps = fixed_start()
            steps.insert(2, click(564, 93))
            steps += [[move(*ANCHOR)], None, click(*KING), None, [scroll[0]], *[None] * 170,
                      [scroll[1], move(*ANCHOR)], None, None]
            shown = check(run, f"{name} {what} {past}", steps, None, snapshot=True, pictures=pictures,
                          preferences={PAST: past})
            report = check(run, f"{name} {what} order {past}",
                           steps + [key(109, 16), None, click(*press), None, None], None, preferences={PAST: past})
            target = re.findall(r"^MOVE slot \d+ .* target XYZ (-?\d+),-?\d+,(-?\d+)$", report, re.M)
            require(len(target) == 1, f"{name}: {what}: the press at {press} gave no order", report)
            return pictures[0], [int(part) >> 16 for part in target[0]], views(shown)[-1][:2]

        # A press on the same ground in both pictures, on the playfield in each.
        press = [at if by >= 0 else at - by for at, by in zip(order, moved)]
        held, target, view = played(0, press)
        past, past_target, past_view = played(50, [at + by for at, by in zip(press, moved)])
        require(view == past_view, f"{name}: {what}: the match's view left the map: {view}, {past_view}")
        same = black = ground = beyond = 0
        for y in range(40, 376, 8):
            for x in range(4, FIELD[0], 8):
                from_x, from_y = x - moved[0], y - moved[1]
                pixel = ppm_pixel(past, x, y)
                if 0 <= from_x < FIELD[0] and 40 <= from_y < 376:
                    ground += 1
                    same += pixel == ppm_pixel(held, from_x, from_y)
                elif not (0 <= from_x < FIELD[0] and 0 <= from_y < FIELD[1]):
                    beyond += 1
                    black += max(pixel) == 0
        print(f"{name}: {what}: {same} of {ground} points moved with the ground, {black} of {beyond} black past it; "
              f"orders to {target} and {past_target}")
        require(ground > 500 and same >= ground * 0.98, f"{name}: {what}: the ground did not move")
        require(beyond > 500 and black == beyond, f"{name}: {what}: the picture past the map is not black")
        require(all(abs(a - b) <= 1 for a, b in zip(target, past_target)),
                f"{name}: {what}: a press on the same ground ordered {target} and {past_target}")

    # Zoomed out at the bottom edge, the monarch is drawn, and taken, a quarter of the playfield higher.
    out = fixed_start() + [turn(-4), *SETTLE, [DOWN[0]], *[None] * 60, [DOWN[1]], None]
    report = check(run, f"{name} zoomed edge", out, None, preferences={PAST: 25})
    first = views(check(run, f"{name} first view", fixed_start() + [None], None))
    column, row, scale = views(report)[-1]
    start = first[0] if first else (336, 2824, 1.0)
    king = [round((at + seen - corner) * scale) for at, seen, corner in zip(KING, start, (column, row))]
    king[1] -= FIELD[1] // 4
    for place, taken in ((king, 1), ((king[0], king[1] + FIELD[1] // 4), 0)):
        report = check(run, f"{name} click at {place}", out + [click(*place), None, None], None,
                       preferences={PAST: 25})
        require(len(re.findall(r"^Selected slot (\d+)", report, re.M)) == taken,
                f"{name}: past the edge a click at {place} selected otherwise than {taken}", report)


def drawn(run, name):
    """The playfield shows the scaled ground, and the panels keep their own size."""
    pictures = []
    for steps in ([None], [turn(2)], [turn(2)], [turn(2), *SETTLE, turn(-2)]):
        rest = [None] * (280 - len(steps))
        check(run, f"{name} picture", fixed_start() + [[move(*ANCHOR)]] + steps + rest, None,
              snapshot=True, pictures=pictures)
    plain, zoomed, again, back = pictures
    require(zoomed == again, f"{name}: the same zoom drew two pictures")
    require(plain == back, f"{name}: zooming in and out left the picture changed")
    require(plain != zoomed, f"{name}: the zoom drew nothing new")
    for x in range(0, FIELD[0], 4):
        require(ppm_pixel(plain, x, FIELD[1] + 20) == ppm_pixel(zoomed, x, FIELD[1] + 20),
                f"{name}: the bar changed with the zoom at column {x}")


def unlock_again(run, name):
    """Alt+U takes the opposite setting on the next start of the same profile."""
    down, up = key(1073742050, 226)
    for size in ("640x480", "1920x1080"):
        with tempfile.TemporaryDirectory() as home:
            for expected in ("1", "0"):
                steps = fixed_start() + [None, [down], key(117, 24), [up], None]
                report = check(run, f"{name} Alt+U {size}", steps, None,
                               profile_home=home, extra=["--resolution", size])
                require(f"unlocked {expected}" in report, f"{name} {size}: wrong pose on Alt+U", report)
                profile = (Path(home) / "preferences.conf").read_text(encoding="utf-8")
                if expected == "1":
                    require('"open-annihilation.unlocked-camera" "1"' in profile,
                            f"{name} {size}: Settings did not keep Alt+U", profile)
                else:
                    require('"open-annihilation.unlocked-camera" "1"' not in profile,
                            f"{name} {size}: Settings kept the camera unlocked", profile)
                print(f"{name} {size}: Alt+U saved unlocked {expected}")


def main(renderer, command):
    """Runs every case of one renderer, several at once."""
    run = [*command, f"--renderer={renderer}"]
    window = [word for word in without_seed(run) if word != "--headless-check"]
    cases = [(case, window, f"{renderer} window") for case in
             (drags, zooms, switched_off, inverted, moved_layout)]
    cases += [(case, run, renderer) for case in (scrolls, distances, picked, boxed, past_edges, drawn)]
    if renderer == "full-3d":
        cases += [(case, run, renderer) for case in (zooms, turned, straightened, unlock_again)]
    with ThreadPoolExecutor(max_workers=4) as pool:
        runs = [(case.__name__, pool.submit(case, *words)) for case, *words in cases]
    failed = [f"{case}: {run.exception()}" for case, run in runs if run.exception()]
    if failed:
        sys.exit("\n\n".join(failed))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2:])
