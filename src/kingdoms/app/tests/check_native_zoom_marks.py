#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The marks of a Kingdoms battle stay on what they mark when the view is zoomed.

The same battle is drawn at three zooms, from above and turned. Each mark is
found in the game's own picture and held to the place of its unit, or to the
point the player pressed.
"""

from concurrent.futures import ThreadPoolExecutor
import re
import sys

from battle_steps import check, click, key
from check_native_camera import NOTCH, SETTLE, require, turn, views
from check_native_skirmish import fixed_start

# The pointer's place while a mark that does not follow it is measured.
AWAY = (20, 20)
NOTCHES = (0, 3, -2)
SHIFT = key(1073742049, 225)
CTRL = key(1073742048, 224)
MONARCH = [CTRL[0]] + key(109, 16) + [CTRL[1]]
HEALTH_BARS = key(96, 53)
# Both lie on ground the king sees at every zoom.
ORDERS = ((330, 150), (340, 260))
# From above, a mark's middle lies this many map pixels from its order, in the classic view too.
MARK_OFFSET = (-4, -5.5)
BOX = (180, 130, 340, 260)
SITE = (330, 250)
TOWER = (224, 405)


def move(place):
    """Moves the pointer."""
    return [{"kind": "pointer_move", "x": place[0], "y": place[1]}]


def turned_view():
    """Turns and tilts the view as a player does, by a drag with Alt held."""
    def alt(kind):
        return {"kind": kind, "keycode": 1073742050, "scancode": 226}

    return [move((200, 200)), [alt("key_down")], [{"kind": "button_down"}], move((240, 270)),
            [{"kind": "button_up"}], [alt("key_up")], None]


class Picture:
    """One frame of the battle, and where it says its units are."""

    def __init__(self, run, name, steps, notches, turns, select=True, extra=(), size=(640, 480)):
        chosen = [MONARCH, None, None] if select else [None, None, None]
        # Every run is as long as the others, so the ring's dashes stand alike.
        # The wheel turns one notch first, so the report names the view at the map's own scale too.
        view = turned_view() if turns else [None] * 7
        view += [turn(1), *[None] * 60, turn(notches - 1), *SETTLE, move(AWAY), None]
        pictures = []
        self.name = name
        self.report = check(run, name, fixed_start() + [move(AWAY)] + chosen + view + steps, None,
                            snapshot=True, pictures=pictures, extra=extra, size=size, timeout=180)
        self.zoom = NOTCH ** notches
        self.width = size[0]
        self.pixels = pictures[0].split(b"\n", 3)[3]
        self.field = size[0] - 128, size[1] - 100

    def at(self, x, y):
        """The colour of a pixel."""
        first = 3 * (y * self.width + x)
        return self.pixels[first:first + 3]

    def row(self, y):
        """The bytes of a row of the playfield."""
        first = 3 * y * self.width
        return self.pixels[first:first + 3 * self.field[0]]

    def green(self):
        """The bounds of a full-health ring's green, whose lines a turned view smooths."""
        found = []
        for y in range(self.field[1]):
            row = self.row(y)
            found += [(x, y) for x, (red, green, blue) in enumerate(zip(row[::3], row[1::3], row[2::3]))
                      if green > red + 60 and green > blue + 60]
        return bounds(found)

    def beside(self, other, chosen=lambda x, y: True):
        """The bounds of the pixels that differ from another picture's, of those a test chooses."""
        found = []
        for y in range(self.field[1]):
            if self.row(y) != other.row(y):
                found += [(x, y) for x in range(self.field[0])
                          if chosen(x, y) and self.at(x, y) != other.at(x, y)]
        return bounds(found)

    def unit(self):
        """Where the picture shows the king."""
        turned = re.findall(r"^Slot \d+ screen (-?\d+),(-?\d+) cell", self.report, re.M)
        if turned:
            return tuple(map(int, turned[-1]))
        king = re.search(r"^LIVE slot \d+ ARAKING \S+ XYZ (\d+),(\d+),(\d+) ", self.report, re.M)
        require(king and views(self.report), f"{self.name}: no unit or no view in the report", self.report)
        across, height, down = (int(word) / 65536 for word in king.groups())
        left, top, zoom = views(self.report)[-1]
        require(abs(zoom - self.zoom) < 0.001, f"{self.name}: the zoom is {zoom}", self.report)
        return (across - left) * zoom, (down - height / 2 - top) * zoom


def bounds(found):
    """The left, top, right and bottom of some pixels, or None."""
    if not found:
        return None
    columns, rows = zip(*found)
    return min(columns), min(rows), max(columns), max(rows)


def middle(box):
    """The centre of a rectangle."""
    return (box[0] + box[2]) / 2, (box[1] + box[3]) / 2


def near(place, wanted, room):
    """Whether two points lie within some pixels of each other on both axes."""
    return all(abs(a - b) <= room for a, b in zip(place, wanted))


def ring(run, name, turns, extra=(), size=(640, 480)):
    """The ring stays about its unit, and grows and shrinks with it."""
    shown = []
    for notches in NOTCHES:
        picture = Picture(run, f"{name} ring at {notches}", [None], notches, turns, extra=extra, size=size)
        box = picture.green()
        require(box, f"{picture.name}: no ring in the picture", picture.report)
        shown.append((picture, box, picture.unit()))
    plain, box, unit = shown[0]
    offset = [at - of for at, of in zip(middle(box), unit)]
    span = box[2] - box[0] + 1
    require(near(middle(box), unit, span), f"{plain.name}: the ring is at {box}, its unit at {unit}")
    for picture, box, unit in shown[1:]:
        wanted = [of + by * picture.zoom for of, by in zip(unit, offset)]
        print(f"{picture.name}: ring {box}, unit {unit}")
        require(near(middle(box), wanted, 4),
                f"{picture.name}: the ring is about {middle(box)}, not {wanted}")
        require(abs(box[2] - box[0] + 1 - span * picture.zoom) <= 4,
                f"{picture.name}: a ring {span} pixels wide is {box[2] - box[0] + 1} at {picture.zoom}")


def health(run, name, turns):
    """The health bar lies under the middle of its unit."""
    for notches in NOTCHES:
        plain = Picture(run, f"{name} no bar at {notches}", [None, None], notches, turns, select=False)
        barred = Picture(run, f"{name} bar at {notches}", [HEALTH_BARS, None], notches, turns, select=False)
        box = barred.beside(plain)
        require(box, f"{barred.name}: no bar in the picture", barred.report)
        unit = barred.unit()
        below = middle(box)[1] - unit[1]
        print(f"{barred.name}: bar {box}, unit {unit}")
        require(abs(middle(box)[0] - unit[0]) <= 3 and 4 <= below <= 12 * max(1, barred.zoom) + 3,
                f"{barred.name}: the bar is at {box}, its unit at {unit}")


def orders(run, name, turns):
    """Each queued order's mark stands where the player pressed."""
    down, up = SHIFT
    queue = [[down], click(*ORDERS[0]), None, click(*ORDERS[1]), None, move(AWAY), None]
    for notches in NOTCHES:
        held = Picture(run, f"{name} orders at {notches}", queue + [None, None], notches, turns)
        free = Picture(run, f"{name} no orders at {notches}", queue + [[up], None], notches, turns)
        # Wide enough for a mark, and too narrow for the dots of the path beside it.
        reach = 12 * held.zoom
        for place in ORDERS:
            wanted = place if turns else [at + by * held.zoom for at, by in zip(place, MARK_OFFSET)]
            box = held.beside(free, lambda x, y, wanted=wanted: near((x, y), wanted, reach))
            print(f"{held.name}: mark {box}, wanted about {wanted}")
            require(box and near(middle(box), wanted, 3 * max(1, held.zoom)),
                    f"{held.name}: the mark of {place} is at {box}", held.report)
            require(box[2] - box[0] + 1 >= 18 * held.zoom,
                    f"{held.name}: only {box} of the mark of {place} is there", held.report)


def drag_box(run, name, turns):
    """The drag's box runs between the pointer's two places, and takes the unit in it."""
    drag = [move(BOX[:2]), [{"kind": "button_down"}], move(BOX[2:]), *[None] * 8]
    for notches in NOTCHES:
        plain = Picture(run, f"{name} no box at {notches}", [None] * 11, notches, turns, select=False)
        held = Picture(run, f"{name} box at {notches}", drag, notches, turns, select=False)
        # The cursor stands at the box's last corner and reaches past it.
        box = held.beside(plain, lambda x, y: x < BOX[2] - 40 or y < BOX[3] - 40)
        print(f"{held.name}: box {box}")
        require(box and near(box[:2], BOX[:2], 3) and near(box[2:], BOX[2:], 3),
                f"{held.name}: the box is at {box}, not {BOX}", held.report)
        done = Picture(run, f"{name} box let go at {notches}",
                       drag + [[{"kind": "button_up"}], move(AWAY), None], notches, turns, select=False)
        require(re.search(r"^Selected slot \d+", done.report, re.M),
                f"{done.name}: the box did not take the king", done.report)


def building(run, name, turns):
    """The building to place stands under the pointer."""
    for notches in NOTCHES:
        plain = Picture(run, f"{name} no building at {notches}", [None] * 4, notches, turns)
        held = Picture(run, f"{name} building at {notches}",
                       [click(*TOWER), move(SITE), None, None], notches, turns)
        box = held.beside(plain)
        print(f"{held.name}: building {box}")
        # A site is a whole cell, and the tower rises from it.
        room = 24 * max(1, held.zoom)
        require(box and abs(middle(box)[0] - SITE[0]) <= room and
                box[1] - room <= SITE[1] <= box[3] + room,
                f"{held.name}: the building is at {box}, not at {SITE}", held.report)


def picked(run, name, turns):
    """A click on the unit where the picture shows it chooses it."""
    for notches in NOTCHES:
        still = Picture(run, f"{name} still at {notches}", [None], notches, turns, select=False)
        place = [round(word) for word in still.unit()]
        taken = Picture(run, f"{name} click at {notches}", [click(*place), None, None], notches, turns,
                        select=False)
        require(re.search(r"^Selected slot \d+", taken.report, re.M),
                f"{taken.name}: a click on the king at {place} missed him", taken.report)


def other_sizes(run, name, turns):
    """The ring stays about its unit in larger windows too."""
    for size in ((1024, 768), (1280, 720)):
        ring(run, f"{name} {size[0]}x{size[1]}", turns,
             extra=("--resolution", f"{size[0]}x{size[1]}"), size=size)


def main(renderer, command):
    """Runs every mark of one renderer, several at once. Only Full 3D turns the view."""
    run = [*command, f"--renderer={renderer}"]
    cases = [(case, turns) for case in (ring, health, orders, drag_box, building, picked, other_sizes)
             for turns in ((False, True) if renderer == "full-3d" else (False,))]
    with ThreadPoolExecutor(max_workers=6) as pool:
        runs = [(f"{case.__name__} {'turned' if turns else 'above'}",
                 pool.submit(case, run, f"{renderer} {'turned' if turns else 'above'}", turns))
                for case, turns in cases]
    failed = [f"{case}: {done.exception()}" for case, done in runs if done.exception()]
    if failed:
        sys.exit("\n\n".join(failed))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2:])
