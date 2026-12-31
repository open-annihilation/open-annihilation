#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Place buildings with Shift held, let it go, and see the build buttons fade meanwhile.

Part sides plays the unmodified game as each of the five sides: the monarch's building shows
under the pointer, is ordered with a click, and stands while the battle goes on.
"""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import sys

from battle_steps import check, click, key, secondary, without_seed

SHIFT_DOWN, SHIFT_UP = ([event] for event in key(1073742049, 225))
ESCAPE = key(27, 41)
PAUSE = key(1073741896, 72)
ATTACK = key(97, 4)
# QUEUE of the pad's screen, a grip that Steam Input reports as F13.
QUEUE_DOWN, QUEUE_UP = ([event] for event in key(1073741928, 104))
PAD_UP, PAD_START = ([{"kind": kind, "button": name} for kind in ("pad_down", "pad_up")]
                     for name in ("up", "start"))
KING = (256, 185)
TOWER_BUTTON = (224, 405)
SITES = (160, 185), (96, 185)
GROUND = (320, 185)
ENDED = "Shift let go ended the order at tick "
# The bottom of the battlefield, where the king's row of portraits lies.
ROW = (0, 380, 512, 54)
# Each side's monarch, the building it places, the building's button and its order.
MONARCHS = {
    "Aramon": ("ARAKING", "ARAAT", 224, "MobileBuild"),
    "Taros": ("TARNECRO", "TARCAGE", 224, "MobileBuild"),
    "Veruna": ("VERMAGE", "VERAT", 224, "MobileBuild"),
    "Zhon": ("ZONHUNT", "zonfire", 32, "VTOL_MobileBuild"),
    "Creon": ("CRESAGE", "CRESMIT", 288, "MobileBuild"),
}
SIDE_SITE = (150, 150)
# The site and the ground around it, in the battle's picture.
SITE_AREA = (110, 90, 90, 90)
HOVER_TICKS, BUILD_TICKS = 45, 1800


def king_selected():
    """Fixed starts, chosen before Play, and the king selected."""
    return [None, click(121, 298), click(564, 137), click(563, 432), None, click(*KING), None, None]


def orders(report, name):
    return [line for line in report.splitlines() if line.startswith("ORDER ") and f" {name} " in line]


def shift(command):
    """Shift keeps the tower armed from site to site, and letting it go puts it away."""
    placing = king_selected() + [SHIFT_DOWN, click(*TOWER_BUTTON), click(*SITES[0]), None,
                                 click(*SITES[1]), None]
    report = check(command, "Shift let go", placing + [SHIFT_UP, None, click(*GROUND), None], None,
                   ENDED, "MOVE slot 54 Move_Ground target")
    if len(orders(report.split(ENDED)[0], "MobileBuild")) != 2 or orders(
            report.split(ENDED)[1], "MobileBuild"):
        sys.exit(f"Shift did not place two towers and stop there\n{report}")
    # The key's release, not its state at the press, ends the placing.
    check(command, "Shift held", placing + [None] * 20, None, without=(ENDED,))
    # A tower armed without Shift waits for its site whatever Shift does before.
    report = check(command, "armed after Shift", king_selected() + [
        SHIFT_DOWN, click(*TOWER_BUTTON), SHIFT_UP, None, click(*SITES[0]), None], None,
                   without=(ENDED,))
    if len(orders(report, "MobileBuild")) != 1:
        sys.exit(f"The tower did not wait for its site\n{report}")


def shift_in_menu(command):
    """Shift let go while the battle menu has the keyboard ends the placing once it closes."""
    report = check(command, "Shift let go in the menu", king_selected() + [
        SHIFT_DOWN, click(*TOWER_BUTTON), click(*SITES[0]), None, PAD_START, None, SHIFT_UP, None,
        ESCAPE, None, None, click(*GROUND), None], None, ENDED, "MOVE slot 54 Move_Ground target")
    if report.index(ENDED) < report.index("F2Menu closed at tick"):
        sys.exit(f"The menu did not keep the placing while it was open\n{report}")


def attack(command):
    """Shift keeps an order of a key armed the same way."""
    check(command, "attack with Shift", king_selected() + [
        ATTACK, SHIFT_DOWN, click(*GROUND), None, SHIFT_UP, None], None,
          "UnitCommand Attack mode 3", ENDED)


def overlay_queue(command):
    """QUEUE of the pad's screen gives Shift for one press, and the placing goes on after it."""
    report = check(command, "QUEUE let go", king_selected() + [
        PAD_UP, click(*TOWER_BUTTON), QUEUE_DOWN, click(*SITES[0]), None, QUEUE_UP, None, None,
        click(*SITES[1]), None], None, "OA screen oa_pad_hud", without=(ENDED,))
    if len(orders(report, "MobileBuild")) != 2:
        sys.exit(f"The placing did not go on after QUEUE\n{report}")


def row(command, name, steps, *facts, extra=()):
    """The samples of the build row in the battle's picture, five bits a channel."""
    pictures = []
    check(command, name, steps, None, *facts, snapshot=True, pictures=pictures, extra=extra,
          timeout=180)
    x, y, width, height = ROW
    body = pictures[0].split(b"\n", 3)[3]
    return [bytes(value >> 3 for value in body[(at * 640 + x) * 3:(at * 640 + x + width) * 3])
            for at in range(y, y + height)]


def fades(command, renderer, window=False):
    """While a site is chosen each button and the ground under it show in equal parts."""
    extra = (f"--renderer={renderer}",)
    if window:
        # The window lays the panels over the card's picture itself.
        command = [word for word in without_seed(command) if word != "--headless-check"]
        extra += ("--force-capable",)
        renderer += " in a window"
    king = king_selected()
    away = [{"kind": "pointer_move", "x": 300, "y": 60}]
    # Paused after the same frames, the ground is the same in every picture.
    solid = king + [PAUSE, away, None, None]
    placing = king + [PAUSE, click(*TOWER_BUTTON), away, None]
    bare = king + [PAUSE, secondary(300, 60), away, None]
    pictures = {
        "solid": row(command, f"{renderer}, solid row", solid, extra=extra),
        "faded": row(command, f"{renderer}, faded row", placing, "Place ARAAT", extra=extra),
        "bare": row(command, f"{renderer}, bare ground", bare, "Selected local units: 0.", extra=extra),
        "cancelled": row(command, f"{renderer}, cancelled",
                         king + [PAUSE, click(*TOWER_BUTTON), secondary(300, 60), away, None],
                         "Placement cancelled.", extra=extra),
    }
    half = [bytes((a + b) // 2 for a, b in zip(top, under))
            for top, under in zip(pictures["solid"], pictures["bare"])]
    if pictures["solid"] == pictures["bare"]:
        sys.exit(f"{renderer}: the king's row of buttons is not in the picture")
    # A channel's lowest bit falls away before the two are added.
    far = max(abs(a - b) for shown, want in zip(pictures["faded"], half) for a, b in zip(shown, want))
    if far > 1:
        sys.exit(f"{renderer}: the row is up to {far} of 31 levels from half its strength")
    if pictures["cancelled"] != pictures["solid"]:
        sys.exit(f"{renderer}: the row did not come back when the placing was cancelled")


def area(picture, box):
    x, y, width, height = box
    body = picture.split(b"\n", 3)[3]
    return b"".join(body[(at * 640 + x) * 3:(at * 640 + x + width) * 3] for at in range(y, y + height))


def side(command, name):
    """One side's monarch places a building, which stands while the battle plays on."""
    monarch, building, button, order = MONARCHS[name]
    opening = [{"frame": 10, "events": click(*KING)}]
    armed = [*opening, {"frame": 20, "events": click(button, TOWER_BUTTON[1])}]
    hover = [{"kind": "pointer_move", "x": SIDE_SITE[0], "y": SIDE_SITE[1]}]

    def play(what, ticks, steps, *facts, pictures=None):
        return check([*command, "--terrain", "Abnar's Terrace", "--resolution", "640x480",
                      "--match-ticks", str(ticks)], f"{name}, {what}", [None], None,
                     "Selected local units: 1.", f"Ticks run: {ticks} of {ticks}.", *facts,
                     display={"sides": {"player": name, "computer": "Aramon"}, "steps": steps,
                              "random_start_locations": False},
                     snapshot=True, pictures=pictures, timeout=300)

    seen = []
    play("nothing to place", HOVER_TICKS, [*opening, {"frame": 40, "events": hover}], pictures=seen)
    play("the building under the pointer", HOVER_TICKS, [*armed, {"frame": 40, "events": hover}],
         f"Place {building} from slot ", pictures=seen)
    if area(seen[0], SITE_AREA) == area(seen[1], SITE_AREA):
        sys.exit(f"{name}: {building} does not show under the pointer")
    report = play("the building ordered", BUILD_TICKS, [*armed, {"frame": 40, "events": click(*SIDE_SITE)}],
                  f"Place {building} from slot ")
    if len(orders(report, order)) != 1:
        sys.exit(f"{name}: {building} was not ordered once\n{report}")
    # The first seat's slots are 1 to 150.
    own = {unit for slot, unit in re.findall(r"^FINAL slot (\d+) (\S+) .* health [1-9]\d*$", report, re.M)
           if int(slot) <= 150}
    for unit in (monarch, building):
        if unit not in own:
            sys.exit(f"{name}: no {unit} stands at the end\n{report}")
    print(f"{name}: {building} placed, and the battle played on to tick {BUILD_TICKS}")


def sides():
    """The sides the installation has: Creon comes with the Iron Plague."""
    installed = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    plague = any(path.name.lower() == "ipdata.hpi" for path in installed.iterdir())
    return [name for name in MONARCHS if plague or name != "Creon"]


def main():
    part, command = sys.argv[1], sys.argv[2:]
    jobs = {
        "--shift": [shift, shift_in_menu, attack, overlay_queue],
        "--fade": [lambda game: fades(game, "software"), lambda game: fades(game, "full-3d"),
                   lambda game: fades(game, "full-3d", window=True)],
        "--sides": [lambda game, name=name: side(game, name) for name in sides()],
    }[part]
    with ThreadPoolExecutor(max_workers=4) as pool:
        for done in [pool.submit(job, command) for job in jobs]:
            done.result()


if __name__ == "__main__":
    main()
