#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A Kingdoms battle in Full 3D shows a graphics pack's pictures.

Usage: check_native_packs.py card|turned GAME [ARGUMENT...]

The check writes a small graphics pack into the player's Graphics folder. It
is drawn here: nothing in it is read from a game. The pack gives a picture to
the textures of the Hunter's skin, to the flame on a burning tree and to the
whole map, and it carries a unit shader, which the game reads. No battle
here draws by it: without a window there is no graphics device. The battle is
the burning tree of check_native_card_fidelity.py.

With `card` the camera looks straight down: Full 3D shows all three pictures,
each where the game's own stood, and Software and Hardware 2D show none. The
battle goes on tick for tick as without the pack, and once the pack's folder
is gone the frame is the one without it.
With `turned` the camera is turned, and the same three pictures show.
"""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import shutil
import sys
import tempfile

from battle_steps import check
from check_native_start import ppm_size

PACK = "packs-check"
TERRAIN = "Iapur Narrows"
TICKS = 40
SIZE = (640, 480)
# The battlefield of a 640x480 display, right of and below which panels lie.
FIELD = (512, 430)
# The map in tiles of 32 pixels, and the map pixel at the frame's corner.
MAP_TILES = (256, 64)
TILE = 32
CORNER = (0, 872)

# Lines of the report that say the scene is the one the points below are of.
FACTS = ("Burning feature ZonTree04 at 15,63 cells front flame 15 back flame 15\n",
         "Model slot 54 at 176,185 ", f"Ticks run: {TICKS} of {TICKS}.")
# The Hunter's skin: textures of its model, as the game's file names them.
SKIN = ("grayflesh2", "grayflesh3", "grayflesh4")
SKIN_COLOUR = (240, 0, 240)
# One of the two sequences of the tree's flames.
FLAME = "mediflame"
FLAME_COLOUR = (0, 240, 240)
EDGE = 16

SHADER = """oashader: 1
id: packs-check-shader
name: Packs check
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: GPL-3.0-only. Original work of the Open Annihilation Authors.
description: Every unit in one colour, for one check.
stage: unit
draws: all
source: flat.glsl
inputs: [health]
"""
SHADER_SOURCE = """// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

vec4 oa_unit_colour(vec4 standard) {
    return vec4(oa_health, 0.5, 0.0, standard.a);
}
"""


def tile_colour(across, down):
    """The one colour of a tile of the pack's map: no channel is as bright as the other pictures'."""
    return 20 + across % 8 * 12, 60 + down % 8 * 10, 100 + (across + down) % 2 * 40


def map_picture():
    """The pack's picture of the whole map, a texel to a map pixel."""
    rows = []
    for down in range(MAP_TILES[1]):
        row = b"".join(bytes((*tile_colour(across, down), 255)) * TILE for across in range(MAP_TILES[0]))
        rows.append(row * TILE)
    return b"".join(rows)


def write_pack(user, parts):
    """Write the pack into a player's Graphics folder with some of its parts."""
    root = Path(user) / "Graphics" / PACK
    (root / "textures").mkdir(parents=True)
    assets = []

    def add(name, file, width, height, data):
        (root / "textures" / file).write_bytes(data)
        assets.append(f"  - original: {name}\n    file: textures/{file}\n    role: texture\n    format: rgba8\n"
                      f"    width: {width}\n    height: {height}\n")

    flat = lambda colour: bytes((*colour, 255)) * EDGE * EDGE
    if "unit" in parts:
        for name in SKIN:
            add(name, f"{name}.rgba", EDGE, EDGE, flat(SKIN_COLOUR))
    if "effect" in parts:
        add(FLAME, f"{FLAME}.rgba", EDGE, EDGE, flat(FLAME_COLOUR))
    if "ground" in parts:
        add(f"maps/{TERRAIN.lower()}.tnt", "ground.rgba", MAP_TILES[0] * TILE, MAP_TILES[1] * TILE, map_picture())
    shaders = ""
    if "shader" in parts:
        shaders = "shaders:\n  - shaders/flat\n"
        folder = root / "shaders" / "flat"
        folder.mkdir(parents=True)
        (folder / "oashader.yaml").write_text(SHADER, encoding="utf-8")
        (folder / "flat.glsl").write_text(SHADER_SOURCE, encoding="utf-8")
    (root / "oagfx.yaml").write_text(f"""oagfx: 1
id: {PACK}
name: Packs check
version: "1.0"
author:
  name: The Open Annihilation Authors
description: Pictures drawn for one check.
priority: 10
licence: GPL-3.0-only. Original work of the Open Annihilation Authors.
supportedGames: [kingdoms]
assets:
{''.join(assets)}{shaders}""", encoding="utf-8")
    return root


ALL = ("unit", "effect", "ground", "shader")


def battle(command, name, user, renderer="full-3d", turned=False, shaders=0):
    """Play the burning tree with whatever a player's folder holds, `shaders` shaders among it.

    Returns the digests of the match's state at every tick, and the frame.
    """
    trace = Path(user) / "trace"
    display = dict(random_start_locations=False, sides=dict(player="zhon", computer="aramon"),
                   moves=[dict(tick=10, x=15, z=63, light=True)])
    pictures, notes = [], []
    check([*command, f"--renderer={renderer}", "--terrain", TERRAIN, "--resolution", "640x480",
           "--match-ticks", str(TICKS), "--trace-digest", str(trace),
           *(["--check-live-renderer"] if turned else [])],
          name, [None], None, *FACTS, display=display, snapshot=True, turned=turned, pictures=pictures,
          notes=notes, extra=("--user-folder", str(user)), timeout=120)
    told = [note for note in notes if "graphics pack " in note]
    if told:
        sys.exit(f"{name}: the game passed over a part of the pack: {told}")
    if shaders and not any(note.endswith(f" {shaders} shader sources") for note in notes):
        sys.exit(f"{name}: the game did not read the pack's shader: {notes}")
    return trace.read_bytes(), pictures[0]


def fields(frame):
    """The battlefield's pixels, by place."""
    if ppm_size(frame) != SIZE:
        sys.exit("a frame has not the display's size")
    body = frame[-SIZE[0] * SIZE[1] * 3:]
    at = lambda x, y: (y * SIZE[0] + x) * 3
    return {(x, y): tuple(body[at(x, y):at(x, y) + 3]) for y in range(FIELD[1]) for x in range(FIELD[0])}


def skin(colour):
    """Tells whether a colour is the pack's skin, lit by whatever shade."""
    red, green, blue = colour
    return red >= 40 and abs(red - blue) <= 8 and green * 4 <= red


def flame(colour):
    """Tells whether a colour is mostly the pack's flame."""
    red, green, blue = colour
    return min(green, blue) >= 150 and red * 2 <= green and abs(green - blue) <= 40


def places(shown, wanted):
    """The places whose colour is wanted, and the box about them."""
    found = [place for place, colour in shown.items() if wanted(colour)]
    if not found:
        return found, None
    across, down = zip(*found)
    return found, (min(across), min(down), max(across), max(down))


def played(command, runs):
    """Play battles at once, each in a folder of its own. `runs` are parts, renderer and turned."""
    def play(run):
        parts, renderer, turned = run
        with tempfile.TemporaryDirectory() as folder:
            user = Path(folder) / "player"
            (user / "Graphics").mkdir(parents=True)
            root = write_pack(user, parts) if parts else None
            name = f"{renderer}{', turned' if turned else ''}, {'+'.join(parts) or 'no pack'}"
            carried = renderer == "full-3d" and "shader" in parts
            result = battle(command, name, user, renderer, turned, int(carried))
            if parts != ALL or renderer != "full-3d":
                return result
            # The same player, once the pack is gone.
            shutil.rmtree(root)
            return (*result, battle(command, f"{name}, then removed", user, renderer, turned)[1])
    with ThreadPoolExecutor(max_workers=4) as pool:
        return list(pool.map(play, runs))


def hold(name, pack, plain):
    """Hold a frame with the pack's three pictures to the frame without them."""
    with_pack, without = fields(pack), fields(plain)
    for what, wanted, least in (("the Hunter's skin", skin, 30), ("the tree's flame", flame, 40)):
        found, box = places(with_pack, wanted)
        before = [place for place in found if wanted(without[place])]
        if len(found) < least or before:
            sys.exit(f"{name}: {len(found)} pixels show {what} of the pack, {len(before)} of them without it")
        print(f"{name}: {len(found)} pixels show {what} of the pack, in {box}")
    return with_pack, without


def card(command):
    """Hold the view from above in every renderer to its rules."""
    runs = [(ALL, "full-3d", False), ((), "full-3d", False), (ALL, "software", False), ((), "software", False),
            (ALL, "hardware-2d", False)]
    (trace, pack, removed), (own_trace, plain), software, own_software, hardware = played(command, runs)
    if software[1] != own_software[1] or hardware[1] != own_software[1]:
        sys.exit("the pack's pictures change Software's or Hardware 2D's frame")
    if removed != plain:
        sys.exit("the frame after the pack was removed is not the frame without it")
    if len(own_trace) < TICKS or any(each != own_trace for each in (trace, software[0], hardware[0])):
        sys.exit("the pack changes the state of the match")
    with_pack, _ = hold("from above", pack, plain)
    exact = sum(colour == tile_colour((x + CORNER[0]) // TILE, (y + CORNER[1]) // TILE)
                for (x, y), colour in with_pack.items())
    if exact * 4 < len(with_pack):
        sys.exit(f"from above: {exact} pixels of {len(with_pack)} show the pack's map in its place")
    print(f"from above: {exact} pixels of {len(with_pack)} show the pack's map in its place")


def turned(command):
    """Hold the turned view to the same three pictures."""
    runs = [(ALL, "full-3d", True), ((), "full-3d", True)]
    (_, pack, removed), (_, plain) = played(command, runs)
    if removed != plain:
        sys.exit("turned: the frame after the pack was removed is not the frame without it")
    with_pack, without = hold("turned", pack, plain)
    tiles = {tile_colour(across, down) for across in range(16) for down in range(8)}
    ground, before = (sum(colour in tiles for colour in shown.values()) for shown in (with_pack, without))
    if ground * 4 < len(with_pack) or before * 100 > ground:
        sys.exit(f"turned: {ground} pixels show the pack's map, and {before} without it")
    print(f"turned: {ground} pixels show the pack's map")


if __name__ == "__main__":
    mode, *arguments = sys.argv[1:]
    {"card": card, "turned": turned}[mode](arguments)
