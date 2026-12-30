#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Photo mode over a Kingdoms battle, at 640x480 and 1920x1080.

A skirmish and a campaign stop while it is open, so their tick trace is a
prefix of the same run with no photo mode. A playing recording does not
stop, so its trace matches a watch that never opened photo mode.
"""

from pathlib import Path
import shutil
import sys
import tempfile

from battle_steps import check, darien_steps, fixed_start, key
from check_native_playback import WATCH_LISTED


F9 = key(1073741890, 66)
ENTER = key(13, 40)
RIGHT = key(1073741903, 79)
LEFT_KEY = key(1073741904, 80)
PAGE_UP = key(1073741899, 75)
PAGE_DOWN = key(1073741902, 78)
TAB = key(9, 43)
SPACE = key(32, 44)
PERIOD = key(46, 55)
COMMA = key(44, 54)
EQUALS = key(61, 46)
SHIFT = key(1073742049, 225)
ALT = key(1073742050, 226)
CTRL = key(1073742048, 224)
# G, H, M, T, R and C, as the photo and camera keys.
GUIDES = key(103, 10)
PANEL = key(104, 11)
MARK = key(109, 16)
FOLLOW = key(116, 23)
CLASSIC = key(114, 21)
COPY = key(99, 6)

def held(modifier, pressed):
    """Hold a modifier around one key press, all in one frame."""
    return [modifier[0], *pressed, modifier[1]]


def back_tab():
    """Shift+Tab."""
    return held(SHIFT, TAB)


def hold(code, scan, frames):
    """Hold a key down across frames, so a pan or a mark can move."""
    down = {"kind": "key_down", "keycode": code, "scancode": scan}
    up = {"kind": "key_up", "keycode": code, "scancode": scan}
    return [[down], *([None] * (frames - 1)), [up]]


def drag():
    """Drag the battlefield, left of the panel at either window size."""
    return [
        [{"kind": "pointer_move", "x": 200, "y": 200}, {"kind": "button_down"}],
        [{"kind": "pointer_move", "x": 280, "y": 220}],
        [{"kind": "button_up"}],
    ]


def panel_walk():
    """Change every offered look and capture row, and leave the clock alone.

    Hidden focus starts on Leave. Tab lands on Camera. Six more reach Time,
    and Space folds it, so Run, the speed slider, Step and Between ticks
    never take a key. The next stop after Look is Depth. The walk tabs
    onto it and away, so the depth page stays closed. Marking (before this
    walk) turns Poster on, so its
    extent row sits between Poster and Smooth edges. Left there leaves the
    marked area for the view. Size and smooth edges stay on the one draw
    Kingdoms can save. Copy is switched off and on again, so the picture
    taken after the walk is still offered to the clipboard.
    """
    steps = []

    def tab():
        steps.append(TAB)

    def press(key_press):
        tab()
        steps.append(key_press)

    tab()
    for _ in range(6):
        tab()
    steps.append(SPACE)
    tab()
    tab()
    for _ in range(5):
        press(RIGHT)
    press(SPACE)
    press(RIGHT)
    press(RIGHT)
    press(SPACE)
    tab()
    tab()
    tab()
    tab()
    steps.append(LEFT_KEY)
    tab()
    press(RIGHT)
    press(RIGHT)
    steps.append(back_tab())
    steps.append(RIGHT)
    return steps


def photo_body():
    """What a player does once the battle is on screen, from opening photo mode."""
    steps = [F9, None, None]
    steps += hold(1073741903, 79, 4)
    steps += drag()
    steps += [PAGE_UP, PAGE_UP, PAGE_DOWN, GUIDES, PANEL, None, PANEL]
    steps += [held(ALT, LEFT_KEY), FOLLOW, held(ALT, CLASSIC), MARK]
    steps += hold(1073741903, 79, 3)
    steps += panel_walk()
    # A pointer move hides the focus ring, so Enter takes the photo.
    steps.append([{"kind": "pointer_move", "x": 40, "y": 40}])
    steps.append(ENTER)
    steps += [None] * 24
    steps.append(held(CTRL, COPY))
    steps += [None] * 4
    steps.append(F9)
    steps += [None] * 8
    return steps


def clock_body():
    """Step one tick, run slowly, then freeze again. No picture is taken."""
    return [F9, None, None, PERIOD, None, None, None, None, EQUALS, None, None, None,
            None, None, None, SPACE, None, None, None, F9, None]


def visits(report):
    """The visit lines, each as the fields after 'Photo visit:'."""
    rows = []
    for line in report.splitlines():
        if not line.startswith("Photo visit: "):
            continue
        body = line[len("Photo visit: "):].split()
        if len(body) % 2:
            sys.exit(f"visit line has a dangling word: {line}")
        rows.append(dict(zip(body[0::2], body[1::2])))
    return rows


def story(rows):
    """Each field's values in the order they changed."""
    if not rows:
        return "no visit line"
    lines = []
    for name in rows[0]:
        values = []
        for row in rows:
            if not values or values[-1] != row[name]:
                values.append(row[name])
        lines.append(name + ": " + " ".join(values))
    return "\n".join(lines)


def changed(rows, label, field):
    """The field took more than one value."""
    values = {row[field] for row in rows}
    if len(values) < 2:
        sys.exit(f"{label}: {field} stayed {sorted(values)}\n{story(rows)}")


def still_visit(rows, label):
    """The clock stayed frozen, and every offered change shows on a visit line."""
    if len(rows) < 2:
        sys.exit(f"{label} wrote {len(rows)} visit lines\n{story(rows)}")
    ticks = {row["tick"] for row in rows}
    times = {row["time"] for row in rows}
    if times != {"frozen"} or len(ticks) != 1:
        sys.exit(f"{label} did not stay frozen on one tick\n{story(rows)}")
    for key in ("zoom", "guide", "panel", "mark", "preset", "vignette", "roundness", "grain",
                "grainsize", "frame", "selection", "bars", "poster", "names", "copy"):
        changed(rows, label, key)
    # Mark chooses the marked area. The extent row then returns to the view.
    extents = []
    for row in rows:
        if not extents or extents[-1] != row["extent"]:
            extents.append(row["extent"])
    if extents != ["0", "1", "0"]:
        sys.exit(f"{label}: poster extent ran {' '.join(extents)}, not view, marked, view\n"
                 f"{story(rows)}")
    # A Kingdoms picture is one draw, so the larger sizes and smooth edges stay locked.
    for key in ("size", "smooth"):
        values = {row[key] for row in rows}
        if values != {"1"}:
            sys.exit(f"{label}: {key} is {sorted(values)}, not the one draw\n{story(rows)}")
    xs = {row["x"] for row in rows}
    zs = {row["z"] for row in rows}
    if len(xs) < 2 and len(zs) < 2:
        sys.exit(f"{label}: the view did not move\n{story(rows)}")
    if "0x0" not in {row["mark"] for row in rows}:
        sys.exit(f"{label}: the mark did not start empty\n{story(rows)}")


def run(command, name, steps, home, size, *facts, display=None, user_folder=None, notes=None):
    """One battle. The trace and the player's folder stay under home.

    user_folder is another run's player folder, so a recording made there can
    be watched. notes keeps a line the library writes when it cannot reach
    its catalogue.
    """
    width, _, height = size.partition("x")
    home.mkdir(parents=True, exist_ok=True)
    user = Path(user_folder) if user_folder is not None else home / "player"
    user.mkdir(parents=True, exist_ok=True)
    return check(
        command, name, steps, None, *facts,
        display=display, size=(int(width), int(height)), timeout=180, profile_home=home,
        notes=notes,
        extra=("--resolution", size, "--user-folder", str(user),
               "--trace-digest", str(home / "battle.oat")),
    )


def prefix(photo_home, free_home, label):
    """The frozen visit's trace is the start of the run that never opened photo mode."""
    short = (photo_home / "battle.oat").read_bytes()
    longer = (free_home / "battle.oat").read_bytes()
    if not short or not longer.startswith(short) or len(longer) <= len(short):
        sys.exit(f"{label} trace is {len(short)} bytes against a free run of {len(longer)}")
    print(f"{label}: frozen trace {len(short)} bytes, free run {len(longer)}")


def same_trace(photo_home, free_home, label):
    """A playing recording's trace matches a watch that never opened photo mode."""
    photo = (photo_home / "battle.oat").read_bytes()
    free = (free_home / "battle.oat").read_bytes()
    if not photo or photo != free:
        sys.exit(f"{label} traces differ: photo {len(photo)} bytes, free {len(free)}")
    print(f"{label}: recording trace {len(photo)} bytes, same as without photo mode")


def saved_picture(home, label):
    """The photo file was written under the player's screenshots."""
    pictures = list((home / "player").glob("Screenshots/**/*.png"))
    if len(pictures) != 1:
        sys.exit(f"{label} left {pictures}")
    print(f"{label}: saved {pictures[0].name}")


def quiet_copy(steps, photo_at):
    """The same frames, without opening photo mode."""
    return steps[:photo_at] + [None] * (len(steps) - photo_at)


def battle(command, root, size, into, label, ready):
    """Open photo mode over one battle and hold its trace to a run without it."""
    body = photo_body()
    steps = list(into) + [None] * 20 + body
    photo_at = len(into) + 20
    home = root / "photo"
    report = run(command, f"{label} {size}", steps, home, size, ready,
                 "Photo mode opened", "Photo mode closed", "Photo: Needs Full acceleration",
                 "Photo: Saved")
    if not any(phrase in report for phrase in (
            "Copied", "the clipboard holds text only", "the clipboard did not take the photo",
            "not available in Game Mode")):
        sys.exit(f"{label} {size} did not copy\n{report}")
    still_visit(visits(report), f"{label} {size}")
    saved_picture(home, f"{label} {size}")
    free = root / "free"
    run(command, f"{label} {size} without photo mode", quiet_copy(steps, photo_at), free, size, ready)
    prefix(home, free, f"{label} {size}")


def clock(command, root, size, into, label, ready):
    """Step, slow and freeze, and read those off the visit line."""
    steps = list(into) + [None] * 20 + clock_body()
    report = run(command, f"{label} clock {size}", steps, root, size, ready, "Photo mode opened")
    rows = visits(report)
    ticks = []
    for row in rows:
        tick = int(row["tick"])
        if not ticks or ticks[-1] != tick:
            ticks.append(tick)
    slow = [row for row in rows if row["time"] == "slow"]
    if ticks != [ticks[0], ticks[0] + 1] or not slow or any(row["speed"] != "1" for row in slow):
        sys.exit(f"{label} clock {size} did not step and slow\n{story(rows)}")
    if not rows or rows[-1]["time"] != "frozen":
        sys.exit(f"{label} clock {size} did not freeze again\n{story(rows)}")
    print(f"{label} clock {size}: tick {ticks[0]} then {ticks[1]}, slow 1, frozen again")


def labels(command, root, size):
    """Fold the camera, land on Between ticks and step it back. Depth of field stays shut."""
    steps = fixed_start() + [None] * 20 + [F9, None, None, TAB, SPACE]
    # Time, Run, the speed, Step, then Between ticks. It opens on the last eighth.
    steps += [TAB] * 5 + [LEFT_KEY, None, None]
    report = run(command, f"labels {size}", steps, root, size, "Photo mode opened",
                 display={"list_texts": True})
    drawn = [line for line in report.splitlines() if line.startswith("Text drawn: ")]
    if 'Text drawn: "Vignette"' not in drawn:
        sys.exit(f"labels {size} did not draw Vignette")
    if 'Text drawn: "Depth of field"' in drawn:
        sys.exit(f"labels {size} drew Depth of field before the depth page was opened")
    rows = visits(report)
    shutters = sequence(rows, "shutter")
    fractions = sequence(rows, "fraction")
    if shutters != ["8", "7"] or "57344" not in fractions or "65536" not in fractions:
        sys.exit(f"labels {size} between ran {shutters} fractions {fractions}\n{story(rows)}")
    moved = [row for row in rows if row["shutter"] == "7"]
    if not moved or any(row["time"] != "frozen" or row["fraction"] != "57344" for row in moved):
        sys.exit(f"labels {size} eighth 7 was not a frozen 57344\n{story(rows)}")
    print(f"labels {size}: between 8 then 7, fraction 57344, Depth of field stays shut")


def sequence(rows, field):
    """One field's values in the order they changed."""
    values = []
    for row in rows:
        if field not in row:
            sys.exit(f"visit line has no {field}\n{story(rows)}")
        if not values or values[-1] != row[field]:
            values.append(row[field])
    return values


def shutter(command, root):
    """Shift+comma and Shift+period move the shutter. A running battle says to freeze.
    Comma on a skirmish says a recording is what can step back."""
    steps = fixed_start() + [None] * 20 + [
        F9, None, None,
        held(SHIFT, COMMA), None, None,
        held(SHIFT, PERIOD), None, None,
        SPACE, None,
        held(SHIFT, COMMA), None,
        COMMA, None, None,
    ]
    report = run(command, "shutter", steps, root, "640x480", "Skirmish battle at tick ",
                 "Photo mode opened", "Photo: Freeze the picture",
                 "Photo: Only while a recording plays")
    rows = visits(report)
    shutters = sequence(rows, "shutter")
    fractions = sequence(rows, "fraction")
    if "7" not in shutters or "57344" not in fractions or "65536" not in fractions:
        sys.exit(f"shutter ran {shutters} fractions {fractions}\n{story(rows)}")
    frozen = [row for row in rows if row["shutter"] == "7"]
    if not frozen or any(row["time"] != "frozen" or row["fraction"] != "57344" for row in frozen):
        sys.exit(f"shutter 7 was not a frozen 57344\n{story(rows)}")
    print(f"shutter: {shutters} fractions {fractions}")


def depth_page(command, root, size):
    """Open Depth and move Haze. Blur is on that page. Depth of field stays at 0."""
    steps = fixed_start() + [None] * 20 + [F9, None, None]
    # Depth is the thirteenth tab. Space opens it. Four more land on Haze:
    # the band, its width, the blur, then the haze. The tilt note takes no tab.
    steps += [TAB] * 13 + [SPACE, None, None]
    steps += [TAB] * 4 + [RIGHT, None, None, None]
    report = run(command, f"depth {size}", steps, root, size, "Photo mode opened",
                 display={"list_texts": True})
    drawn = [line for line in report.splitlines() if line.startswith("Text drawn: ")]
    for line in ('Text drawn: "Haze"', 'Text drawn: "Blur"'):
        if line not in drawn:
            near = [item for item in drawn if any(
                word in item for word in ("Depth", "Haze", "Blur", "Band"))]
            sys.exit(f"depth {size} did not draw {line}\n" + "\n".join(near))
    rows = visits(report)
    hazes = sequence(rows, "haze")
    if hazes == ["0"] or len(hazes) < 2:
        sys.exit(f"depth {size} haze stayed {hazes}\n{story(rows)}")
    dofs = sequence(rows, "dof")
    if dofs != ["0"]:
        sys.exit(f"depth {size} depth of field moved {dofs}\n{story(rows)}")
    print(f"depth {size}: haze {' '.join(hazes)}, depth of field stayed 0")


def sticks(command, root):
    """The left stick pans the picture. The visit's place has to move."""
    stick = [{"kind": "pad_stick", "lx": 1000}]
    steps = fixed_start() + [None] * 20 + [F9, None, None] + [stick] * 8 + [None] * 4
    report = run(command, "sticks", steps, root, "640x480", "Skirmish battle at tick ",
                 "Photo mode opened")
    rows = visits(report)
    if len({row["x"] for row in rows}) < 2 and len({row["z"] for row in rows}) < 2:
        sys.exit(f"sticks did not move the view\n{story(rows)}")
    print(f"sticks: x {sequence(rows, 'x')} z {sequence(rows, 'z')}")


def recording_jump(command, root):
    """Freeze a playing recording and step back one tick. The file is not rewritten."""
    user = root / "player"
    user.mkdir(parents=True)
    (root / "recorded").mkdir(parents=True)
    replay = user / "Recordings" / "default" / "skirmish.tkd"
    play = fixed_start() + [None] * 80
    check(command, "record a skirmish for a step back", play, None, "Skirmish battle at tick ",
          extra=["--net-record", str(replay), "--user-folder", str(user)],
          profile_home=root / "recorded", timeout=180)
    if not replay.is_file():
        sys.exit("the skirmish left no recording")
    before = replay.stat()
    steps = [None] * 50
    for frame, events in WATCH_LISTED:
        steps[frame - 1] = events
    steps += [None] * 30 + [F9, None, None, SPACE, None, None, COMMA, None, None, None, None]
    report = run(command, "recording step back", steps, root / "watch", "640x480",
                 "Recorded battle at tick ", "Photo mode opened", user_folder=user, notes=[])
    told = "\n".join(line for line in report.splitlines() if line.startswith("Photo:"))
    if "Photo mode closed" in report:
        sys.exit(f"recording step back left photo mode\n{told}\n{report}")
    rows = [row for row in visits(report) if row["time"] == "frozen"]
    if len(rows) < 2:
        sys.exit(f"recording step back did not freeze\n{story(visits(report))}\n{told}")
    start = int(rows[0]["tick"])
    end = int(rows[-1]["tick"])
    if start < 1 or end != start - 1:
        sys.exit(
            f"recording step back went from tick {start} to {end}\n{story(visits(report))}\n{told}"
        )
    if rows[0]["x"] != rows[-1]["x"] or rows[0]["z"] != rows[-1]["z"]:
        sys.exit(f"recording step back moved the view\n{story(visits(report))}")
    after = replay.stat()
    if after.st_size != before.st_size or after.st_mtime_ns != before.st_mtime_ns:
        sys.exit("recording step back changed the recording file")
    print(f"recording step back: tick {start} then {end}, file unchanged")


def recording(command, root):
    """Record a short skirmish, then watch it with photo mode and without."""
    user = root / "player"
    user.mkdir(parents=True)
    (root / "recorded").mkdir(parents=True)
    replay = user / "Recordings" / "default" / "skirmish.tkd"
    play = fixed_start() + [None] * 80
    check(command, "record a skirmish", play, None, "Skirmish battle at tick ",
          extra=["--net-record", str(replay), "--user-folder", str(user)],
          profile_home=root / "recorded", timeout=180)
    if not replay.is_file():
        sys.exit("the skirmish left no recording")
    body = photo_body()
    # Both watches share the folder that holds the recording, so each picture
    # is the one file that folder gained.
    seen = set()
    for size in ("640x480", "1920x1080"):
        lead = 50
        photo_steps = [None] * lead
        for frame, events in WATCH_LISTED:
            photo_steps[frame - 1] = events
        photo_steps.extend(body)
        free_steps = photo_steps[:lead] + [None] * len(body)
        photo_home = root / size / "photo"
        free_home = root / size / "free"
        report = run(command, f"recording {size}", photo_steps, photo_home, size,
                     "Recorded battle at tick ", "Photo mode opened", "Photo mode closed",
                     "Photo: Saved", user_folder=user, notes=[])
        rows = visits(report)
        if not rows or any(row["time"] == "frozen" for row in rows):
            sys.exit(f"recording {size} stopped a playing recording\n{story(rows)}")
        changed(rows, f"recording {size}", "zoom")
        pictures = list(user.glob("Screenshots/**/*.png"))
        fresh = [picture for picture in pictures if picture not in seen]
        if len(fresh) != 1:
            sys.exit(f"recording {size} left {fresh or pictures}")
        print(f"recording {size}: saved {fresh[0].name}")
        seen.update(pictures)
        run(command, f"recording {size} without photo mode", free_steps, free_home, size,
            "Recorded battle at tick ", user_folder=user, notes=[])
        same_trace(photo_home, free_home, f"recording {size}")


def main():
    command = sys.argv[1:]
    if not command:
        sys.exit("usage: check_native_photo.py GAME...")
    root = Path(tempfile.mkdtemp())
    try:
        for size in ("640x480", "1920x1080"):
            battle(command, root / size / "skirmish", size, fixed_start(), "skirmish",
                   "Skirmish battle at tick ")
            # Enter leaves the chapter briefing, which is in front of the battle.
            battle(command, root / size / "campaign", size, darien_steps() + [ENTER], "campaign",
                   "Ready for play.")
            clock(command, root / size / "clock", size, fixed_start(), "skirmish",
                  "Skirmish battle at tick ")
            labels(command, root / "labels" / size, size)
            depth_page(command, root / "depth" / size, size)
        shutter(command, root / "shutter")
        sticks(command, root / "sticks")
        recording(command, root / "recording")
        recording_jump(command, root / "jump")
    finally:
        shutil.rmtree(root, ignore_errors=True)


if __name__ == "__main__":
    main()
