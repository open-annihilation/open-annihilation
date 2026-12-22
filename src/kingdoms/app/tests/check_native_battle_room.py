#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Work every control of the battle room that Play the Machine opens.

Each run starts at the main menu, clicks Play the Machine and then clicks or
drags as a player does. The room's picture shows a change, and the match that
Play starts reports the colours, teams, map and unit limit the room chose. The
network room's two map dialogs are opened too: they draw the same map overview.
"""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import sys
import tempfile
import time

from battle_steps import check, click, ppm_pixel, without_seed
import kingdoms_lan as lan

PLAY_THE_MACHINE = click(121, 298)
PLAY = click(563, 432)
SIDE = (231, 70)
# Boxes of the room's panel: left, top, width, height.
COLOUR_CELL = (286, 62, 17, 17)
OPPONENT_COLOUR = (286, 84, 17, 17)
TEAM_CELL = (317, 61, 50, 20)
SIDE_CELL = (196, 61, 77, 20)
UNITS_CAPTION = (535, 193, 39, 20)
MAP_OVERVIEW = (67, 276, 110, 110)
# Map for a host and View Map for a guest, and the overview both dialogs have.
MAP_BUTTON = (136, 420)
# View Map's frame overlaps the overview's last row, so the box stops above it.
DIALOG_OVERVIEW = (378, 97, 128, 127)
# The network room lays the same dialogs out one row lower.
NETWORK_OVERVIEW = (378, 98, 128, 127)
BAR = 224
LEFT_ARROW, RIGHT_ARROW = click(421, BAR), click(566, BAR)
# The slider's thumb at 150 units, by the limit in Settings. None is the default, 1500.
THUMBS = {None: 443, 800: 453, 500: 465}
# The limit in Settings, which both games' rooms read.
UNIT_LIMIT = "open-annihilation.unit-limit"


def drag(start, *stops):
    """Press the slider's thumb, move it and let go."""
    press = [{"kind": "pointer_move", "x": start, "y": BAR}, {"kind": "button_down"}]
    return press + [{"kind": "pointer_move", "x": x, "y": BAR} for x in stops] + [{"kind": "button_up"}]


def box(picture, area):
    left, top, width, height = area
    return [ppm_pixel(picture, x, y) for y in range(top, top + height) for x in range(left, left + width)]


def require(condition, message):
    if not condition:
        sys.exit(message)


def room(command, name, *steps, **options):
    """The room's picture after the steps, from the main menu."""
    pictures = []
    check(command, name, [None, PLAY_THE_MACHINE, *steps, None], None, "Opened battlemenusingle.",
          snapshot=True, pictures=pictures, **options)
    return pictures[0]


def match(command, name, *steps, **options):
    """Colours and teams by seat, units a side and the report of the match Play starts."""
    report = check(command, name, [None, PLAY_THE_MACHINE, *steps, PLAY], None,
                   "Opened battlemenusingle.", "Skirmish battle at tick 1,", **options)
    seats = re.findall(r"^Player (\d+): .*, colour (\d+), team (\d+)", report, re.MULTILINE)
    units = re.search(r"^Unit pool: \d+ slots, (\d+) per seat", report, re.MULTILINE)
    require(seats and units, f"{name}: the match did not report its seats and unit pool\n{report}")
    return {int(seat): (int(colour), int(team)) for seat, colour, team in seats}, int(units[1]), report


def colours_and_teams(command, opened):
    first, _, _ = match(command, "untouched room")
    require(len(first) == 2, f"The room opened with seats {first}")
    # Both seats show a colour before any click. Removing the computer clears its
    # cell and frees the second colour for the player.
    remove = click(110, 92)
    emptied = room(command, "computer removed", remove)
    require(box(emptied, OPPONENT_COLOUR) != box(opened, OPPONENT_COLOUR),
            "The room opened without the computer's colour")
    second = room(command, "second colour", remove, click(294, 70))
    require(box(second, COLOUR_CELL) != box(opened, COLOUR_CELL),
            "The first two colours look the same")
    third = click(130, 115)
    for turns in range(1, 5):
        cells = [third] + [click(294, 70)] * turns + [click(294, 92)]
        seats, _, _ = match(command, f"colour cell {turns}", *cells)
        colours = [colour for colour, _ in seats.values()]
        require(len(colours) == 3 and len(set(colours)) == 3, f"Seats share a colour: {seats}")
        require(seats[0][0] != first[0][0], f"The colour cell kept colour {first[0][0]}")
    painted = room(command, "painted colour", click(294, 70))
    require(box(painted, COLOUR_CELL) != box(opened, COLOUR_CELL), "The colour cell did not repaint")

    seats, _, _ = match(command, "team cell", click(342, 70))
    require(seats[0][1] != first[0][1] and seats[1] == first[1], f"Teams {first} became {seats}")
    painted = room(command, "painted team", click(342, 70))
    require(box(painted, TEAM_CELL) != box(opened, TEAM_CELL), "The team cell did not repaint")


def pointer_over_sides(command, opened):
    """The window's own picture carries the pointer: it stays on the side cell."""
    # A window takes no seed without a match; no match starts here.
    window = [word for word in without_seed(command) if word != "--headless-check"]
    away = [{"kind": "pointer_move", "x": 20, "y": 460}]
    names = [box(opened, SIDE_CELL)]
    for turns in range(1, 4):
        turned = [click(*SIDE)] * turns
        here = room(window, f"side clicked {turns}", *turned)
        gone = room(window, f"pointer away after {turns}", *turned, away)
        # Without the pointer, the cell has a new side name after every click.
        name = box(gone, SIDE_CELL)
        require(name not in names, f"Click {turns} did not turn the side")
        names.append(name)
        moved = [(x, y) for y in range(440) for x in range(640)
                 if ppm_pixel(here, x, y) != ppm_pixel(gone, x, y)]
        require(moved, f"No pointer in the picture after click {turns}")
        left, top = min(x for x, _ in moved), min(y for _, y in moved)
        right, bottom = max(x for x, _ in moved), max(y for _, y in moved)
        print(f"pointer after side click {turns}: {left},{top} to {right},{bottom}")
        require(left <= SIDE[0] <= right and top <= SIDE[1] <= bottom and
                right - left < 40 and bottom - top < 40,
                f"The pointer left {SIDE} after side click {turns}: {left},{top} to {right},{bottom}")
    # A press that names no place lands where the game holds the pointer.
    in_place = [{"kind": "button_down"}, {"kind": "button_up"}]
    again = room(command, "side clicked in place", click(*SIDE), in_place, in_place)
    require(box(again, SIDE_CELL) == names[3], "A press in place missed the side cell")


def unit_limit(command):
    """Both ends by the thumb, single units by the arrows, and the match plays each."""
    low, high = drag(THUMBS[None], 430, 415), drag(THUMBS[None], 500, 571)
    # Settings holds no limit in the first runs, so the slider ends at 1500.
    cases = {
        "default": ([], 150, None),
        "thumb to the left end": ([low], 20, None),
        "left arrow at the end": ([low, LEFT_ARROW], 20, None),
        "right arrow from the left end": ([low, RIGHT_ARROW], 21, None),
        "thumb to the right end": ([high], 1500, None),
        "right arrow at the end": ([high, RIGHT_ARROW], 1500, None),
        "arrows there and back": ([RIGHT_ARROW, LEFT_ARROW], 150, None),
        "left arrow from the right end": ([high, LEFT_ARROW], 1499, None),
        "right end at 800 in Settings": ([drag(THUMBS[800], 500, 571)], 800, 800),
        "right end at 500 in Settings": ([drag(THUMBS[500], 500, 571)], 500, 500),
    }
    captions = {}
    for name, (steps, limit, setting) in cases.items():
        stored = {"preferences": {UNIT_LIMIT: setting}} if setting else {}
        _, units, report = match(command, name, *steps, **stored)
        require(units == limit, f"{name}: the match allows {units} units, not {limit}\n{report}")
        shown = box(room(command, f"{name} caption", *steps, **stored), UNITS_CAPTION)
        require(captions.setdefault(limit, shown) == shown, f"{name}: {limit} is drawn two ways")
    require(len({tuple(shown) for shown in captions.values()}) == len(captions),
            "Two unit limits have the same caption")


def map_overviews(command, opened):
    second = click(263, 305)
    chosen = room(command, "second map", second)
    require(len(set(box(opened, MAP_OVERVIEW))) > 16, "The room opened without a map overview")
    require(len(set(box(chosen, MAP_OVERVIEW))) > 16, "The second map has no overview")
    require(box(chosen, MAP_OVERVIEW) != box(opened, MAP_OVERVIEW), "The overview kept the first map")
    _, _, report = match(command, "play the second map", second)
    require("Terrain: Adamantine Gate, " in report, f"The match is not on the second map\n{report}")


def network_overviews(command):
    """A host and a guest in one room: Choose Map and View Map draw the same overview."""
    offline = []
    check(command, "room map dialog", [None, None], None, "Opened choosemap.", menu="choosemap",
          snapshot=True, pictures=offline)
    expected = box(offline[0], DIALOG_OVERVIEW)
    require(len(set(expected)) > 16, "The room's map dialog has no overview")

    host_address, guest_address = lan.addresses()
    hosting = {**lan.DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": host_address}
    joining = {**lan.DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": guest_address,
               "OA_KINGDOMS_JOIN_ADDRESS": host_address}
    # One player presses the room's map button in place of Play. The other presses
    # Play, which holds the room open, and is stopped once the picture is taken.
    for looker, dialog in (("host", "choosemap"), ("guest", "viewmap")):
        with tempfile.TemporaryDirectory(prefix="oa-kingdoms-battle-room-") as scratch:
            root = Path(scratch)
            running = {}
            try:
                for name, buttons, address in (("host", lan.HOST_BUTTONS, hosting),
                                               ("guest", lan.JOIN_BUTTONS, joining)):
                    arguments = ["--match-ticks", "30"]
                    if name == looker:
                        buttons = buttons[:-1] + [MAP_BUTTON]
                        arguments += ["--snapshot", str(root / "dialog.ppm")]
                    running[name] = lan.start(command, root / name, name, buttons, arguments, address)
                    process, _, report = running["host"]
                    deadline = time.monotonic() + 120
                    while "Kingdoms host listening" not in report.read_text(errors="replace"):
                        require(process.poll() is None and time.monotonic() < deadline,
                                f"The host did not listen\n{report.read_text(errors='replace')}")
                        time.sleep(0.05)
                process, _, report = running[looker]
                status = process.wait(timeout=120)
                text = report.read_text(errors="replace")
                # Status 2: the run offered a match and the room played none.
                require(status == 2 and f"Multiplayer screen {dialog}" in text,
                        f"The {looker} exited {status} without {dialog}\n{text}")
                drawn = box((root / "dialog.ppm").read_bytes(), NETWORK_OVERVIEW)
                require(drawn == expected, f"The {looker}'s {dialog} draws a different overview")
                print(f"network {looker} {dialog}: {len(set(drawn))} colours, the room's overview")
            finally:
                for process, log, _ in running.values():
                    if process.poll() is None:
                        process.kill()
                    process.wait()
                    log.close()


def main(command):
    opened = room(command, "opened room")
    # Every run has a home folder of its own, so the parts go side by side.
    with ThreadPoolExecutor() as parts:
        running = [parts.submit(colours_and_teams, command, opened),
                   parts.submit(pointer_over_sides, command, opened),
                   parts.submit(unit_limit, command),
                   parts.submit(map_overviews, command, opened),
                   parts.submit(network_overviews, command)]
        for part in running:
            part.result()


if __name__ == "__main__":
    main(sys.argv[1:])
