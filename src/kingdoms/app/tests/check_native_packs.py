#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A Kingdoms battle in Full 3D shows a graphics pack's pictures.

Usage: check_native_packs.py card|turned|sun|shadows|shader|cloak|sun-switch GAME [ARGUMENT...]

The check writes a small graphics pack into the player's Graphics folder. It
is drawn here: nothing in it is read from a game. The pack gives a picture to
the textures of the Hunter's skin, to the flame on a burning tree and to the
whole map, and it carries a unit shader. The battle is the burning tree of
check_native_card_fidelity.py. Its first two modes have no graphics device,
so the game reads the shader there and draws nothing by it.

With `card` the camera looks straight down: Full 3D shows all three pictures,
each where the game's own stood, and Software and Hardware 2D show none. The
battle goes on tick for tick as without the pack, and once the pack's folder
is gone the frame is the one without it.
With `turned` the camera is turned, and the same three pictures show.
With `sun` the pack also gives the map a sun, which lights the Hunter's skin
in both views, and with `shadows` it casts shadows on the ground of the
turned one, which only a graphics device draws.
With `shader` the game reaches a graphics device through SDL's offscreen
display, and the shader draws the units from above, zoomed out from above and
turned, each where it stands without one. A shader that cannot be drawn leaves the view from above
as it is without one. With `cloak` the reference shader Predator Cloak
draws the Hunter once it is cloaked, which a mod lets it be: `cloak` takes the
path of oa-tool before the game's. These three exit with 77 on a machine
without a graphics device, and the last two in a build that cannot compile
shaders.
With `sun-switch` the first battle of a run starts from the menu and its camera is
turned by the mouse. A pack gives the map a sun, which changes the picture.
The same pack turned off in an earlier run changes nothing. A pack switched in
Settings during the battle gives its sun to the next picture, or takes it away.
"""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile

from battle_steps import check, click
from check_native_camera import turn
from check_native_overlay import ESCAPE, F1, GEAR, OK, SHORTCUT, Shown
from check_native_pack_models import changed_unit
from check_native_settings import GRAPHICS, ROW, TO_THE_END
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
# The sun of the map: a little east and high, so that the shadows of the trees
# about the burning one do not run together.
SUN = (160, 232, 144)
# The Hunter's slot, and the tick it is cloaked at.
HUNTER = 54
CLOAKED_AT = 20
SKIPPED = 77
# What the mod changes of the Hunter: a cloak that costs next to nothing.
CLOAKING = ((rb"(?m)^\tcommander = 1;", b"\tcommander = 1;\r\n\tcancloak = 1;\r\n\tcloakcost = 0.01;\r\n"
             b"\tcloakcostmoving = 0.01;\r\n\tmincloakdistance = 80;"),)
PREDATOR = (Path(__file__).resolve().parents[4] /
            "src/formats/graphics-pack/examples/example-units/shaders/predator-cloak")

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
    if "predator" in parts:
        shaders = "shaders:\n  - shaders/predator-cloak\n"
        shutil.copytree(PREDATOR, root / "shaders" / "predator-cloak")
    suns = ""
    if "sun" in parts:
        suns = f"suns:\n  - map: \"maps/{TERRAIN.lower()}.tnt\"\n    direction: [{', '.join(map(str, SUN))}]\n"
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
{''.join(assets)}{shaders}{suns}""", encoding="utf-8")
    return root


ALL = ("unit", "effect", "ground", "shader")


def battle(command, name, user, renderer="full-3d", turned=False, shaders=0, device=False, cloaked=False,
           refused=False, preferences=None, notches=0):
    """Play the burning tree with whatever a player's folder holds, `shaders` shaders among it.

    With `device` the game may reach a graphics device. With `cloaked` the
    Hunter is, and with `refused` the live renderer's first picture fails.
    `preferences` are the player's stored settings, and `notches` turns of the
    wheel zoom the view.
    Returns the digests of the match's state at every tick, the frame and the
    report.
    """
    trace = Path(user) / "trace"
    display = dict(random_start_locations=False, sides=dict(player="zhon", computer="aramon"),
                   moves=[dict(tick=10, x=15, z=63, light=True)])
    if cloaked:
        display["moves"].append(dict(tick=CLOAKED_AT, slot=HUNTER, cloak=True))
    if notches:
        display["steps"] = [dict(frame=3, events=turn(notches))]
    if device:
        display["from_above"] = not turned
    pictures, notes = [], []
    report = check([*command, f"--renderer={renderer}", "--terrain", TERRAIN, "--resolution", "640x480",
           "--match-ticks", str(TICKS), "--trace-digest", str(trace),
           *(["--check-live-renderer"] if turned or device else []),
           *(["--fail-full-3d-check"] if refused else [])],
          name, [None], None, *(() if notches else FACTS), display=display, snapshot=True, turned=turned, pictures=pictures,
          notes=notes, extra=("--user-folder", str(user)), timeout=120,
          preferences=preferences, video_driver="offscreen" if device else "dummy")
    told = [note for note in notes if "graphics pack " in note]
    if device and any("this build of the engine cannot compile shaders" in note for note in told):
        print("SKIP: this build cannot compile shaders")
        sys.exit(SKIPPED)
    told = [note for note in told if not note.endswith(": ready for Vulkan") and not note.endswith(": ready for Metal")]
    if told:
        sys.exit(f"{name}: the game passed over a part of the pack: {told}")
    if shaders and not any(note.endswith(f" {shaders} shader sources") for note in notes):
        sys.exit(f"{name}: the game did not read the pack's shader: {notes}")
    return trace.read_bytes(), pictures[0], report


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
    """Play battles at once, each in a folder of its own.

    `runs` are parts, renderer and turned, and what else `battle` is told.
    """
    def play(run):
        parts, renderer, turned, *more = run
        with tempfile.TemporaryDirectory() as folder:
            user = Path(folder) / "player"
            (user / "Graphics").mkdir(parents=True)
            root = write_pack(user, parts) if parts else None
            name = f"{renderer}{', turned' if turned else ''}, {'+'.join(parts) or 'no pack'}"
            carried = renderer == "full-3d" and ("shader" in parts or "predator" in parts)
            result = battle(command, name, user, renderer, turned, int(carried), **(more[0] if more else {}))
            if more:
                return result
            result = result[:2]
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


def sun(command):
    """Hold both views to the sun the pack gives the map."""
    lit = ("unit", "ground", "sun")
    unlit = lit[:-1]
    above, above_plain, side, side_plain = (fields(frame) for _, frame, _ in played(
        command, [(parts, "full-3d", turned, {}) for turned in (False, True) for parts in (lit, unlit)]))
    for name, shown, plain in (("from above", above, above_plain), ("turned", side, side_plain)):
        # The skin's own places: magenta in both, of another brightness.
        found = [place for place in places(plain, skin)[0] if skin(shown[place])]
        changed = [place for place in found if abs(shown[place][0] - plain[place][0]) > 8]
        if len(changed) * 2 < len(found) or len(changed) < 30:
            sys.exit(f"{name}: the pack's sun changes {len(changed)} of the skin's {len(found)} pixels")
        print(f"{name}: the pack's sun changes {len(changed)} of the skin's {len(found)} pixels")


def shadows(command):
    """Hold the turned view's ground to the shadows of the pack's sun, on a graphics device."""
    # On by default in the player's own preferences, off in a named file as here.
    device = dict(device=True, preferences={"open-annihilation.sun-shadows": 1})
    lit, unlit = played(command, [(("ground", "sun"), "full-3d", True, device), (("ground",), "full-3d", True, device)])
    need_device(unlit[2])
    shown, plain = fields(lit[1]), fields(unlit[1])
    tiles = {tile_colour(across, down) for across in range(16) for down in range(8)}
    ground = [place for place, colour in plain.items() if colour in tiles]
    shadowed = [place for place in ground if shown[place][2] * 10 < plain[place][2] * 9]
    print(f"turned: the pack's sun shades {len(shadowed)} of the ground's {len(ground)} pixels")
    if len(shadowed) < 100 or len(shadowed) * 4 > len(ground) * 3:
        sys.exit("turned: the pack's sun casts no shadow, or shades the whole ground")


def flat(colour):
    """Tells whether a colour is the check's shader's, for a unit in full health."""
    return colour[0] >= 240 and abs(colour[1] - 128) <= 10 and colour[2] <= 10


def drawn_by(name, report, turned):
    """Require the report to say that the device drew the view, and how many units by a shader."""
    view = "Turned view: " if turned else "View from above: "
    line = next((line for line in report.splitlines() if line.startswith(view)), "")
    if "Renderer: full-3d (live GPU)\n" not in report or " units by a pack's shader" not in line:
        sys.exit(f"{name}: no unit was drawn by the pack's shader\n{report}")
    print(f"{name}: {line}")


def need_device(report):
    """Leave with a skip where the turned battle found no graphics device."""
    if "(live GPU)" not in report:
        print("SKIP: no graphics device")
        sys.exit(SKIPPED)


def shader(command):
    """Hold both views to the check's shader, on a graphics device."""
    device = dict(device=True)
    plain_parts = tuple(part for part in ALL if part != "shader")
    runs = [(parts, "full-3d", turned, device) for turned in (True, False) for parts in (ALL, plain_parts)]
    zoomed = [(parts, "full-3d", False, dict(device, notches=-2)) for parts in (ALL, plain_parts)]
    side, side_plain, above, above_plain, refused, far, far_plain = played(
        command, [*runs, (ALL, "full-3d", False, dict(device, refused=True)), *zoomed])
    need_device(side_plain[2])
    for name, with_shader, without, is_turned in (("turned", side, side_plain, True),
                                                  ("from above", above, above_plain, False)):
        drawn_by(name, with_shader[2], is_turned)
        shown, plain = fields(with_shader[1]), fields(without[1])
        found, box = places(shown, flat)
        before = [place for place in found if flat(plain[place])]
        if len(found) < 200 or before:
            sys.exit(f"{name}: {len(found)} pixels show the shader's colour, {len(before)} of them without it")
        # The skin the frame without the shader shows lies under the colour.
        covered = [place for place in places(plain, skin)[0]]
        kept = [place for place in covered if flat(shown[place])]
        if len(kept) * 10 < len(covered) * 9:
            sys.exit(f"{name}: the shader's colour covers {len(kept)} of the skin's {len(covered)} pixels")
        print(f"{name}: {len(found)} pixels show the shader's colour, in {box}, "
              f"{len(kept)} of the skin's {len(covered)} among them")
        if with_shader[0] != without[0]:
            sys.exit(f"{name}: the shader changes the state of the match")
    # The rest of the view from above stays where the card scene draws it.
    shown, plain = fields(above[1]), fields(above_plain[1])
    for what, colours in (("with the shader", shown), ("without it", plain)):
        exact = sum(colour == tile_colour((x + CORNER[0]) // TILE, (y + CORNER[1]) // TILE)
                    for (x, y), colour in colours.items())
        print(f"from above, {what}: {exact} pixels show the pack's map in its place")
        if exact * 4 < len(colours):
            sys.exit("the pack's map is not in its place")
    drawn_by("zoomed out", far[2], False)
    zoom = re.search(r"^View from above: \S+ at zoom ([\d.]+),", far[2], re.M)
    if not zoom or not 0.5 < float(zoom[1]) < 0.9 or f" at zoom {zoom[1]}, " not in far_plain[2]:
        sys.exit(f"the view from above was not zoomed out\n{far[2]}")
    # Either picture filters the edges of the map's tiles, and neither their middles.
    shown, plain = fields(far[1]), fields(far_plain[1])
    tiles = {tile_colour(across, down) for across in range(16) for down in range(8)}
    ground = [place for place in shown if shown[place] in tiles and plain[place] in tiles]
    moved = [place for place in ground if shown[place] != plain[place]]
    print(f"zoomed out: {len(ground)} pixels show the pack's map in both, {len(moved)} of them another tile, "
          f"and {len(places(shown, flat)[0])} the shader's colour")
    if len(ground) * 4 < len(shown) or moved or len(places(shown, flat)[0]) < 100:
        sys.exit("zoomed out: the shader's view is not the card's")
    if refused[1] != above_plain[1] or "shaders could not draw the view from above" not in refused[2]:
        sys.exit(f"a shader that cannot be drawn changes the view from above\n{refused[2]}")


def cloak(command):
    """Hold a cloaked unit to Predator Cloak, on a graphics device."""
    tool, *command = command
    with tempfile.TemporaryDirectory() as folder:
        mod = changed_unit(tool, Path(folder), "ZONHUNT", CLOAKING)
        cloaked(["--mod-dir", str(mod)], command)


def cloaked(mod, command):
    """The runs of `cloak`, with the mod's arguments."""
    command = [*command, *mod]
    told = dict(device=True, cloaked=True)
    parts = ("unit", "ground")
    runs = [(more, "full-3d", turned, told) for turned in (True, False) for more in ((*parts, "predator"), parts)]
    runs += [(parts, "full-3d", turned, dict(device=True)) for turned in (True, False)]
    side, side_plain, above, above_plain, side_seen, above_seen = played(command, runs)
    need_device(side_plain[2])
    for name, with_shader, without, uncloaked, is_turned in (
            ("turned", side, side_plain, side_seen, True), ("from above", above, above_plain, above_seen, False)):
        drawn_by(name, with_shader[2], is_turned)
        shown, plain, seen = (fields(run[1]) for run in (with_shader, without, uncloaked))
        # Where the Hunter's skin shows uncloaked. Its red is far above any of
        # the map's tiles', half of it still is, and the shimmer leaves 3 in 100.
        body = places(seen, skin)[0]
        tiles_red = max(tile_colour(across, 0)[0] for across in range(8))
        halved = [place for place in body if plain[place][0] > tiles_red + 8]
        shimmer = [place for place in halved if shown[place][0] <= tiles_red + 16]
        print(f"{name}: of the skin's {len(body)} pixels {len(halved)} show through the game's cloak, "
              f"and the shimmer hides {len(shimmer)} of those")
        if len(halved) < 30 or len(shimmer) * 10 < len(halved) * 9:
            sys.exit(f"{name}: the cloaked Hunter is not drawn by Predator Cloak")


def sun_switch(command):
    """Hold the first battle from the menu to the switch of a pack that gives its map a sun."""
    manifest = """oagfx: 1
id: packs-check-sun
name: Packs check
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: Original work.
supportedGames: [kingdoms]
suns:
  - map: abnar's terrace
    direction: [200, 220, 170]
"""
    # The report names where each control of a dialog is.
    os.environ["OA_NOTE_LIBRARY"] = "1"

    def move(x, y):
        return [{"kind": "pointer_move", "x": x, "y": y}]

    def alt(kind):
        return [{"kind": kind, "keycode": 1073742050, "scancode": 226}]

    # The setup screen with fixed starts, Play, and the view turned with Alt held.
    battle = [None, click(121, 298), click(564, 137), click(563, 432), None, move(200, 200), alt("key_down"),
              [{"kind": "button_down"}], move(240, 270), [{"kind": "button_up"}], alt("key_up"), None, None]

    def play(name, switch, steps, *facts):
        with tempfile.TemporaryDirectory() as user:
            preferences = {"open-annihilation.sun-shadows": "1"}
            if switch is not None:
                pack = Path(user) / "Graphics" / "packs-check-sun"
                pack.mkdir(parents=True)
                (pack / "oagfx.yaml").write_text(manifest, encoding="utf-8")
                preferences["open-annihilation.graphics-pack.packs-check-sun"] = switch
            pictures = []
            report = check([*command, "--renderer=full-3d"], name, steps, None, *facts,
                           preferences=preferences, snapshot=True, pictures=pictures, notes=[],
                           extra=("--user-folder", user), timeout=120)
            return Shown(name, report, pictures[0])

    def press(shown, control):
        """A click on a control's middle. Without a window its place is one of the game's own points."""
        x, y, width, height = shown.place(control)
        return click(x + width // 2, y + height // 2)

    opened = play("Settings", "1", [None, GEAR, None])
    graphics = [press(opened, GRAPHICS), TO_THE_END]
    row = play("the pack's row", "1", [None, GEAR, *graphics, None])

    def fight(name, switch, choice=None):
        """Turn the view, open Settings over the battle, press the pack's row or nothing, and go back."""
        steps = [*battle, F1, SHORTCUT, *graphics, choice, press(opened, OK), ESCAPE, None, None]
        return play(name, switch, steps, "Camera yaw 10 pitch 17.5", "Turned view: ").pixels

    with ThreadPoolExecutor(max_workers=3) as pool:
        nothing, off, on, turned_off, turned_on = pool.map(lambda run: fight(*run), (
            ("no pack", None), ("the pack off", "0"), ("the pack on", "1"),
            ("the pack turned off in the battle", "1", press(row, ROW + ".off")),
            ("the pack turned on in the battle", "0", press(row, ROW + ".on"))))
    if on == nothing:
        sys.exit("the pack's sun does not change the picture: the check measures nothing")
    if off != nothing:
        sys.exit("the pack is off, and its sun lights the first battle from the menu")
    if turned_off != nothing:
        sys.exit("the pack was turned off during the battle, and its sun still lights it")
    if turned_on != on:
        sys.exit("the pack was turned on during the battle, and its sun does not light it")
    print("the pack's sun comes and goes with its switch, before a battle and during one")


if __name__ == "__main__":
    mode, *arguments = sys.argv[1:]
    {"card": card, "turned": turned, "sun": sun, "shadows": shadows, "shader": shader, "cloak": cloak,
     "sun-switch": sun_switch}[mode](arguments)
