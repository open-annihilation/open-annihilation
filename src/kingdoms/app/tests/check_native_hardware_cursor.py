#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The pointer's cursor in a window, drawn by the game and by the system.

The attack cursor is animated, and a battle in a window follows the wall
clock, so no run can say beforehand which frame its last picture holds. With
OA_KINGDOMS_POINTER_CURSOR set to 1 the run names each cursor picture it
shows, and the picture of every frame is pinned here: the frame the run named
last must be the pinned picture of that frame.

With the hardware-cursor setting on, the system draws the cursor: the run
says `SDL cursor set` whenever the system's cursor changes and what the
system says of its pointer, and the game's picture holds no cursor. The main
menu and a battle are each run with the setting off and on, the pointer moves
after the cursor is set, and the setting is turned off and on again from the
Options page inside one battle. Settings turns the same option on from the main
menu, and leaves it off once the Options page has turned it off.
"""

import hashlib
import os
import re
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

os.environ["OA_KINGDOMS_POINTER_CURSOR"] = "1"
# Settings says where its controls are.
os.environ["OA_NOTE_LIBRARY"] = "1"

from battle_steps import check, click, key, without_seed
from check_native_overlay import GEAR, OK, Shown
from check_native_skirmish import fixed_start
from check_native_start import region_digest

KING = (256, 185)
GROUND = (320, 185)
ATTACK = key(97, 4)
WINDOW = (640, 480)
# Open ground beside the king, with the pointer at its centre. The king's own
# animation stays left of it.
AREA = (296, 161, 48, 48)
# The attack cursor over that ground, one picture for each frame of its
# animation, as the battle drew them before the cursors moved onto the
# shared cursor drawing. Its last frame repeats its fifth.
ATTACK_FRAMES = {
    0: "3116614cf56a54f2d351b81eeca72b3422eaa957d7f8cdf9ad70f4e95cfa1ee4",
    1: "8551cb8adf5c55569a68ac74c547fcfb70285e6b050c05f4e3c849bfe9f5cd79",
    2: "ae4d63966a4a1ba4574fb6e34acc199c1241dcec3b08c21a97836e0b3dcd312f",
    3: "672ee933a48ecd445133be3a584338ae218fc4b914f6e068ed3d8b70fa74b729",
    4: "88d7499d9f0ad7b3dc869c1fdc30e8f1cc6fc578290d64691347d84af696adf9",
    5: "3a1336564d535fecbd83ec3e68b02b780d868d5bbfa91d33cfb50976d7cef216",
    6: "cfc0372b544aebddf6d8fca2033e8ac4b0160fe36bf7d5be8795d928a4f5fedd",
    7: "eaeddeee2a0c8c34bde66c68ea4cf7752bd292425ba3ddbcdefeb35c89e5bf7d",
    8: "2f0978af9a9a19203fc1021ec7b70860a4853651cccf8a38627bfea6d5a68e29",
    9: "88d7499d9f0ad7b3dc869c1fdc30e8f1cc6fc578290d64691347d84af696adf9",
}


# The setting as the game's Options page stores it.
HARDWARE = {r"RendererOptions\UseHardwareCursor": 1}
SHOWN = "System pointer shown, a game cursor"
NEVER_SHOWN = "System pointer hidden, the default cursor"
HIDDEN_AGAIN = "System pointer hidden, a game cursor"
# Two places on the main menu with no control under them.
MENU_POINTS = ((24, 200), (24, 24))
# The battle menu's key, its Options button, the Visual tab, the
# hardware-cursor box, Ok on the question the box asks when it is turned on,
# and the page's OK. Escape then closes the battle menu. The page stands in the
# middle of the battlefield, left of and above its place over the main menu.
BATTLE_MENU = key(1073741882, 58)
VISUAL_PAGE = [BATTLE_MENU, None, click(60, 204), None, click(361, 101), None]
CURSOR_BOX = click(386, 244)
CONFIRM = click(437, 284)
PAGE_OK = click(436, 344)
ESCAPE = key(27, 41)
TURN_ON = VISUAL_PAGE + [CURSOR_BOX, None, CONFIRM, None, PAGE_OK, None, ESCAPE, None]
TURN_OFF = VISUAL_PAGE + [CURSOR_BOX, None, PAGE_OK, None, ESCAPE, None]


def attack_order(idle):
    """Select the king, take the attack order and rest the pointer on open ground."""
    return [click(*KING), None, None, ATTACK, click(*GROUND)[:1]] + [None] * idle


def attack_steps(idle):
    """Select the king, take the attack order and rest the pointer on open ground."""
    return fixed_start() + attack_order(idle)


def shown_last(report):
    """The cursor picture the run named last: its sequence and frame."""
    named = re.findall(r"^Cursor picture (\S+) frame (\d+)$", report, re.MULTILINE)
    if not named:
        sys.exit(f"The run named no cursor picture\n{report}")
    return named[-1][0].casefold(), int(named[-1][1])


def system_cursors(report):
    """Each change of the system's cursor the run wrote: the picture and whether it was made."""
    return re.findall(r"^SDL cursor set: picture (\d+), (made|kept)$", report, re.MULTILINE)


def made_once(report):
    """Every cursor picture is made into a system cursor once, and the same one comes back."""
    made = set()
    for picture, word in system_cursors(report):
        if (word == "made") == (picture in made):
            sys.exit(f"System cursor {picture} was {word} out of turn\n{report}")
        made.add(picture)
    if not made:
        sys.exit(f"The run set no system cursor\n{report}")
    return made


def attack_picture(window, idle, before=(), name="attack cursor", **options):
    """One battle in a window: the cursor named last and the digest of its area.

    `before` are steps taken in the battle before the attack order.
    """
    pictures = []
    report = check(window, name, fixed_start() + [None, *before] + attack_order(idle), None,
                   "UnitCommand Attack mode 3", snapshot=True, pictures=pictures, size=WINDOW,
                   **options)
    name, frame = shown_last(report)
    return name, frame, region_digest(pictures[0], WINDOW[0], *AREA), report


def drawn_attack_cursor(window):
    """The game draws the animated attack cursor, at a frame after its first."""
    seen = []
    for idle in (40, 47, 54, 61, 68, 75):
        name, frame, digest, report = attack_picture(
            window, idle, without=("SDL cursor set", "System pointer shown"))
        if NEVER_SHOWN not in report:
            sys.exit(f"The system pointer was not hidden with the setting off\n{report}")
        if name != "cursorattack":
            sys.exit(f"The battle showed {name}, not the attack cursor\n{report}")
        if frame not in ATTACK_FRAMES:
            sys.exit(f"The attack cursor has no pinned frame {frame}\n{report}")
        if digest != ATTACK_FRAMES[frame]:
            sys.exit(f"attack cursor frame {frame} is {digest}, expected {ATTACK_FRAMES[frame]}")
        seen.append(frame)
        if frame != 0:
            print("attack cursor frame", frame, digest)
            return
    sys.exit(f"Every run ended on the attack cursor's first frame: {seen}")


def system_attack_cursor(window):
    """With the setting on the system draws the attack cursor and the game draws none.

    Returns the digest of the cursor's area with no cursor in it.
    """
    bare = {}
    for idle in (40, 47, 54, 61, 68, 75):
        name, frame, digest, report = attack_picture(
            window, idle, name="system attack cursor", preferences=HARDWARE,
            without=("System pointer hidden",))
        if name != "cursorattack" or SHOWN not in report:
            sys.exit(f"The system pointer did not take the attack cursor\n{report}")
        # The resting cursor, the cursor over the king and the attack cursor's
        # frames up to the last one named.
        if len(made_once(report)) < 3 + (frame > 0):
            sys.exit(f"The system cursor did not follow the battle's cursor\n{report}")
        if digest in ATTACK_FRAMES.values():
            sys.exit(f"The game drew attack cursor frame {frame} under the system's\n{report}")
        bare[frame] = digest
        if len(set(bare.values())) != 1:
            sys.exit(f"The picture changed with the system cursor's frame: {bare}")
        if len(bare) > 1:
            print("system attack cursor frames", sorted(bare), digest)
            return digest
    sys.exit(f"Every run ended on the same attack cursor frame: {bare}")


def turned_on_in_battle(window, bare):
    """On, off and on again inside one battle: the system keeps the cursors it made."""
    name, frame, digest, report = attack_picture(
        window, 40, before=TURN_OFF + TURN_ON, name="setting off and on in a battle",
        preferences=HARDWARE, without=(NEVER_SHOWN,),
        ordered=("SDL cursor set", SHOWN, HIDDEN_AGAIN, "Options saved", SHOWN, "Options saved",
                 "SDL cursor set", "Cursor picture CursorAttack"))
    # The resting cursor the system showed before the setting went off is not
    # made a second time when it comes back.
    made_once(report)
    if name != "cursorattack" or digest != bare:
        sys.exit(f"The game drew a cursor with the setting turned on again: {digest}\n{report}")
    print("setting off and on in a battle: attack cursor frame", frame, "by the system")


def turned_off_in_battle(window):
    """Off, on and off again inside one battle: the game draws the cursor again."""
    name, frame, digest, report = attack_picture(
        window, 40, before=TURN_ON + TURN_OFF, name="setting on and off in a battle",
        ordered=(NEVER_SHOWN, "SDL cursor set", SHOWN, "Options saved", HIDDEN_AGAIN,
                 "Options saved", "Cursor picture CursorAttack"))
    made_once(report)
    if "SDL cursor set" in report[report.index(HIDDEN_AGAIN):] or report.count(SHOWN) != 1:
        sys.exit(f"The system cursor changed with the setting turned off\n{report}")
    if name != "cursorattack" or digest != ATTACK_FRAMES.get(frame):
        sys.exit(f"attack cursor frame {frame} is {digest} with the setting turned off\n{report}")
    print("setting on and off in a battle: attack cursor frame", frame, "by the game")


def menu_picture(window, start, end, *facts, **options):
    """The main menu after the pointer moved to `start` and then `end`: its pixel rows."""
    pictures = []
    move = [[{"kind": "pointer_move", "x": x, "y": y}] for x, y in (start, end)]
    check(window, "main menu", [None, move[0], None, move[1], None, None], None, *facts,
          snapshot=True, pictures=pictures, **options)
    rows = pictures[0].split(b"\n", 3)[3]
    width = 3 * WINDOW[0]
    return [rows[at:at + width] for at in range(0, len(rows), width)]


def menu_cursor(window):
    """The main menu: the game's cursor follows the pointer, or the system's does."""
    first, second = MENU_POINTS
    off = {"without": ("SDL cursor set", "System pointer shown")}
    on = {"preferences": HARDWARE, "without": ("System pointer hidden",),
          "ordered": ("SDL cursor set: picture ", SHOWN)}
    with ThreadPoolExecutor() as pool:
        drawn = pool.submit(menu_picture, window, first, second, NEVER_SHOWN, **off)
        system = [pool.submit(menu_picture, window, *points, **on)
                  for points in ((first, second), (second, first))]
        drawn = drawn.result()
        system = [run.result() for run in system]
    # The system's cursor is in no picture, wherever the pointer went.
    if system[0] != system[1]:
        sys.exit("The main menu's picture follows the pointer with the system cursor on")
    # The game's cursor is the one difference, and it is at the pointer.
    rows = [y for y in range(WINDOW[1]) if drawn[y] != system[0][y]]
    columns = [x for y in rows for x in range(WINDOW[0])
               if drawn[y][3 * x:3 * x + 3] != system[0][y][3 * x:3 * x + 3]]
    if not rows:
        sys.exit("The game drew no cursor on the main menu with the setting off")
    x, y = second
    if not (y <= min(rows) and max(rows) < y + 32 and x <= min(columns) and max(columns) < x + 32):
        sys.exit(f"The main menu's cursor is not at the pointer: rows {min(rows)}-{max(rows)}, "
                 f"columns {min(columns)}-{max(columns)}")
    print("main menu cursor at", second, "rows", min(rows), max(rows), "columns", min(columns),
          max(columns), hashlib.sha256(b"".join(system[0])).hexdigest())


def cursor_in_settings(window):
    """Settings and the game's own Options page set one option, from the main menu."""
    interface, row = "settings.nav.user-interface", "settings.hardware-cursor"
    away = [{"kind": "pointer_move", "x": MENU_POINTS[0][0], "y": MENU_POINTS[0][1]}]
    with tempfile.TemporaryDirectory() as folder:
        profile = Path(folder) / "preferences.conf"

        def run(name, steps, **options):
            pictures = []
            report = check(window, name, [None, *steps, None, away, None, None], None,
                           snapshot=True, pictures=pictures, preferences_file=profile, **options)
            return Shown(name, report, pictures[0])

        def stored(shown, value):
            text = profile.read_text(encoding="utf-8")
            kept = re.findall(r'^"RendererOptions\\+UseHardwareCursor" "(\d+)"$', text, re.M)
            if kept != [value] or '"open-annihilation.hardware-cursor"' in text:
                shown.fail(f"the profile does not hold {value} for this game alone\n{text}")

        opened = run("Settings", [GEAR])
        # The row is near the page's end, below its first screenful.
        page = [*opened.press(interface), {"kind": "pointer_move", "x": 392, "y": 240}]
        page += [{"kind": "wheel", "dx": 0, "dy": -1}] * 40
        rows = run("User Interface", [GEAR, None, page])
        if not 100 < rows.place(row)[1] < rows.place(OK)[1] - 20:
            rows.fail(f"the row is out of view at {rows.place(row)}")
        accept = opened.press(OK)
        turned_on = run("setting on in Settings",
                        [GEAR, None, page, None, rows.press(f"{row}.on"), None, accept],
                        ordered=(NEVER_SHOWN, "SDL cursor set", SHOWN))
        stored(turned_on, "1")
        run("start after Settings", [], without=("System pointer hidden",), ordered=(SHOWN,))
        # Settings opened after the Options page holds what that page saved.
        turned_off = run("Options page, then Settings",
                         [click(553, 434), None, click(425, 125), None, click(450, 268), None,
                          click(500, 368), None, GEAR, None, accept],
                         ordered=(SHOWN, HIDDEN_AGAIN, "Options saved", "OA screen oa_settings",
                                  "OA screen mainmenu1"))
        if SHOWN in turned_off.report[turned_off.report.index("Options saved"):]:
            turned_off.fail("Settings turned the system cursor on again")
        stored(turned_off, "0")
    print("Settings: the system cursor on, and off as the Options page left it")


if __name__ == "__main__":
    game = [word for word in without_seed(sys.argv[1:]) if word != "--headless-check"]
    with ThreadPoolExecutor() as pool:
        parts = [pool.submit(drawn_attack_cursor, game), pool.submit(menu_cursor, game),
                 pool.submit(turned_off_in_battle, game), pool.submit(cursor_in_settings, game)]
        bare = pool.submit(system_attack_cursor, game).result()
        parts.append(pool.submit(turned_on_in_battle, game, bare))
        for part in parts:
            part.result()
