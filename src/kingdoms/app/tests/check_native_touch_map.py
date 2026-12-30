#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Move and zoom a Kingdoms battle with fingers, keep nine groups, and build from the pad's ring.

Every case plays at 1024x768, whose battle has the tablet's screen, and in a window of
852x393, whose battle is drawn at 1040x480 with the phone's. Points are the frame's. The view
is the fixed one, and then Full 3D's, turned: a run without a window draws it at both sizes.
"""

from concurrent.futures import ThreadPoolExecutor
import re
import sys

from battle_steps import check, click, darien_steps, key, ppm_pixel
from check_native_touch_overlays import HOLD, HOLD_FRAMES, finger, fixed_start, held, pad, windowed

TABLET = dict(size=(1024, 768), extra=("--resolution", "1024x768"))
PHONE = dict(size=(852, 393), extra=("--resolution", "852x393"))
MOVED = re.compile(r"^Fingers moved the view to (-?\d+),(-?\d+)\.$", re.MULTILINE)
ZOOMED = re.compile(r"^Camera view (-?\d+),(-?\d+) zoom (\S+) at tick \d+\.$", re.MULTILINE)
# The monarch stands here on the map at a fixed start, in the middle of the first view.
MONARCH = (592, 3040)
# A group's command, then the unit it left selected.
GROUP = re.compile(r"^Key command at tick \d+: (\w+) (\d)\.$(?:\s^Selected local units: 1\.$"
                   r"\s^Selected slot (\d+)$)?", re.MULTILINE)
# Where a turned picture shows the monarch.
SCREEN = re.compile(r"^Slot \d+ screen (-?\d+),(-?\d+) cell", re.MULTILINE)
WAIT = [None] * 4


def at(which, kind, x, y):
    """One finger's event at a point."""
    return {"kind": f"finger_{kind}", "x": x, "y": y, "finger": which}


def pair(kind, one, other):
    """The same event of two fingers."""
    return [at(0, kind, *one), at(1, kind, *other)]


def expect(name, got, wanted, report):
    """End the check where a run gave something else."""
    if got != wanted:
        sys.exit(f"{name} gave {got}, expected {wanted}\n{report}")


def moved(name, report, begun, by):
    """Check that the fingers left the view this far from where it was. A window smaller than
    its frame rounds their points by one."""
    places = [(int(x), int(y)) for x, y in MOVED.findall(report)]
    if not places or any(abs(now - was - far) > 1
                         for now, was, far in zip(places[-1], begun, by)):
        sys.exit(f"{name} moved the view to {places[-1:]}, from {begun} and not by {by}\n{report}")


def map_cases(command, name, options, field):
    """Two fingers move the map as far as they go, zoom it, and move it by its new size."""
    options = dict(options, timeout=180, notes=[])
    start = fixed_start() + WAIT
    first = (MONARCH[0] - field[0] // 2, MONARCH[1] - field[1] // 2)

    def two_fingers():
        steps = start + [
            pair("down", (500, 250), (600, 250)),
            pair("move", (480, 230), (580, 230)),
            pair("move", (440, 210), (540, 210)),
            # Twice as far apart about the same middle: 390 to 590.
            pair("move", (390, 210), (590, 210)), None,
            pair("move", (370, 190), (570, 190)),
            # And back to the first distance.
            pair("move", (420, 190), (520, 190)), None,
            pair("up", (420, 190), (520, 190)), None]
        report = check(windowed(command), f"{name} two fingers", steps, None,
                       "Fingers moved the view to", **options)
        zooms = list(ZOOMED.finditer(report))
        expect(f"{name} pinch", [zoom[3] for zoom in zooms][:2], ["2", "1"], report)
        larger, back = zooms[:2]
        moved(f"{name} pan", report[:larger.start()], first, (60, 40))
        moved(f"{name} pan of the zoomed map", report[larger.end():back.start()],
              (int(larger[1]), int(larger[2])), (10, 10))

    yield two_fingers

    def one_finger(choice, scrolls):
        steps = start + [[at(0, "down", 500, 250)], [at(0, "move", 460, 220)],
                         [at(0, "move", 430, 210)], [at(0, "up", 430, 210)], None]
        report = check(windowed(command), f"{name} one finger, {choice}", steps, None,
                       preferences={"open-annihilation.touch-drag": choice}, **options)
        if scrolls:
            moved(f"{name} drag with {choice}", report, first, (70, 40))
        else:
            expect(f"{name} drag with {choice}", MOVED.findall(report), [], report)

    phone = options["size"] == PHONE["size"]
    for choice, scrolls in (("automatic", phone), ("scroll", True), ("box", False)):
        yield lambda choice=choice, scrolls=scrolls: one_finger(choice, scrolls)


def turned_view():
    """Alt and a drag turn the view and tilt it."""
    def alt(kind):
        return {"kind": kind, "keycode": 1073742050, "scancode": 226}

    def move(x, y):
        return {"kind": "pointer_move", "x": x, "y": y}

    return [[move(300, 200)], [alt("key_down")], [{"kind": "button_down"}], [move(340, 270)],
            [{"kind": "button_up"}], [alt("key_up")], None]


def turned_cases(command, name, options, scale, centre, site):
    """In a turned view the ground goes with the fingers and grows with their spread, the pad
    keeps its groups, and a building of the ring is put on the ground the picture shows."""
    run = [*command, "--renderer=full-3d"]
    options = dict(options, timeout=180)
    start = fixed_start() + WAIT + turned_view()

    def two_fingers():
        steps = start + [
            pair("down", (500, 250), (600, 250)),
            pair("move", (480, 230), (580, 230)),
            pair("move", (440, 210), (540, 210)), None, None,
            pair("move", (390, 210), (590, 210)), None, None,
            pair("move", (440, 210), (540, 210)), None, None]
        report = check(run, f"{name} two fingers", steps, None, "Camera yaw 10 pitch 17.5",
                       "Turned view: ", **options)
        zooms = list(ZOOMED.finditer(report))
        expect(f"{name} pinch", [zoom[3] for zoom in zooms], ["2", "1"], report)
        panned = [(int(x), int(y)) for x, y in SCREEN.findall(report[:zooms[0].start()])]
        expect(f"{name} pan", bool(panned), True, report)
        gone = tuple(now - was for now, was in zip(panned[-1], panned[0]))
        if any(abs(far - by) > 1 for far, by in zip(gone, (-60, -40))):
            sys.exit(f"{name}: the monarch went by {gone} under fingers that went by (-60, -40)"
                     f"\n{report}")

    yield two_fingers
    yield lambda: pad_groups(run, name, options, start + [pad("up"), None])
    yield lambda: ring_places(run, f"{name} build ring", options, start, scale, centre, site,
                              "Order target on the drawn ground")


def chapter():
    """Start the first chapter, whose party of twelve fills nine groups. Its films take a key."""
    door, player, ok, start = darien_steps()
    return [None, door + key(27, 41), None, player, None, ok, None, start, None, key(13, 40),
            None, None]


def stored_groups(name, report, stored, wanted):
    """Check which groups a run stored and which it selected; the units selected."""
    found = GROUP.findall(report)
    expect(f"{name} stored groups",
           [group for word, group, _ in found if word == "CreateSquad"], stored, report)
    recalled = [(group, slot) for word, group, slot in found if word == "RetrieveSquad"]
    expect(f"{name} recalled groups", [group for group, _ in recalled], wanted, report)
    return [slot for _, slot in recalled]


def layer(*steps):
    """Steps while View is held, which is the pad's groups."""
    return [[{"kind": "pad_down", "button": "back"}], *steps,
            [{"kind": "pad_up", "button": "back"}], None]


def pad_groups(run, name, options, steps):
    """The D-pad and Y, B and A are the groups 1 to 7: held each stores the selection, and
    pressed it selects. X is 8, which a script has no word for."""
    for button in ("up", "right", "down", "left", "y", "b", "a"):
        steps = steps + layer([{"kind": "pad_down", "button": button}], *[None] * HOLD_FRAMES,
                              [{"kind": "pad_up", "button": button}]) + layer(pad(button))
    report = check(run, f"{name} groups on the pad", steps, None, preferences=HOLD, **options)
    numbers = [str(number) for number in range(1, 8)]
    slots = stored_groups(name, report, numbers, numbers)
    expect(f"{name} unit in the pad's groups", len(set(slots) - {""}), 1, report)


def group_cases(run, name, options, units, stores, chips, wedges, turn=()):
    """STORE fills the groups 1 to 9 with a unit each, and each chip selects its own again. A pad
    stores and selects the same nine with its buttons and its ring. `turn` turns the view once the
    units are picked: the chips and the ring are then used in the turned view."""
    options = dict(options, timeout=180)
    facts = ("Camera yaw 10 pitch 17.5", "Turned view: ") if turn else ()
    numbers = [str(number) for number in range(1, 10)]

    def fingers():
        steps = chapter()
        for unit, store in zip(units, stores):
            steps += [finger(*unit), None, finger(*store), None]
        steps += turn
        for chip in chips:
            steps += [finger(*chip), None]
        report = check(run, f"{name} groups", steps, None, *facts, **options)
        slots = stored_groups(name, report, numbers, numbers)
        expect(f"{name} units in the groups", len(set(slots) - {""}), 9, report)

    yield fingers

    picked = chapter() + [pad("down"), click(*units[0]), None, *turn]
    yield lambda: pad_groups(run, name, options, picked)

    # The pad's ring has all nine; 8 and 9 are taken there.
    def pad_ring():
        steps = list(picked)
        for x, y in wedges:
            aimed = [{"kind": "pointer_move", "x": x, "y": y}]
            steps += layer(None, aimed + [{"kind": "button_down"}], *[None] * HOLD_FRAMES,
                           [{"kind": "button_up"}])
            steps += layer(None, aimed, None)
        report = check(run, f"{name} groups on the pad's ring", steps, None, *facts,
                       preferences=HOLD, **options)
        stored_groups(name, report, numbers[7:], numbers[7:])

    yield pad_ring


def ring_places(run, name, options, start, scale, centre, site, *facts, second=False):
    """The top wedge of the pad's build ring is the monarch's first building, and with NEXT his
    seventh. It is carried to the site and ordered there."""
    x, y = centre
    out = 86 * scale // 1000
    top, right = ([{"kind": "pointer_move", "x": x, "y": y - out}],
                  [{"kind": "pointer_move", "x": x + out, "y": y}])
    given = [{"kind": "pad_up", "button": "lb"}]
    opened = [{"kind": "pointer_move", "x": x, "y": y}, {"kind": "pad_down", "button": "lb"}]
    unit, aims = ("ARAGOD", [right, given, top, pad("a")]) if second else ("ARAWALL", [top, given])
    steps = start + [pad("up"), *[None] * 8, opened, *aims, None, click(*site), None, None]
    check(run, name, steps, None,
          ordered=("Selected local units: 1.", f"Place {unit} from slot ",
                   "MobileBuild target XYZ", *facts), **options)


def build_cases(command, name, options, scale, centre, site):
    """The pad's build ring gives the buildings of its first page and of its second."""
    options = dict(options, timeout=180, notes=[])
    for page, second in (("first", False), ("second", True)):
        yield lambda page=page, second=second: ring_places(
            windowed(command), f"{name} build ring, {page} page", options, fixed_start() + WAIT,
            scale, centre, site, second=second)


def part(picture, x, y, width, height):
    """The pixels of a part of a snapshot."""
    return [ppm_pixel(picture, column, row) for row in range(y, y + height)
            for column in range(x, x + width)]


def button_cases(command, name, options, button, shown, tip):
    """A finger's press shows on the button without the battle's pointer over it, and a button
    held for the delay shows its help."""
    options = dict(options, timeout=180, notes=[], snapshot=True, preferences=HOLD)
    x, y, width, height = button
    start = fixed_start() + WAIT

    def pressed(near, frames):
        pictures = []
        check(windowed(command), f"{name} pressed button", start +
              [[at(0, "down", *near)], *[None] * frames], None, pictures=pictures, **options)
        return pictures[0]

    def pointer():
        left, right = (pressed((x + width // 5, y + height // 2), 1),
                       pressed((x + width - width // 5, y + height // 2), 1))
        if part(left, *shown) != part(right, *shown):
            sys.exit(f"{name}: the pointer is drawn over the button the finger presses")

    yield pointer

    def helped():
        # The tip's fill is the shared painter's dark tone, and covers what lay there.
        before, after = pressed((x + 4, y + 4), 1), pressed((x + 4, y + 4), HOLD_FRAMES)
        # The help goes again after two and a half seconds, which a slow game's frames outlast.
        if ppm_pixel(after, *tip) != (132, 107, 66):
            after = pressed((x + 4, y + 4), HOLD_FRAMES // 3)
        if ppm_pixel(before, *tip) == (132, 107, 66) or ppm_pixel(after, *tip) != (132, 107, 66):
            sys.exit(f"{name}: held, the button shows {ppm_pixel(after, *tip)} for its help, and "
                     f"{ppm_pixel(before, *tip)} before")

    yield helped


def main():
    command = sys.argv[1:]
    # The chips narrow as they fill the tablet's row, 82 columns each and 56 for all nine.
    tablet_units = [(271, 556), (367, 603), (384, 492), (463, 537), (320, 523), (528, 506),
                    (305, 443), (368, 443), (528, 410)]
    tablet_stores = [(column, 583) for column in (160, 242, 324, 406, 488, 570, 652, 660, 660)]
    tablet_chips = [(140 + 56 * number, 583) for number in range(9)]
    # The phone's keep their 48 columns, 52 apart.
    phone_units = [(278, 269), (392, 267), (472, 250), (327, 232), (533, 220), (392, 204),
                   (312, 157), (375, 157), (534, 123)]
    phone_stores = [(122 + 52 * number, 311) for number in range(9)]
    phone_chips = [(104 + 52 * number, 311) for number in range(9)]
    tablet_groups = (tablet_units, tablet_stores, tablet_chips, [(57, 348), (88, 295)])
    phone_groups = (phone_units, phone_stores, phone_chips, [(37, 217), (56, 184)])
    full = [*command, "--renderer=full-3d"]
    jobs = [
        *map_cases(command, "tablet", TABLET, (896, 720)),
        *map_cases(command, "phone", PHONE, (912, 432)),
        *group_cases(windowed(command), "tablet", dict(TABLET, notes=[]), *tablet_groups),
        *group_cases(windowed(command), "phone", dict(PHONE, notes=[]), *phone_groups),
        *group_cases(full, "turned tablet", TABLET, *tablet_groups, turn=turned_view()),
        *build_cases(command, "tablet", TABLET, 1600, (400, 300), (520, 420)),
        *build_cases(command, "phone", PHONE, 1000, (456, 200), (520, 280)),
        *turned_cases(command, "turned tablet", TABLET, 1600, (400, 300), (520, 420)),
        *turned_cases(command, "turned phone", dict(PHONE, size=(1040, 480)), 1000, (456, 200),
                      (520, 280)),
        # MONARCH on the tablet, and MORE on the phone, whose window is smaller than its frame.
        *button_cases(command, "tablet", TABLET, (12, 217, 89, 44), (12, 217, 89, 44), (300, 115)),
        *button_cases(command, "phone", PHONE, (8, 290, 64, 42), (8, 239, 50, 32), (150, 185)),
    ]
    with ThreadPoolExecutor(max_workers=8) as pool:
        for done in [pool.submit(job) for job in jobs]:
            done.result()


if __name__ == "__main__":
    main()
