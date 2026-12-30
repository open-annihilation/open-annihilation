#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Enter opens the battle console. Chat, meters, cheats and every typed name run.

Without a word: the line, chat, the frame rate and +atm. With one: --commands types every name,
--names names a selected unit, --radar and --poster read the two pictures those cheats change,
--profile plays on under the profile bars, --battle types each unit command, and --stats shows
and hides the performance statistics from Settings and with +stats, over a small battle and a
large one; `--stats --keep DIR` keeps its pictures.
"""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import shutil
import sys
import tempfile

from battle_steps import check, click, fixed_start, key, typed, without_seed
from check_native_display import Player
from check_native_overlay import ESCAPE as CLOSE_MENU, F1, GEAR, OK, SHORTCUT, SKIRMISH

# guis/console.gui: the dialog is 512 by 32. It is placed at x = 0 and
# y = picture height - 8 - that height.
CONSOLE_W = 512
CONSOLE_H = 32
CONSOLE_MARGIN = 8


def windowed(command):
    """The same run in a window, which is what receives typed text."""
    return [word for word in without_seed(command) if word != "--headless-check"]


def power_start():
    """Turn Power Codes on before Play. The box is centred at (564, 159)."""
    steps = fixed_start()
    steps.insert(3, click(564, 159))
    return steps


def picture_size(data):
    """Width and height of a binary PPM."""
    parts = data.split(b"\n", 3)
    if len(parts) < 4 or parts[0] != b"P6":
        raise SystemExit("snapshot is not a binary PPM")
    return tuple(int(word) for word in parts[1].split())


def region_bytes(data, x, y, width, height):
    """The RGB bytes of one rectangle."""
    parts = data.split(b"\n", 3)
    columns, rows = picture_size(data)
    if x < 0 or y < 0 or x + width > columns or y + height > rows:
        raise SystemExit(f"region {x},{y} {width}x{height} is outside {columns}x{rows}")
    body = parts[3]
    stride = columns * 3
    return b"".join(
        body[row * stride + x * 3:row * stride + (x + width) * 3] for row in range(y, y + height)
    )


def require_different(name, left, right):
    """The two pictures must not match in this rectangle."""
    if left == right:
        sys.exit(f"{name} did not change")


def require_same(name, left, right):
    """The two pictures must match in this rectangle."""
    if left != right:
        changed = sum(a != b for a, b in zip(left, right))
        sys.exit(f"{name} changed {changed} bytes")


def line_rect(report, height):
    """The console dialog rectangle from console.gui and the picture height."""
    y = height - CONSOLE_MARGIN - CONSOLE_H
    fact = f"Console line at 0,{y} size {CONSOLE_W}x{CONSOLE_H}"
    if fact not in report:
        sys.exit(f"missing {fact!r}\n{report}")
    return 0, y, CONSOLE_W, CONSOLE_H


def command_pool(report, name):
    """The mask and the printed pool of one submitted command."""
    found = re.search(
        rf"^Console command {re.escape(name)} mask (\d+) pool (\S+)/(\S+)$", report, re.M
    )
    if not found:
        sys.exit(f"missing the +{name} report\n{report}")
    return found[1], found[2], found[3]


def require_frame_rate(report):
    """The meter must publish a positive rate. A zero or missing rate fails."""
    if "-1.#J" in report:
        sys.exit(f"the frame-rate meter has no samples\n{report}")
    found = re.search(r"^Frame rate (\S+)$", report, re.M)
    if not found:
        sys.exit(f"missing the frame rate\n{report}")
    if float(found[1]) == 0 or found[1] in {"0.00", "0.0", "0"}:
        sys.exit(f"the frame rate is zero\n{report}")


def require_spent_atm(report, powered):
    """Mana is spent first. Power Codes refill it; without them the pool is not refilled."""
    _, spent, cap = command_pool(report, "contour")
    mask, level, filled = command_pool(report, "atm")
    spent_level = float(spent)
    level_now = float(level)
    if not spent_level < float(cap):
        sys.exit(f"mana was not spent before +atm ({spent}/{cap})\n{report}")
    if powered:
        if mask != "2" or level != filled:
            sys.exit(f"+atm with Power Codes was mask {mask} pool {level}/{filled}\n{report}")
    elif mask != "0" or level_now > spent_level or level == filled:
        sys.exit(f"+atm without Power Codes was mask {mask} pool {level}/{spent}\n{report}")


# Every option and cheat a player can type with Power Codes on, plus the three
# option names registered beside the developer commands, each with the words it takes.
COMMANDS = {
    "NoShake": "On", "Contour": "2 5", "ScrollSpeed": "10", "LeftClick": "On",
    "RightClick": "On", "Music": "Off", "MusicPlay": "1", "MusicStop": "", "Shading": "Off",
    "AntiAlias": "Off", "Shadow": "Off", "SwitchAlt": "On", "RCache": "8", "Selectable": "On",
    "Logo": "2", "Clock": "On", "NetStats": "On", "BigBrother": "On", "Kingdoms": "On",
    "Drop": "1", "ShootAll": "On", "GiveMana": "1 50", "ShareManaLimit": "500",
    "ShareManaPct": "50", "ShowRanges": "On", "Compression": "On", "BPS": "28800", "SFX": "Off",
    "Light": "Off", "LightRange": "10", "fsr": "On", "nameunit": "Old Tom",
    "WackyWater": "Freq 2", "WavyFog": "On", "RollingFog": "On", "FogColor": "10 20 30",
    "vidmode": "800 600", "showblood": "Off", "quit": "now", "sing": "1", "kenny": "On",
    "showsrs": "On", "dynamic": "On", "rendertarget": "30", "rendermin": "10", "mcache": "8",
    "fixcursor": "On", "page": "1", "p": "1", "ATM": "", "Radar": "", "LOS": "Off",
    "Mapping": "", "DoubleShot": "", "HalfShot": "", "NowISee": "", "MakePoster": "64 64",
    "ManaMe": "", "refx": "all", "reexp": "all", "resoundclass": "all", "View": "1",
}

ENTER = key(13, 40)
ESCAPE = key(27, 41)
BACKSPACE, DELETE = key(8, 42), key(127, 76)
HOME, END = key(0x4000004A, 74), key(0x4000004D, 77)
RIGHT, LEFT = key(0x4000004F, 79), key(0x40000050, 80)
MONARCH = click(256, 185)


def say(text):
    """Open the line, type one line of text and send it."""
    return [ENTER, typed(text), ENTER, None]


def spend_steps(start):
    """Build a tower, read the spent pool, then run +atm."""
    tower = click(224, 405)
    steps = start + [MONARCH, None, None]
    steps += [tower, MONARCH, click(160, 185)[:1], click(160, 185)]
    return steps + [None] * 100 + say("+contour") + say("+atm")


def run(command, name, steps, *facts, without=(), timeout=180, picture=True, **options):
    """One battle: its report and its last frame."""
    pictures = [] if picture else None
    report = check(
        command, name, steps, None, *facts, without=("not implemented", *without),
        snapshot=picture, pictures=pictures, timeout=timeout, **options,
    )
    return report, pictures[0] if picture else None


def together(*battles):
    """Run battles that do not depend on each other at once, and return them in order."""
    with ThreadPoolExecutor(max_workers=4) as pool:
        return [started.result() for started in [pool.submit(battle) for battle in battles]]


def changed_box(left, right):
    """The rectangle that holds every pixel that differs, and how many do."""
    size = picture_size(left)
    if size != picture_size(right):
        sys.exit(f"the pictures are {size} and {picture_size(right)}")
    a, b = (data.split(b"\n", 3)[3] for data in (left, right))
    spots = [
        (at // 3 % size[0], at // 3 // size[0])
        for at in range(0, len(a), 3) if a[at:at + 3] != b[at:at + 3]
    ]
    if not spots:
        return None, 0
    across, down = zip(*spots)
    return (min(across), min(down), max(across), max(down)), len(spots)


def seen_start():
    """A battle whose player has seen the map: sight is first taken up at its second tick.

    A window follows the wall clock, so its first pictures may come before that and are black.
    """
    return fixed_start() + [None] * 12


def require_dimmed(open_line, idle_line):
    """The open line dims the battle behind it to half, on the map and on the side panel."""
    for name, area in (("map", (150, 60, 200, 150)), ("panel", (520, 140, 110, 240))):
        light = [sum(region_bytes(data, *area)) for data in (open_line, idle_line)]
        if not 0.4 < light[0] / light[1] < 0.55:
            sys.exit(f"the open line leaves the {name} at {light[0] / light[1]:.2f} of its light")


def check_card(command):
    """The open line dims a battle the card draws, in a window and without one."""
    opened = seen_start() + [ENTER, typed("hello"), None]
    idle = seen_start() + [None] * 3
    card = [*command, "--renderer=full-3d", "--force-capable"]
    shown = windowed(card)
    drawn = "Card scene: 640x480, "
    pictures = together(
        lambda: run(shown, "console line on the card", opened, drawn),
        lambda: run(shown, "console idle on the card", idle, drawn),
        lambda: run(card, "console line on the card without a window", opened, drawn),
        lambda: run(card, "console idle on the card without a window", idle, drawn),
        lambda: run(card, "console closed on the card",
                    opened[:-1] + [ESCAPE, None], drawn, "Console line closed at tick "),
    )
    (_, open_shown), (_, idle_shown), (_, open_line), (_, idle_line), (_, closed) = pictures
    require_dimmed(open_shown, idle_shown)
    require_dimmed(open_line, idle_line)
    # The next picture is as light as before.
    area = (150, 60, 200, 150)
    light = [sum(region_bytes(data, *area)) for data in (closed, idle_line)]
    if not 0.95 < light[0] / light[1] < 1.05:
        sys.exit(f"the closed line leaves the map at {light[0] / light[1]:.2f} of its light")


def check_line(command):
    """The line, chat, the frame-rate meter, +atm and Escape, with and without a window."""
    start = fixed_start()
    # Text is one frame after Enter, so the window is already accepting it.
    seen = seen_start()
    opened = seen + [ENTER, typed("hello"), None]
    closed = seen + [ENTER, typed("hello"), ESCAPE]
    chat = seen + say("hello")
    rate = seen + say("+showframerate")
    shown = windowed(command)
    # Leave the first message row free for chat. The meter shares its idle picture.
    no_recording = {"open-annihilation.replays.record": "off"}
    (
        (opened_report, open_line), (_, idle_line), (closed_report, closed_line), (_, sent),
        (_, idle_sent), (rate_report, rated), _, _, _, _, _, (plain_rate, _), (refused, _),
        (filled, _),
    ) = together(
        lambda: run(shown, "console line", opened,
                    without=("Console line closed", "Chat Player:", "F2Menu")),
        lambda: run(shown, "console idle", seen + [None] * 3),
        lambda: run(shown, "console escape", closed, "Console line closed at tick ",
                    without=("F2Menu",)),
        lambda: run(shown, "console chat", chat, "Chat Player: hello", preferences=no_recording),
        lambda: run(shown, "console chat idle", seen + [None] * 4, preferences=no_recording),
        lambda: run(shown, "console frame rate", rate, "Frame rate meter on",
                    preferences=no_recording),
        # The same lines without a window: text is delivered directly. The desktop is 480 rows.
        lambda: run(command, "console line without a window", opened,
                    "Console line at 0,440 size 512x32",
                    without=("Console line closed", "F2Menu")),
        lambda: run(command, "console escape without a window", closed,
                    "Console line closed at tick ", without=("F2Menu",)),
        lambda: run(command, "console chat without a window", chat, "Chat Player: hello"),
        # Home and End reach the ends of the line, and the other keys edit inside it.
        lambda: run(command, "console home and end",
                    seen + [ENTER, typed("ell"), HOME, typed("h"), END, typed("o"), ENTER, None],
                    "Chat Player: hello"),
        lambda: run(shown, "console editing keys",
                    seen + [ENTER, typed("xhlo!"), HOME, DELETE, RIGHT, typed("e"), END, BACKSPACE,
                            LEFT, typed("l"), ENTER, None], "Chat Player: hello"),
        lambda: run(command, "console frame rate without a window", rate, "Frame rate meter on"),
        # Mana is read here, one tick per frame. A window follows the wall clock, so a fast
        # machine can sample the pool before the tower has spent any.
        lambda: run(command, "console +atm refused without a window", spend_steps(start),
                    timeout=240),
        lambda: run(command, "console +atm without a window", spend_steps(power_start()),
                    timeout=240),
    )
    width, height = picture_size(open_line)
    if (width, height) != picture_size(idle_line) or (width, height) != picture_size(closed_line):
        sys.exit(f"console pictures are not all {width}x{height}")
    left, top, box_w, box_h = line_rect(opened_report, height)
    line_rect(closed_report, height)
    band = lambda data: region_bytes(data, left, top, box_w, box_h)
    require_different("open console line", band(open_line), band(idle_line))
    require_same("Escape closed the console line", band(closed_line), band(idle_line))
    require_dimmed(open_line, idle_line)
    message = lambda data: region_bytes(data, 0, 20, 220, 18)
    require_different("chat hello", message(sent), message(idle_sent))
    require_frame_rate(rate_report)
    require_different("frame rate meter", meter(rated), meter(idle_sent))
    require_frame_rate(plain_rate)
    require_spent_atm(refused, False)
    require_spent_atm(filled, True)


def meter(data):
    """The band the frame-rate line is written in."""
    return region_bytes(data, 0, 0, picture_size(data)[0], 16)


def check_commands(command):
    """Every name, bare with nothing selected and with its words over a selected unit."""
    missing = []

    def relit(name, steps, *facts, wraps=1, **options):
        """LightRange and Logo each reclaim the whole picture cache."""
        notes = []
        result = run(command, name, steps, *facts, notes=notes, **options)
        if notes != ["*** Cache Wrap ***"] * wraps:
            missing.append(f"{name} expected {wraps} picture cache wraps, got {notes}")
        return result

    # Structures use the light range. Preview a Watch Tower beside the king.
    start = seen_start()
    preview = [MONARCH, None, None, click(224, 405), click(160, 185)[:1], None]
    (_, dark), (_, lit), (_, capped), (_, rates), (_, hidden), (_, plain) = together(
        lambda: relit("low light", start + say("+lightrange 0 0") + preview),
        lambda: relit("high light", start + say("+lightrange 18 29") + preview),
        lambda: relit("last shade row", start + say("+lightrange 18 13") + preview),
        lambda: run(command, "traffic on", start + say("+contour") + say("+bps")),
        lambda: run(command, "traffic off", start + say("+bps") + say("+bps 28800")),
        lambda: run(command, "no traffic", start + say("+contour") * 2),
    )
    tower = lambda data: region_bytes(data, 128, 98, 64, 112)
    traffic = lambda data: region_bytes(data, 3, picture_size(data)[1] - 95, 116, 55)
    if tower(dark) == tower(lit):
        missing.append("LightRange did not change the tower")
    # Both nine-pixel bars have two white edges across columns 3 through 67.
    bottom = picture_size(rates)[1]
    edges = [y for y in range(bottom - 95, bottom - 40)
             if min(region_bytes(rates, 3, y, 65, 1)) >= 248]
    if traffic(rates) == traffic(plain) or sum(y + 8 in edges for y in edges) < 2:
        missing.append(f"BPS did not draw the rates and both bars (edges at {edges})")
    if missing:
        sys.exit(", ".join(missing))
    require_same("LightRange capped at the last row", tower(lit), tower(capped))
    require_same("BPS twice", traffic(hidden), traffic(plain))

    bare = power_start()
    worded = power_start() + [MONARCH, None]
    for name, words in COMMANDS.items():
        bare += say(f"+{name}")
        worded += say(f"+{name} {words}".rstrip())
    facts = ("Cheat radar 1", "Cheat los 0", "Cheat mapping 0", "Cheat double 1", "Cheat half 1")
    (bare_report, _), (worded_report, _) = together(
        lambda: relit("console every bare command", bare + [None] * 40, *facts,
                      wraps=2, without=("Unit slot",), timeout=300, picture=False),
        lambda: relit("console every command with its words", worded + [None] * 40, *facts,
                      wraps=2, timeout=300, picture=False),
    )
    if missing:
        sys.exit(", ".join(missing))
    filled = re.search(r"^Unit slot 54 mana (\S+)/(\S+)$", worded_report, re.M)
    if not filled or filled[1] != filled[2] or float(filled[2]) <= 0:
        sys.exit(f"+maname did not fill the monarch's mana\n{worded_report}")
    for name, words in COMMANDS.items():
        for report, line in ((bare_report, name), (worded_report, f"{name} {words}".rstrip())):
            if f"Console command {line} " not in report:
                sys.exit(f"missing +{line}\n{report}")


def check_names(command):
    """A selected unit takes a name, gives it up again, and the battle plays on."""
    start = fixed_start() + [MONARCH, None]
    after = [None] * 40
    (_, named), (_, cleared), (_, plain) = together(
        lambda: run(command, "console named unit", start + say("+nameunit Old Tom") + after),
        lambda: run(command, "console unnamed unit",
                    start + say("+nameunit Old Tom") + say("+nameunit") + after[4:]),
        lambda: run(command, "console unit without a name", start + say("+contour") + after),
    )
    # The caption of the unit card, on the bottom bar: the type, then the given name.
    card = lambda data: region_bytes(data, 113, 444, 110, 13)
    require_different("the named unit's card", card(named), card(plain))
    require_different("the unnamed unit's card", card(cleared), card(named))


def unit_mark(report, name):
    """Where the radar marks a unit: 36 map pixels to one of its own, from its corner."""
    found = re.search(rf"^LIVE slot \d+ {name} #\d+ XYZ (\d+),(\d+),(\d+) ", report, re.M)
    if not found:
        sys.exit(f"missing {name}\n{report}")
    x, y, z = (int(part) >> 16 for part in found.groups())
    return 512 + x // 36, 15 + (z - y // 2) // 36


def check_radar(command):
    """+radar marks an enemy nobody can see, and leaves the panel and the map as they were."""
    start = power_start()
    after = [None] * 40
    (report, shown), (_, hidden), (_, plain) = together(
        lambda: run(command, "console radar", start + say("+radar") + say("+contour") + after,
                    "Cheat radar 1"),
        lambda: run(command, "console radar twice", start + say("+radar") + say("+radar") + after,
                    "Cheat radar 0"),
        lambda: run(command, "console radar idle",
                    start + say("+contour") + say("+contour") + after),
    )
    across, down = unit_mark(report, "TARNECRO")
    mark = lambda data: region_bytes(data, across - 3, down - 3, 7, 7)
    red = sum(
        body[at] > 128 and body[at + 1] < 96 and body[at + 2] < 96
        for body in [mark(shown)] for at in range(0, len(body), 3)
    )
    if red < 4:
        sys.exit(f"+radar shows {red} red pixels where the enemy stands, {across},{down}")
    if any(mark(plain)) or any(mark(hidden)):
        sys.exit("the enemy is marked on the radar without +radar")
    # The radar keeps its place, so nothing else on the side panel or the map moves.
    own = unit_mark(report, "ARAKING")
    require_same("the player's own part of the radar",
                 region_bytes(shown, own[0] - 12, own[1] - 9, 25, 19),
                 region_bytes(plain, own[0] - 12, own[1] - 9, 25, 19))
    require_same("the map under +radar", region_bytes(shown, 0, 60, 512, 372),
                 region_bytes(plain, 0, 60, 512, 372))
    require_same("the side panel under +radar", region_bytes(shown, 512, 111, 128, 320),
                 region_bytes(plain, 512, 111, 128, 320))


def read_poster(path):
    """Width, height and the rows of a 24-bit bitmap from the top, as RGB triples of five bits."""
    data = path.read_bytes()
    number = lambda at: int.from_bytes(data[at:at + 4], "little")
    if data[:2] != b"BM" or int.from_bytes(data[28:30], "little") != 24:
        sys.exit(f"{path.name} is not a 24-bit bitmap")
    first, width, height = number(10), number(18), number(22)
    stride = (width * 3 + 3) // 4 * 4
    rows = []
    for row in range(height - 1, -1, -1):
        line = data[first + row * stride:first + row * stride + width * 3]
        rows.append([(line[at + 2] >> 3, line[at + 1] >> 3, line[at] >> 3)
                     for at in range(0, len(line), 3)])
    return width, height, rows


def same_share(rows, others, across=0, down=0):
    """The share of the second picture's pixels that the first repeats at an offset."""
    same = sum(
        a == b
        for row, line in enumerate(others)
        for a, b in zip(rows[down + row][across:across + len(line)], line)
    )
    return same / (len(others) * len(others[0]))


def check_poster(command):
    """Two posters: one of the view and one of four views, beside the player's screenshots."""
    home = tempfile.mkdtemp()
    try:
        steps = power_start() + say("+nowisee") + say("+makeposter 512 432")
        report, screen = run(command, "console posters", steps + say("+makeposter 1024 864"),
                             profile_home=home)
        paths = [Path(line) for line in re.findall(r"^Poster (.+)$", report, re.M)]
        names = [path.name for path in paths]
        if names != ["BIGSHOT0001.bmp", "BIGSHOT0002.bmp"]:
            sys.exit(f"the posters are {names}\n{report}")
        for path in paths:
            if path.parts[-3:-1] != ("Screenshots", "default") or Path(home) not in path.parents:
                sys.exit(f"{path} is not in the player's screenshots folder")
        small, large = (read_poster(path) for path in paths)
    finally:
        shutil.rmtree(home, ignore_errors=True)
    if small[:2] != (512, 432) or large[:2] != (1024, 864):
        sys.exit(f"the posters are {small[:2]} and {large[:2]}")
    for width, height, rows in (small, large):
        black = sum(pixel == (0, 0, 0) for row in rows for pixel in row)
        if black > width * height // 20:
            sys.exit(f"{black} pixels of the {width}x{height} poster are black")
    # The first shows the view on screen. Only the units, water and message lines have moved on.
    view = region_bytes(screen, 0, 0, 512, 432)
    seen = [[tuple(part >> 3 for part in view[at:at + 3])
             for at in range(row * 1536, (row + 1) * 1536, 3)] for row in range(432)]
    share = same_share(seen, small[2])
    if share < 0.9:
        sys.exit(f"the poster repeats {share:.3f} of the view on screen")
    # The second holds the same ground, across the seams of its four views.
    probe = small[2][216]
    found = [
        (across, down)
        for down in range(864 - 432 + 1) for across in range(1024 - 512 + 1)
        if large[2][down + 216][across] == probe[0]
        and large[2][down + 216][across:across + 64] == probe[:64]
    ]
    share = max((same_share(large[2], small[2], *at) for at in found), default=0)
    if share < 0.9:
        sys.exit(f"the larger poster repeats {share:.3f} of the first")


def total_bar(data):
    """How many pixels the bar of the whole frame and its longest-frame marker cover.

    It is row 40 of the meters, ten pixels to a row from 32, in half-bright green, and ends at
    column 381. A pixel is a quarter of a millisecond. One quick frame can be shorter than that,
    so the marker, which keeps the longest of the last frames, is read with the bar.
    """
    row = region_bytes(data, 0, 438, 382, 1)
    return sum(
        not row[at] and row[at + 1] >> 3 == 0x80 >> 3 and not row[at + 2]
        for at in range(0, len(row), 3)
    )


def check_profile(command):
    """The bars grow with the work of a battle that builds and moves for 300 ticks under them."""
    shown = windowed(command)
    start = fixed_start()
    work = [MONARCH, None, None, click(224, 405), MONARCH, click(160, 185)[:1], click(160, 185)]
    work += [None] * 180 + [click(300, 260)] + [None] * 140
    lines = say("+showprofile") + say("+showframerate")
    # The line that is closed at each end reports the tick.
    (report, bars), (_, both), (_, idle) = together(
        lambda: run(command, "console profile", start + lines[:4] + work + [ENTER, ESCAPE, None],
                    "Profile meters on", "Construction slot 131 ARAAT",
                    "MOVE slot 54 Move_Ground target", "MOVE slot 54 final", timeout=300),
        lambda: run(shown, "console profile and frame rate", start + lines + [None] * 60,
                    "Profile meters on", "Frame rate meter on"),
        lambda: run(shown, "console profile idle", start + [None] * (len(lines) + 60)),
    )
    ticks = [int(tick) for tick in re.findall(r"^Console line closed at tick (\d+)", report, re.M)]
    if len(ticks) != 2 or ticks[1] - ticks[0] < 300:
        sys.exit(f"the battle under the bars ran between ticks {ticks}\n{report}")
    require_frame_rate(report)
    for name, picture in (("a building battle", bars), ("an idle battle", both)):
        if total_bar(picture) < 1:
            sys.exit(f"the bar of the whole frame is empty in {name}")
    if total_bar(idle):
        sys.exit("a battle without the meters shows a profile bar")
    require_different("frame rate with the profile bars", meter(both), meter(idle))


# Unit commands the battle attaches, in catalogue order, and the ones it leaves empty.
BATTLE_BODIES = (
    "UnitCommand", "TogglePause", "CreateSquad", "RetrieveSquad", "RetrieveSquadAdd",
    "SelfDestruct", "SelectUnits", "SelectUnitsAdd", "SelectAllUnits",
    "SelectAllUnitsSelectedType", "SelectUnitsOnScreen", "SelectUnitsOnScreenAdd",
    "SelectUnitsOnScreenSelectedType", "TrackUnit", "TrackUnitReverse", "MapBookmarkStore",
    "MapBookmarkRetrieve", "MoveToLastReport", "MoveToNextUnit", "ToggleDamageBars",
    "F2Menu", "DiplomacyMenu", "Briefing", "NetScorecard", "ClearChat", "IncreaseSpeed",
    "DecreaseSpeed", "FullScreenRadar", "UnitInfo",
)
BATTLE_EMPTY = (
    "SaveGame", "LoadGame", "Facing", "FacingQueue",
    "DebugToggleMovie",
)


def same_frame(*lines):
    """Submit several console lines before the next scripted frame.

    The headless clock only advances while speed is 10 and the match is not
    paused, so a change and its reverse have to share one frame.
    """
    events = []
    for line in lines:
        events += [*ENTER, {"kind": "text", "text": line}, *ENTER]
    return [events]


def check_battle(command):
    """Each battle body runs, and a unit command with none does nothing."""
    held = {"TogglePause", "F2Menu", "Briefing", "IncreaseSpeed", "DecreaseSpeed"}
    steps = fixed_start()
    for name in BATTLE_EMPTY:
        steps += say(f"+{name}")
    for name in BATTLE_BODIES:
        if name in held:
            continue
        steps += say(f"+{name}")
    steps += same_frame("+DecreaseSpeed", "+IncreaseSpeed")
    steps += same_frame("+TogglePause", "+TogglePause")
    steps += say("+Briefing") + [ESCAPE, None]
    steps += say("+F2Menu")
    report, _ = run(
        command, "console battle commands", steps + [None] * 40,
        "Game information closed", "F2Menu at ", "SelfDestruct for ", "Scorecard ", "Game speed ",
        timeout=300, picture=False,
    )
    for name in BATTLE_BODIES:
        if f"Console command {name} mask 16" not in report:
            sys.exit(f"+{name} did not run\n{report}")
    for name in BATTLE_EMPTY:
        if f"Console command {name} mask 0" not in report:
            sys.exit(f"+{name} was not empty\n{report}")


STATS_KEY = '"open-annihilation.kingdoms.frame-stats"'
DEVELOPER = "settings.nav.developer"
# A section in view at the top of the list, and turns of the wheel that reach the list's end.
SECTION = "settings.nav.graphics"
TO_THE_END = [{"kind": "wheel", "dx": 0, "dy": -1}] * 40
STATS_ROW = "settings.frame-stats"
# The panel's outline, and the light edge inside its top row, as 5 bits a channel show them. Its
# ground is far darker than half light, whatever lies under it, and its texts are lighter.
OUTLINE = (0, 0, 0)
LIGHT_EDGE = (156 >> 3, 148 >> 3, 128 >> 3)
HALF_LIGHT = 16
# The rows the game's own frame-rate meter and clock take at the top of the battlefield.
METER_ROWS = 25
# Frames that leave the panel on screen past its first whole second, at 60 a second.
SETTLE = [None] * 90
# The panel's ground keeps 24 parts in 256 of the battlefield's light.
GROUND_SHARE = 11


def stats_places(shown):
    """Every place the panel was reported at, and None where it was reported hidden, in order."""
    lines = re.findall(r"^Performance statistics (?:at (\d+),(\d+) size (\d+)x(\d+) scale (\d+), "
                       r"below (\d+) rows, detail left out (\d+)|hidden)$", shown.report, re.M)
    return [tuple(int(word) for word in line) if line[0] else None for line in lines]


def five_bits(shown, x, y):
    """One pixel of the snapshot at the battle's own depth."""
    at = 3 * (y * shown.size[0] + x)
    return tuple(part >> 3 for part in shown.pixels[at:at + 3])


def has_panel(shown, place):
    """Whether the picture has the panel's outline, light edge and texts at a place."""
    x, y, width, height, scale = place[:5]
    top = {five_bits(shown, at, y) for at in range(x, x + width)}
    edge = {five_bits(shown, at, y + scale) for at in range(x + scale, x + width - 2 * scale)}
    # Inside the edge the texts take some of the panel and the dark ground most of it.
    inside = [five_bits(shown, across, down)
              for down in range(y + 2 * scale, y + height - 2 * scale)
              for across in range(x + 2 * scale, x + width - 2 * scale)]
    lit = sum(min(pixel) >= HALF_LIGHT for pixel in inside)
    return top == {OUTLINE} and edge == {LIGHT_EDGE} and 200 < lit < len(inside) // 4


def require_panel(shown):
    """The panel is in the battlefield's top right quarter, clear of the HUD, and in the picture."""
    places = stats_places(shown)
    if not places or places[-1] is None:
        shown.fail(f"the performance statistics are not shown: {places}")
    x, y, width, height, scale, kept, _ = places[-1]
    area = (shown.size[0] - 128, shown.size[1] - 48)
    if not (x >= area[0] // 2 and x + width == area[0] - 4 * scale):
        shown.fail(f"columns {x} to {x + width} are not at the right of the {area} battlefield")
    if not (kept >= METER_ROWS and y == kept + 4 * scale and y + height <= area[1] // 2):
        shown.fail(f"rows {y} to {y + height} are not in the top half of the {area} battlefield")
    if not has_panel(shown, places[-1]):
        shown.fail("the picture does not have the panel at the reported place")
    print(f"{shown.name}: panel {width}x{height} at {x},{y}, scale {scale}, in {area[0]}x{area[1]}")
    return places[-1]


def require_no_panel(shown, place):
    """The panel is not at the place it had, and the report's last word is that it is hidden."""
    places = stats_places(shown)
    if places and places[-1] is not None or has_panel(shown, place):
        shown.fail(f"the performance statistics are still shown: {places}")


def ground_shows(shown, place, plain=None):
    """The battlefield is darkened under the panel, not hidden: its light is there, faintly.

    Of the ground's pixels, the darkest of the panel, a fair share must be lit. Beside the same
    battle without the panel, each must be the battlefield's own pixel with a tenth of its light.
    """
    x, y, width, height, scale = place[:5]
    spots = [3 * (down * shown.size[0] + across)
             for down in range(y + 2 * scale, y + height - 2 * scale)
             for across in range(x + 2 * scale, x + width - 2 * scale)]
    ground = [at for at in spots if max(shown.pixels[at:at + 3]) <= 255 // GROUND_SHARE + 8]
    lit = [at for at in ground if any(shown.pixels[at:at + 3])]
    print(f"{shown.name}: {len(lit)} of {len(ground)} ground pixels lit")
    if len(lit) < len(ground) // 4:
        shown.fail("the battlefield does not show through the performance statistics")
    if plain is None:
        return
    # Both pictures hold 5 bits a channel, so the share is right within one step of them.
    wrong = sum(
        any(abs((shown.pixels[at + part] >> 3) - (plain.pixels[at + part] // GROUND_SHARE >> 3)) > 1
            for part in range(3))
        for at in lit)
    if wrong > len(lit) // 50:
        shown.fail(f"{wrong} of {len(lit)} ground pixels are not the battlefield's, darkened")


def check_stats_on_card(game, folder, keep, battle):
    """The card's battlefield is darkened under the panel as Software's is, with a window or not."""
    card = ["--renderer=full-3d", "--force-capable"]
    seed = ["--headless-check", "--seed", "7"]
    # Each battle has a player of its own, so that they can run at once.
    battles = {
        "the card in a window": (1, card),
        "the card": (1, [*card, *seed]), "the card without the panel": (0, [*card, *seed]),
        "Software": (1, ["--renderer=software", *seed]),
        "Software without the panel": (0, ["--renderer=software", *seed]),
    }

    def played(name):
        asked, arguments = battles[name]
        player = Player(game, Path(folder) / name.replace(" ", "-"), keep, "statistics")
        return player.play(name, [*battle, *say(f"+stats {asked}"), *SETTLE], *arguments)

    shown = dict(zip(battles, together(*(lambda name=name: played(name) for name in battles))))
    for name in ("the card in a window", "the card"):
        if "Renderer: full-3d" not in shown[name].report:
            shown[name].fail("the card did not draw the battle")
        ground_shows(shown[name], require_panel(shown[name]),
                     shown.get(f"{name} without the panel"))
    plain = shown["Software without the panel"]
    ground_shows(shown["Software"], require_panel(shown["Software"]), plain)


def check_stats(command):
    """Settings shows and hides the statistics, a restart keeps them, and +stats toggles them."""
    keep = None
    if command[0] == "--keep":
        keep, command = Path(command[1]), command[2:]
        keep.mkdir(parents=True, exist_ok=True)
    battle = [*SKIRMISH, None]
    with tempfile.TemporaryDirectory() as folder:
        (Path(folder) / "settings").mkdir()
        player = Player(command[0], Path(folder) / "settings", keep, "statistics")
        # Where the dialog has its controls: the Developer page, below the sections in view at
        # this size, and its row's two halves.
        scroll = player.play("Settings", [GEAR]).press(SECTION)[:1] + TO_THE_END
        sections = player.play("the last sections", [GEAR, scroll])
        developer = [scroll, sections.press(DEVELOPER)]
        page = [*battle, F1, SHORTCUT, *developer]
        listed = player.play("Developer", page)
        if listed.values.get(STATS_ROW) != "Off":
            listed.fail(f"Show performance statistics is {listed.values.get(STATS_ROW)}, not Off")
        if stats_places(listed):
            listed.fail("the performance statistics are shown before they were turned on")
        accept = [listed.press(OK), CLOSE_MENU, *SETTLE]
        turned_on = player.play("turned on", [*page, listed.press(f"{STATS_ROW}.on"), *accept])
        place = require_panel(turned_on)
        if player.stored(STATS_KEY) != "1":
            turned_on.fail(f"OK stored {player.stored(STATS_KEY)}")
        # A new start shows them with nothing pressed, and the meter keeps its own line.
        require_panel(player.play("restarted", [*battle, *SETTLE]))
        metered = player.play("with the frame rate", [*battle, *say("+showframerate"), *SETTLE])
        if "Frame rate meter on" not in metered.report or require_panel(metered) != place:
            metered.fail("the frame-rate meter moved the performance statistics")
        turned_off = player.play("turned off", [
            *battle, *SETTLE, F1, SHORTCUT, *developer,
            listed.press(f"{STATS_ROW}.off"), *accept])
        require_no_panel(turned_off, place)
        if player.stored(STATS_KEY) != "0" or None not in stats_places(turned_off):
            turned_off.fail(f"Off stored {player.stored(STATS_KEY)}")
        # +stats turns them on and stores it, as Settings does; once more takes them away.
        typed_on = player.play("+stats", [*battle, *say("+stats"), *SETTLE])
        if "Console command stats mask " not in typed_on.report or require_panel(typed_on) != place:
            typed_on.fail("+stats put the performance statistics somewhere else")
        if player.stored(STATS_KEY) != "1":
            typed_on.fail(f"+stats stored {player.stored(STATS_KEY)}")
        typed_off = player.play("+stats again", [*battle, None, *say("+stats"), *SETTLE])
        require_no_panel(typed_off, place)
        if player.stored(STATS_KEY) != "0" or stats_places(typed_off)[-1:] != [None]:
            typed_off.fail(f"+stats again stored {player.stored(STATS_KEY)}")
        # A number shows them for this run alone.
        require_panel(player.play("+stats 1", [*battle, *say("+stats 1"), *SETTLE]))
        if player.stored(STATS_KEY) != "0":
            sys.exit(f"+stats 1 stored {player.stored(STATS_KEY)}")
        # Settings opens with what the run shows, and OK leaves both that and the stored choice.
        run_only = [*battle, *say("+stats 1"), F1, SHORTCUT, *developer]
        opened = player.play("Settings after +stats 1", run_only)
        if opened.values.get(STATS_ROW) != "On":
            opened.fail(f"Show performance statistics is {opened.values.get(STATS_ROW)}, not On")
        accepted = player.play("OK after +stats 1", [*run_only, *accept])
        if require_panel(accepted) != place or None in stats_places(accepted):
            accepted.fail("OK in Settings moved or hid the performance statistics")
        if player.stored(STATS_KEY) != "0":
            accepted.fail(f"OK stored +stats 1 as {player.stored(STATS_KEY)}")
        check_stats_on_card(command[0], folder, keep, battle)
        # A larger battle has room for the whole panel.
        large = player.play("a large battle", [*battle, *say("+stats 1"), *SETTLE],
                            "--resolution", "1600x1200")
        if large.size != (1600, 1200) or require_panel(large)[6] != 0:
            large.fail(f"the whole panel is not shown at {large.size}")


CHECKS = {
    "--card": check_card, "--stats": check_stats,
    "--commands": check_commands, "--names": check_names, "--radar": check_radar,
    "--poster": check_poster, "--profile": check_profile, "--battle": check_battle,
}


def main(words):
    """Runs the check the first word names, or the line itself."""
    if words[0] in CHECKS:
        CHECKS[words[0]](words[1:])
    else:
        check_line(words)


if __name__ == "__main__":
    main(sys.argv[1:])
