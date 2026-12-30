#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play the fixture, a game made of nothing but the shared code's seams.

Usage: check_fixture_game.py GAME

Each run starts the real program with --game fixture under SDL's dummy
drivers and gives it a player's mouse and keys (--input-events). No game data
is read. The places below come from the fixture's map and art: a tower is 32
map pixels wide and 40 high, a height shows as half as many rows, and the
view starts at map pixel 64,32. The picture's names are the colours.

- The front end shows the layer's buttons. They open Settings and the Library.
- The Library names the fixture as the game being played, and none of the
  games it knows. It lists an installed key layout, and the letters typed into
  its search narrow the list, through the system's text input.
- Software draws the towers, each top in its team's colour, the selection box,
  the hill, the cursor and the radar. Hardware 2D shows the same picture.
- Full 3D draws the same view on the card, as near Software's as the limits of
  docs/kingdoms/rendering.md ask, plain and with Enhanced anti-aliasing at 2x.
- The wheel zooms in and out, and the towers grow and shrink by as much.
- A drag with Alt held turns the view in Full 3D: the tops are no longer
  upright squares. With Enhanced anti-aliasing at 2x the turned picture is the
  same one with its edges blended.
- In the match the menu's button opens Settings. Interface size at 200% makes
  the dialog's letters about twice as high, and OK stores it.
"""

import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "tools"))
import native_offline

WIDTH, HEIGHT = 1280, 960

# The battlefield in the frame, and the map pixel at its top left corner.
FIELD = (256, 64, 1024, 832)
VIEW = (64, 32)

GRASS, MOSS, ROCK = (72, 136, 56), (48, 104, 40), (136, 128, 112)
RED, BLUE, WALL = (216, 40, 40), (48, 80, 224), (184, 176, 152)
BOX, YELLOW, SPARK = (96, 255, 96), (255, 224, 32), (255, 128, 0)
FRONT, DOOR = (24, 32, 64), (120, 72, 144)

# Each tower's map column and row, the ground's height there and its colour.
TOWERS = ((304, 208, 0, RED), (432, 272, 0, BLUE), (656, 336, 48, BLUE))
TOWER_SIDE, TOWER_HEIGHT = 32, 40

# One wheel notch multiplies the scale by this much.
NOTCH = 1.15

# Where the pointer rests, on the ground beside the towers.
REST = (440, 300)

# The front end's control, and the layer's buttons where the fixture puts them.
START = (640, 620)
LIBRARY_BUTTON = (36, 36)
SETTINGS_BUTTON = (84, 36)
MATCH_SETTINGS = (128, 436)

# A drop-down of Settings and its list lie at the left end of their row.
DROP_DOWN = 10

# The match's first frame, as every renderer draws it: at the map's own scale
# the fixture's models, lines and ground come out the same on the card.
MATCH_FRAME = "0000ee1f37cec61531e30a6d84fe608fd0467bb708bc35cc9c6ecccef33fe0e4"

# How near Full 3D's view from above is to Software's (docs/kingdoms/rendering.md):
# the SSIM of the plain picture and of the one at 2x, the levels a channel may
# differ by, and the share of the battlefield that may differ by more at a model.
FULL_SSIM, FULL_2X_SSIM = 0.985, 0.97
LEVELS, MODEL_SHARE = 2, 0.005

# A key layout, the package that every game can use.
LAYOUT = "tower-keys"
LAYOUT_MANIFEST = f"""oakeys: 1
id: "{LAYOUT}"
name: "Tower keys"
version: "1"
author:
  name: "Ada"
tags: [grid]
base: oa-default
"""

# What Enhanced anti-aliasing leaves of the plain turned picture: the bound
# the Kingdoms check of the same drawing holds it to (check_native_aa.py).
TURNED_SSIM = 0.92


def move(at):
    """Moves the pointer."""
    return [{"kind": "pointer_move", "x": at[0], "y": at[1]}]


def click(at):
    """Presses and releases the first button at a place."""
    return move(at) + [{"kind": "button_down"}, {"kind": "button_up"}]


def key(code, scan, kinds=("key_down", "key_up")):
    """Presses and releases a key."""
    return [{"kind": kind, "keycode": code, "scancode": scan} for kind in kinds]


def wheel(notches):
    """Turns the wheel over the resting pointer, a notch in each event."""
    step = 1 if notches > 0 else -1
    return [{"kind": "wheel", "x": REST[0], "y": REST[1], "dx": 0, "dy": step}] * abs(notches)


def typed(words):
    """Types words, as the system's text input gives them."""
    return [{"kind": "text", "text": words}]


def turn():
    """Drags the view round with Alt held."""
    alt = (1073742050, 226)
    return [key(*alt, ("key_down",)), [{"kind": "button_down"}],
            move((REST[0] + 40, REST[1] + 70)), [{"kind": "button_up"}],
            key(*alt, ("key_up",)), move(REST)]


ESCAPE = key(27, 41)
MATCH = [click(START), move(REST)]


class Shown:
    """What one run wrote and drew."""

    def __init__(self, name, report, picture, preferences):
        self.name = name
        self.report = report
        self.preferences = preferences
        self.picture = picture
        header, size, _, self.pixels = picture.split(b"\n", 3)
        self.require(header == b"P6" and size == f"{WIDTH} {HEIGHT}".encode(),
                     f"the snapshot is {header} {size}")

    def require(self, condition, message):
        """Leaves the check when a condition fails."""
        if not condition:
            lines = [line for line in self.report.splitlines() if line.startswith("fixture:")]
            sys.exit("\n".join([f"{self.name}: {message}", *lines]))

    def says(self, pattern):
        """The groups of the one line of the report that matches."""
        found = re.findall(f"^fixture: {pattern}$", self.report, re.M)
        self.require(len(found) == 1, f"the report has no line {pattern!r}")
        return found[0]

    def at(self, x, y):
        """A pixel's colour."""
        place = (y * WIDTH + x) * 3
        return tuple(self.pixels[place:place + 3])

    def holds(self, x, y, colour):
        """Requires a pixel's colour."""
        self.require(self.at(x, y) == colour, f"pixel {x},{y} is {self.at(x, y)}, not {colour}")

    def place(self, control):
        """A dialog control's place where it was last laid out."""
        found = re.findall(rf"^Dialog control {re.escape(control)} (\d+) (\d+) (\d+) (\d+)$",
                           self.report, re.M)
        self.require(found, f"no control {control}")
        return tuple(map(int, found[-1]))

    def press(self, control, part=2):
        """A click on the middle of a dialog's control, or at a smaller part of its width."""
        x, y, width, height = self.place(control)
        return click((x + width // part, y + height // 2))

    def letters(self, control):
        """The height of the words on a button, in pixels."""
        x, y, width, height = self.place(control)
        inset = height // 5
        rows = [[self.at(column, row) for column in range(x + inset, x + width - inset)]
                for row in range(y + inset, y + height - inset)]
        face = rows[0][0]
        inked = [at for at, row in enumerate(rows)
                 if any(max(abs(a - b) for a, b in zip(pixel, face)) > 96 for pixel in row)]
        self.require(inked, f"{control} has no words")
        return inked[-1] - inked[0] + 1

    def patch(self, colour):
        """The battlefield's pixels of one colour: their bounds, and how many."""
        left, top, width, height = FIELD
        wanted = bytes(colour)
        columns, rows, count = [], [], 0
        for y in range(top, top + height):
            row = self.pixels[(y * WIDTH + left) * 3:(y * WIDTH + left + width) * 3]
            at = row.find(wanted)
            while at >= 0:
                if at % 3 == 0:
                    columns.append(left + at // 3)
                    rows.append(y)
                    count += 1
                    at = row.find(wanted, at + 3)
                else:
                    at = row.find(wanted, at + 1)
        self.require(count, f"no pixel is {colour}")
        return min(columns), min(rows), max(columns) + 1, max(rows) + 1, count


def play(game, name, steps, *arguments, settle=4, **options):
    """Gives a run its steps, one a frame from the second, and returns what it showed."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        inputs = home / "events.json"
        inputs.write_text(json.dumps({"steps": [
            {"frame": frame, "events": events} for frame, events in enumerate(steps, 2)
        ]}), encoding="utf-8")
        preferences = home / "preferences.conf"
        preferences.write_text(native_offline.preferences_text() + "".join(
            f'"open-annihilation.{option.replace("_", "-")}" "{value}"\n'
            for option, value in options.items()), encoding="utf-8")
        layout = home / "player" / "Keys" / LAYOUT / "oakeys.yaml"
        layout.parent.mkdir(parents=True)
        layout.write_text(LAYOUT_MANIFEST, encoding="utf-8")
        picture = home / "frame.ppm"
        environment = dict(
            os.environ, HOME=folder, XDG_DATA_HOME=str(home / "data"),
            XDG_CONFIG_HOME=str(home / "config"), SDL_VIDEO_DRIVER="dummy",
            SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software", OA_NOTE_LIBRARY="1")
        run = subprocess.run(
            [game, "--game", "fixture", "--skip-intro", "--mute", *arguments,
             "--preferences-file", preferences, "--data-dir", home / "data",
             "--user-folder", home / "player", "--input-events", inputs,
             "--frames", str(len(steps) + 1 + settle),
             "--snapshot", picture],
            env=environment, capture_output=True, text=True, errors="replace", timeout=120,
            check=False)
        if run.returncode or not picture.is_file():
            sys.exit(f"{name}: exit status {run.returncode}\n{run.stdout}{run.stderr}")
        return Shown(name, run.stdout, picture.read_bytes(),
                     preferences.read_text(encoding="utf-8"))


def luminance_ssim(first, second):
    """The mean SSIM of two pictures' battlefields, on luminance, over blocks of 8 by 8."""
    side, weights = 8, (0.299, 0.587, 0.114)
    steady, contrast = (0.01 * 255) ** 2, (0.03 * 255) ** 2
    left, top, width, height = FIELD
    total = 0.0
    for y in range(top, top + height, side):
        for x in range(left, left + width, side):
            rows = [((y + row) * WIDTH + x) * 3 for row in range(side)]
            one = b"".join(first.pixels[at:at + side * 3] for at in rows)
            two = b"".join(second.pixels[at:at + side * 3] for at in rows)
            if one == two:
                total += 1
                continue
            a, b = ([sum(part * weight for part, weight in zip(block[at:at + 3], weights))
                     for at in range(0, len(block), 3)] for block in (one, two))
            count = len(a)
            mean_a, mean_b = sum(a) / count, sum(b) / count
            spread_a = sum(value * value for value in a) / count - mean_a ** 2
            spread_b = sum(value * value for value in b) / count - mean_b ** 2
            shared = sum(p * q for p, q in zip(a, b)) / count - mean_a * mean_b
            total += ((2 * mean_a * mean_b + steady) * (2 * shared + contrast) /
                      ((mean_a ** 2 + mean_b ** 2 + steady) * (spread_a + spread_b + contrast)))
    return total / (width * height / side / side)


def check_front(front):
    """The front end holds the fixture's picture, and the layer's two buttons on it."""
    front.require(front.says(r"place (.+), renderer .*") == "front end", "a match runs")
    front.holds(5, 950, FRONT)
    front.holds(*START, DOOR)
    for button in (LIBRARY_BUTTON, SETTINGS_BUTTON):
        near = {front.at(button[0] + across, button[1] + down)
                for across in range(-12, 13, 4) for down in range(-12, 13, 4)}
        front.require(len(near) > 4, f"no button is drawn at {button}")
    front.holds(*REST, YELLOW)


def check_battle(battle):
    """Software's picture: the ground, the towers in their teams' colours, the cursor, the radar."""
    battle.require(battle.says(r"place (\w+), renderer (.+), zoom (\S+), turn (\S+) (\S+)") ==
                   ("match", "software", "1", "0", "0"), "the view is not the first one")
    battle.says(r"unturned view: 3 models, 4 lines, by the fixture's rasteriser")
    across, down = FIELD[0] - VIEW[0], FIELD[1] - VIEW[1]
    for x, z, ground, colour in TOWERS:
        column, foot = x + across, z + down - ground // 2
        battle.holds(column + 10, foot - TOWER_HEIGHT // 2 + 5, colour)
        battle.holds(column + 10, foot - TOWER_HEIGHT // 2 - 10, colour)
        battle.holds(column, foot + 5, WALL)
    # The first tower's selection box and the particle over it.
    x, z, _, _ = TOWERS[0]
    battle.holds(x + across - 24, z + down + 24, BOX)
    battle.holds(x + across, z + down - 32, SPARK)
    # Two squares of ground side by side, and the hill's.
    battle.holds(FIELD[0] + 16, FIELD[1] + 16, MOSS)
    battle.holds(FIELD[0] + 48, FIELD[1] + 16, GRASS)
    battle.holds(656 + across + 24, 336 + down + 10, ROCK)
    # The arrow's point is where the pointer is, and it widens downwards.
    for right, below, there in ((0, 0, True), (11, 11, True), (0, 11, True), (11, 0, False)):
        colour = battle.at(REST[0] + right, REST[1] + below)
        battle.require((colour == YELLOW) == there, f"the cursor {right},{below} away is {colour}")
    # The map's picture fills the radar, 1280 by 1024 on a square of 256, and
    # each tower's mark lies at its place on it.
    left, top, width, height = map(int, battle.says(r"radar at (\d+) (\d+) (\d+) (\d+)"))
    battle.require((left, width) == (0, 256) and abs(height - 256 * 1024 / 1280) < 1 and
                   abs(top - (256 - height) / 2) < 1, "the map lies elsewhere on the radar")
    for x, z, _, colour in TOWERS:
        battle.holds(x * 256 // 1280, top + z * height // 1024, colour)
    battle.holds(656 * 256 // 1280 + 8, top + 336 * height // 1024 + 8, ROCK)
    # The shared code asked for every rule the profile holds.
    reads = battle.says(r"rules read: colours (\d+), teams (\d+), cursors (\d+), radar (\d+)")
    battle.require("0" not in reads, f"a rule was never read: {reads}")
    digest = hashlib.sha256(battle.picture).hexdigest()
    battle.require(digest == MATCH_FRAME, f"the frame is {digest}, not {MATCH_FRAME}")


def check_from_above(full, battle, samples):
    """The card drew the view from above: every model, line and square of ground."""
    full.require(full.says(r"place match, renderer (.+), zoom \S+, turn 0 0") == "full-3d",
                 "another renderer drew")
    ground, models, lines, drawn = map(int, full.says(
        r"view from above: (\d+) ground quads, (\d+) models, (\d+) lines, "
        r"(\d+) samples along a pixel, by the card"))
    full.require(ground > 0, "no ground was drawn")
    full.require((models, lines, drawn) == (len(TOWERS), 4, samples),
                 f"{models} models and {lines} lines were drawn at {drawn} samples")
    return luminance_ssim(battle, full)


def check_full(full, battle):
    """Full 3D's default frame is Software's, but for what a model and a line may differ by."""
    likeness = check_from_above(full, battle, 1)
    left, top, width, height = FIELD
    across, down = left - VIEW[0], top - VIEW[1]
    boxes = []
    reach = TOWER_SIDE // 2 + 1
    for x, z, ground, _ in TOWERS:
        column, foot = x + across, z + down - ground // 2
        boxes.append((column - reach, foot - TOWER_HEIGHT // 2 - reach,
                      column + reach, foot + reach))
    near = [(right, below) for right in (-1, 0, 1) for below in (-1, 0, 1)]
    models = seams = 0
    for y in range(top, top + height):
        for x in range(left, left + width):
            wanted, given = battle.at(x, y), full.at(x, y)
            if wanted == BOX:
                full.require(any(full.at(x + right, y + below) == BOX for right, below in near),
                             f"the selection box's pixel {x},{y} is not within a pixel")
            if wanted == given:
                continue
            if BOX in (wanted, given) and any(battle.at(x + right, y + below) == BOX
                                              for right, below in near):
                continue
            full.require(any(box[0] <= x < box[2] and box[1] <= y < box[3] for box in boxes),
                         f"pixel {x},{y} is {given}, not Software's {wanted}, and no model's")
            if max(abs(a - b) for a, b in zip(wanted, given)) > LEVELS:
                models += 1
                seams += (x - across) % 32 in (0, 31) or (y - down) % 32 in (0, 31)
    print(f"Full 3D from above: SSIM {likeness:.4f} with Software, {models} pixels of models "
          f"over {LEVELS} levels, {seams} of them on a seam")
    full.require(likeness >= FULL_SSIM, f"SSIM is {likeness:.4f} with Software's picture")
    full.require(models <= MODEL_SHARE * width * height, f"{models} pixels of models differ")
    full.require(seams == 0, f"{seams} pixels differ on a tile seam")
    digest = hashlib.sha256(full.picture).hexdigest()
    full.require(digest == MATCH_FRAME, f"the frame is {digest}, not {MATCH_FRAME}")


def check_full_smooth(smooth, battle, near, near_battle):
    """At 2x the view from above is Software's, and zoomed in its edges are blended."""
    likeness = check_from_above(smooth, battle, 2)
    smooth.require(likeness >= FULL_2X_SSIM, f"SSIM is {likeness:.4f} with Software's picture")
    # At the map's own scale every edge of the fixture lies between two pixels,
    # so there is none to blend; the limit on the SSIM is for that scale alone.
    near_likeness, mixed = check_from_above(near, near_battle, 2), blended(near)
    print(f"Full 3D from above at 2x: SSIM {likeness:.4f} with Software; zoomed in "
          f"{near_likeness:.4f}, and {mixed} blended pixels")
    near.require(mixed > 1000, f"{mixed} pixels are blended")


def check_zoom(shown, notches):
    """The first tower's top is as wide and as high as the scale says."""
    scale = NOTCH ** notches
    zoom = float(shown.says(r"place match, renderer software, zoom (\S+), turn 0 0"))
    shown.require(abs(zoom - scale) < 0.001, f"the zoom is {zoom}, not {scale:.4f}")
    left, top, right, bottom, _ = shown.patch(RED)
    for side in (right - left, bottom - top):
        shown.require(abs(side - TOWER_SIDE * scale) <= 1,
                      f"the tower's top is {right - left} by {bottom - top} at zoom {zoom}")


def check_turned(turned, samples):
    """The turned view is drawn from the scene, and its tops are turned squares."""
    yaw, pitch = map(float, turned.says(r"place match, renderer full-3d, zoom 1, turn (\S+) (\S+)"))
    turned.require(yaw != 0 and pitch != 0, f"the view is turned by {yaw} and {pitch}")
    ground, drawn = turned.says(
        r"turned view: (\d+) ground triangles, 3 models, 4 lines, 1 particles, "
        r"(\d+) samples along a pixel(?:, by the processor)?")
    turned.require(int(ground) > 0, "no ground was drawn")
    turned.require(int(drawn) == samples, f"{drawn} samples were drawn, not {samples}")
    left, top, right, bottom, count = turned.patch(RED)
    room = (right - left) * (bottom - top)
    turned.require(TOWER_SIDE ** 2 / 2 < count < room * 0.9,
                   f"the tower's top is {count} pixels of {right - left} by {bottom - top}")


def blended(shown):
    """How many of the battlefield's pixels are of no colour the fixture has."""
    plain = {GRASS, MOSS, ROCK, RED, BLUE, WALL, BOX, YELLOW, SPARK, (32, 64, 32),
             (112, 104, 88), (0, 0, 0)}
    left, top, width, height = FIELD
    return sum(shown.at(x, y) not in plain
               for y in range(top, top + height) for x in range(left, left + width))


def check_screen(shown, screen, behind):
    """A screen of the layer lies over the picture and leaves the rest of it as it was."""
    x, y, width, height, _ = map(int, shown.says(
        rf"layer screen {screen} at (\d+) (\d+) (\d+) (\d+), (\d+)%"))
    shown.require(0 < x and 0 < y and x + width < WIDTH and y + height < HEIGHT,
                  f"{screen} lies at {x},{y}, {width} by {height}")
    inside = [(x + width * part // 9, y + height // 2) for part in range(1, 9)]
    shown.require(all(shown.at(*at) != behind.at(*at) for at in inside),
                  f"{screen} is not drawn at its place")


def check_library(game, opened):
    """The Library is the running game's: its name, its packages, and typing in the search."""
    said = (r"library: playing (.*) and (\d) of the four games, installed(.*), "
            r"(\d+) rows, search '(.*)'")
    name, others, installed, _, _ = opened.says(said)
    opened.require((name, others) == ("Fixture", "0"),
                   f"the Library says that {name or 'no other game'} is playing, and {others} rows")
    opened.require(installed.split() == [LAYOUT], f"the installed packages are {installed}")
    # The game's card is the first one, over Total Annihilation's.
    first, second = (opened.place(f"library.games.{row}.name") for row in ("fixture", "totala"))
    opened.require(first[1] + first[3] <= second[1], "the fixture's card is not the first")
    faces = {opened.at(first[0] + across, first[1] + down)
             for across in range(0, 60, 2) for down in range(0, first[3], 2)}
    opened.require(len(faces) > 1, "the fixture's name is not drawn")

    steps = [click(LIBRARY_BUTTON), [], opened.press("library.tab.keys"), []]
    keys = play(game, "Library keys", steps)
    steps += [keys.press("library.search"), []]
    ready = play(game, "Library search", steps)
    full = play(game, "Library search typed", [*steps, typed("tower")])
    for shown, words in ((ready, ""), (full, "tower")):
        shown.require(shown.says(r"text input (\w+)") == "on", "the field takes no text")
        shown.require(shown.says(said)[4] == words, f"the search does not hold '{words}'")
    before, after = int(ready.says(said)[3]), int(full.says(said)[3])
    full.require(before > after == 1, f"the list has {after} rows of {before}")
    x, y, width, height = full.place("library.search")
    full.require(any(ready.at(column, row) != full.at(column, row)
                     for row in range(y, y + height) for column in range(x, x + width)),
                 "the letters are not drawn in the field")
    opened.require(opened.says(r"text input (\w+)") == "off", "text input runs with no field")


def check_interface_size(game, opened):
    """Chooses 200% in the match's Settings, and OK stores it."""
    steps = [*MATCH, ESCAPE, click(MATCH_SETTINGS), None]
    steps = [step or [] for step in steps]
    row = "settings.nav.user-interface"
    steps += [opened.press(row), []]
    page = play(game, "user interface page", steps)
    steps += [page.press("settings.interface-size", DROP_DOWN), []]
    choices = play(game, "interface sizes", steps)
    steps += [choices.press("settings.interface-size.200", DROP_DOWN), []]
    large = play(game, "interface at 200%", steps)
    for shown, percent in ((opened, "100"), (large, "200")):
        shown.require(shown.says(r"layer screen settings at [\d ]+, (\d+)%") == percent,
                      f"Settings is not at {percent}%")
    before, after = opened.letters("settings.ok"), large.letters("settings.ok")
    print(f"Settings at 200%: letters {after} pixels high, and {before} at 100%")
    # A font's size is a whole number of pixels, so the letters are not twice as high to the pixel.
    large.require(1.75 * before <= after <= 2.25 * before,
                  f"OK's letters are {after} pixels high at 200%, and were {before}")
    large.require('"open-annihilation.interface-size"' not in large.preferences,
                  "the size was stored before OK")
    stored = play(game, "interface size stored", [*steps, large.press("settings.ok")])
    stored.require('"open-annihilation.interface-size" "200"' in stored.preferences,
                   "OK did not store the size")
    stored.require("layer screen" not in stored.report, "OK left Settings open")


def main():
    """Plays every run, the ones that stand alone side by side."""
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    game = sys.argv[1]
    full = "--renderer=full-3d"
    software = "--renderer=software"
    runs = {
        "front end": lambda name: play(game, name, [move(REST)]),
        "Library": lambda name: play(game, name, [click(LIBRARY_BUTTON)]),
        "Settings": lambda name: play(game, name, [click(SETTINGS_BUTTON)]),
        "Software": lambda name: play(game, name, MATCH, software),
        "Hardware 2D": lambda name: play(game, name, MATCH, "--renderer=hardware-2d"),
        "Full 3D": lambda name: play(game, name, MATCH, full),
        "Full 3D at 2x": lambda name: play(game, name, MATCH, full, anti_aliasing=2),
        "Full 3D at 2x, zoomed in": lambda name: play(
            game, name, [*MATCH, wheel(3)], full, settle=50, anti_aliasing=2),
        "zoom in": lambda name: play(game, name, [*MATCH, wheel(3)], software, settle=50),
        "zoom out": lambda name: play(game, name, [*MATCH, wheel(-3)], software, settle=50),
        "turned": lambda name: play(game, name, [*MATCH, *turn()], full),
        "turned at 2x": lambda name: play(game, name, [*MATCH, *turn()], full, anti_aliasing=2),
        "match Settings": lambda name: play(game, name, [*MATCH, ESCAPE, click(MATCH_SETTINGS)]),
    }
    with ThreadPoolExecutor(max_workers=4) as pool:
        shown = dict(zip(runs, pool.map(lambda name: runs[name](name), runs)))
    check_front(shown["front end"])
    check_screen(shown["Library"], "library", shown["front end"])
    check_screen(shown["Settings"], "settings", shown["front end"])
    battle = shown["Software"]
    check_battle(battle)
    flat = shown["Hardware 2D"]
    flat.require(flat.says(r"place match, renderer (.+), zoom 1, turn 0 0") == "hardware-2d",
                 "another renderer drew")
    flat.require(flat.picture == battle.picture, "the picture is not Software's")
    check_full(shown["Full 3D"], battle)
    check_full_smooth(shown["Full 3D at 2x"], battle, shown["Full 3D at 2x, zoomed in"],
                      shown["zoom in"])
    check_library(game, shown["Library"])
    check_zoom(shown["zoom in"], 3)
    check_zoom(shown["zoom out"], -3)
    plain, smooth = shown["turned"], shown["turned at 2x"]
    check_turned(plain, 1)
    check_turned(smooth, 2)
    likeness, mixed = luminance_ssim(plain, smooth), (blended(plain), blended(smooth))
    print(f"Turned at 2x: SSIM {likeness:.4f} with the plain picture, "
          f"{mixed[1]} blended pixels and {mixed[0]} without")
    smooth.require(likeness >= TURNED_SSIM, f"SSIM is {likeness:.4f} with the plain picture")
    smooth.require(mixed[1] > 1000 + mixed[0],
                   f"{mixed[1]} pixels are blended, and {mixed[0]} without")
    check_screen(shown["match Settings"], "settings", battle)
    check_interface_size(game, shown["match Settings"])
    print("fixture-game: every seam held")


if __name__ == "__main__":
    main()
