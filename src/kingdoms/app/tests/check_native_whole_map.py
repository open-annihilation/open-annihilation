#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Zoom a running battle from its closest view out to the whole map and back.

The picture of a whole map is wider or taller than the map, so ground, sounds,
shroud and units are asked for where no map is. Each run plays with sound, on
SDL's dummy device, because the sounds of the map are looked for in the view.
The map is revealed, so black in the picture of the whole map is what lies beside it.

    check_native_whole_map.py RENDERER [--maps NAME,NAME] GAME ARGUMENT...
"""

from concurrent.futures import ThreadPoolExecutor
from contextlib import closing
import os
from pathlib import Path
import re
import sys
import tempfile

from battle_steps import check, click, key, scrolled
from check_native_fark import Player, automation, connect

NOTCH = 1.15
CLOSEST = 4
HOME = 74
PAGE_DOWN = 78
GARDENS = "The Gardens of Atys"
# Cell dimensions of the smallest and largest skirmish maps on each kingdom's ground.
MAPS = {
    "Troubled Waters": (160, 128),
    "Castle": (544, 544),
    "Greenwater": (160, 128),
    "Syphon Channels": (512, 512),
    "Drialia's Cliffs": (192, 128),
    "Three Jewels": (640, 640),
    "Cursed Temple": (192, 192),
    "Ulasem Arena": (640, 640),
    GARDENS: (322, 328),
    "The Drafis Bridge": (322, 328),
    "Crusader's Keep": (450, 392),
}
# The side panel's width and the bar's height beside the playfield.
PANEL = (128, 48)
SIZES = ((640, 480), (1920, 1080))
# The setup screen's switches for sight and for a revealed map.
SIGHT = click(564, 71)
REVEALED = click(564, 93)


def map_choices(native, names):
    """Read the setup list once and return the input to select each map from any row."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        game = automation.Game(Path(native).resolve(), os.environ["OA_KINGDOMS_GAME_DIR"], home,
                               ["--game", "kingdoms", "--user-folder", str(home / "player")], keeps_data=False)
        try:
            with closing(connect(game)) as client:
                player = Player(client, game)
                player.reach("mainmenu1")
                player.press("PlayComputer")
                player.reach("battlemenusingle")
                # The room opens on a named map. Count and replay from the first row.
                player.key(HOME)
                rows = {}
                while True:
                    count = len(rows)
                    # Page Down keeps some rows in view on the first and last pages.
                    for control in client.ask("controls")["controls"]:
                        if control["name"] == "MapNameTemplate":
                            rows.setdefault(control["text"], len(rows))
                    missing = set(names).difference(rows)
                    if not missing:
                        break
                    if len(rows) == count:
                        sys.exit(f"Maps missing from skirmish setup: {sorted(missing)}")
                    player.key(PAGE_DOWN)
                client.ask("quit")
                game.wait_end()
        finally:
            game.stop()
    first = key(1073741898, HOME)
    return {name: first + (scrolled(425, 330, -rows[name]) if rows[name] else []) for name in names}


def playable(cells):
    """The map pixels a view can show, across and down."""
    return cells[0] * 16 - 32, cells[1] * 16 - 128


def whole_zoom(cells, field):
    """The scale at which the whole playable map fits the playfield."""
    across, down = playable(cells)
    return min(1, field[0] / across, field[1] / down)


def require_margins(case, data, width, field, cells):
    """The ground fills the middle of the playfield to the map's edges, and black lies beside it."""
    pixels = data.split(b"\n", 3)[3]
    rows = [pixels[3 * y * width:3 * (y * width + field[0])] for y in range(field[1])]
    lit = [[any(row[x:x + 3]) for x in range(0, len(row), 3)] for row in rows]
    # Ground lights most of a line. The glow of a light or a unit at the edge may reach a little past it.
    lit = [[line.count(True) * 8 > len(line) for line in lines] for lines in (zip(*lit), lit)]
    for axis, shown in enumerate(lit):
        ground = min(field[axis], playable(cells)[axis] * whole_zoom(cells, field))
        first = (field[axis] - ground) / 2
        found = shown.index(True), len(shown) - shown[::-1].index(True)
        # The black before the map is a whole number of map pixels, and each edge is rounded.
        if abs(found[0] - first) > 2 or abs(found[1] - first - ground) > 2:
            sys.exit(f"{case}: axis {axis} shows ground at {found}, not {first} to {first + ground}")


def turn(notches, at):
    """Turns the wheel over a point, a notch in each event."""
    step = 1 if notches > 0 else -1
    return [{"kind": "pointer_move", "x": at[0], "y": at[1]}] + [
        {"kind": "wheel", "x": at[0], "y": at[1], "dx": 0, "dy": step}] * abs(notches)


def zoomed(run, renderer, name, choose, size):
    """One battle: in to the closest view, out to the whole map, clicks on and beside it, and back."""
    cells = MAPS[name]
    field = size[0] - PANEL[0], size[1] - PANEL[1]
    at = field[0] // 2, field[1] // 2
    settle = [None] * 130
    steps = [None, click(121, 298), None, choose, SIGHT, REVEALED,
             click(563, 432), None,
             turn(12, at), *settle, turn(-60, at), *settle]
    # The corners of the playfield lie beside the map, or on its edge.
    for point in ((2, 2), (field[0] - 3, field[1] - 3), at):
        steps += [click(*point), None, None]
    pictures = []
    whole = [*steps, *[None] * 40]
    case = f"{renderer} {name} {size[0]}x{size[1]}"
    extra = ["--resolution", f"{size[0]}x{size[1]}"]
    preferences = {"open-annihilation.max-zoom-out": "whole-map"}
    check(run, case, whole, None, snapshot=True, pictures=pictures, preferences=preferences, extra=extra, size=size,
          timeout=300)
    report = check(run, case + " and back", [*whole, turn(60, at), *settle, turn(-9, at), *settle], None,
                   preferences=preferences, extra=extra, size=size, timeout=300)
    if f"Terrain: {name},".lower() not in report.lower():
        sys.exit(f"{case}: another map was played: {re.findall('Terrain: .*', report)}")
    shown = [(int(x), int(y), float(zoom)) for x, y, zoom in
             re.findall(r"^Camera view (-?\d+),(-?\d+) zoom ([\d.]+) at tick", report, re.M)]
    scales = [zoom for _, _, zoom in shown]
    least = whole_zoom(cells, field)
    print(f"{case}: {shown}")
    if not scales or max(scales) != CLOSEST or abs(min(scales) - least) > 0.001:
        sys.exit(f"{case}: the view went from {scales}, not from {CLOSEST} to {least}")
    if any(x < 0 or y < 0 for x, y, _ in shown):
        sys.exit(f"{case}: the view left the map: {shown}")
    require_margins(case, pictures[0], size[0], field, cells)


def gardens(run, choose):
    """The monarchs of all six seats remain in view in the outer gardens, even tilted."""
    name = GARDENS
    cells = MAPS[name]
    seats = 6
    down, up = key(1073742050, 226)
    middle = (256, 216)
    steps = [None, click(121, 298), None, *[click(86, 72 + seat * 22) for seat in range(2, seats)],
             choose, SIGHT, REVEALED, click(563, 432), None,
             [{"kind": "pointer_move", "x": 256, "y": 216}], [down], [{"kind": "button_down"}],
             [{"kind": "pointer_move", "x": 256, "y": 176}], [{"kind": "button_up"}], [up], None,
             turn(-40, middle), *[None] * 130]
    # The terrain report capitalises "Of" while the setup list shows "of".
    report = check(run, name, steps, None, "Terrain: The Gardens Of Atys,", "Camera yaw 0 pitch -10 ",
                   snapshot=True, preferences={"open-annihilation.max-zoom-out": "whole-map"}, timeout=300)
    pictures = re.findall(r"^Turned view: .* at zoom ([\d.]+), .* triangles, (\d+) models,", report, re.M)
    if not pictures or abs(float(pictures[-1][0]) - whole_zoom(cells, (512, 432))) > 0.001:
        sys.exit(f"{name}: the tilted view did not show the whole map: {pictures}")
    if int(pictures[-1][1]) < seats:
        sys.exit(f"{name}: only {pictures[-1][1]} models for {seats} monarchs")
    print(f"{name}: {pictures[-1][1]} models at zoom {pictures[-1][0]}")


def main(renderer, *command):
    """Plays each map at each size, several at once."""
    names = ["Troubled Waters", "Three Jewels"]
    if command[0] == "--maps":
        names = list(MAPS) if command[1] == "all" else command[1].split(",")
        command = command[2:]
    installed = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    if not any(p.name.lower() == "ipdata.hpi" for p in installed.iterdir()):
        print("The list of maps is the one of The Iron Plague.")
        return 77
    run = [word for word in command if word != "--mute"] + [f"--renderer={renderer}"]
    choices = map_choices(command[0], [*names, GARDENS] if renderer == "full-3d" else names)
    with ThreadPoolExecutor(max_workers=8) as pool:
        runs = [pool.submit(zoomed, run, renderer, name, choices[name], size) for name in names for size in SIZES]
        if renderer == "full-3d":
            runs.append(pool.submit(gardens, [*command, "--renderer=full-3d"], choices[GARDENS]))
    failed = [str(run.exception()) for run in runs if run.exception()]
    if failed:
        sys.exit("\n\n".join(failed))
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
