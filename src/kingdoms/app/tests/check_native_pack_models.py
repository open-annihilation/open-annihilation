#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A Kingdoms battle draws a unit from an installed pack's model.

Usage: check_native_pack_models.py card|processor [--pack-memory KIB] GAME [ARGUMENT...]
       check_native_pack_models.py bright|turned GAME [ARGUMENT...]
       check_native_pack_models.py ice|scenes TOOL GAME [ARGUMENT...]

The check writes a small graphics pack into the player's Graphics folder. It
is drawn here: nothing in it is read from a game. The pack names two models.

The lodestone's is two level squares held high above its first piece, 24 map
pixels across. One takes a picture of four blocks of one colour each. The
other takes a picture of two greys in the colour of the unit's owner. Two
more pieces, of which the lodestone's script shows one and hides the other,
carry a small square each, and the last piece is one small triangle.

The hall's model has one node, which is no piece of the hall, so the hall is
drawn as the game draws it and the log names the pieces.

With `card` the battles are drawn by Full 3D. With `processor` they are drawn
by Software and by Hardware 2D, which show the same picture; the pack's
colours are then the game's own nearest ones, and nothing outside the
replaced units and their shadows differs from the picture without the pack.
With `turned` the finished lodestone of each owner is seen with the view
turned, as a check that moves no camera turns it. The turned frame shows the
pack's colours, the owner's colours and the squares' shadow at named points of
its own, and a pack that names no pictures for the lodestone shows none of the
plain one's colours. Without the pack it is the frame the game drew before.
These frames are drawn on the processor, as a machine without a graphics
device draws the turned view.
With `bright` the plain picture's blocks are bright colours, and the finished
lodestone's square in Full 3D is held to Software's.
With `ice` a mod gives Aramon's archers a weapon that freezes, and a zombie
the pack gives a model of its own ends as a statue in the ice.
With `scenes` Full 3D draws that statue, the lodestone a player is about to
place, and the pieces of a zombie blown apart, which stay the game's own.

Two battles are played, each with the pack and without it. In the first the
player builds a lodestone and a hall, and a raid reaches the lodestone: the
lodestone is seen while it is built, finished and damaged, and the hall
finished. In the second the computer, the other owner, has a lodestone,
which the processor also draws while it is built and damaged. The processor draws the
player's once more before it is half built, when it shows the glow alone.
With the pack, the squares show the pack's colours and the owner's colours
at named points, and their own shadow lies on the ground beside them; while
the lodestone is built the glow lies over the squares. Without the pack
every frame is the one this game drew before it could read a pack's model.
"""

import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from battle_steps import check, click, darien_steps, measured_run, ppm_pixel
from check_native_mod_unit import archives

PACK = "pack-models-check"
EDGE = 64

# The lodestone's pieces, and the hall's, as the game's files name them.
LODESTONE = ("targround", "tarlode", "tarlode_off", "tarlodelogo")

# Half the side of a square, how far its centre lies from the piece's origin
# along x, and how high above the origin it is held.
HALF_SIDE = 12.0
CENTRE = 14.0
HEIGHT = 56.0

# Two pieces of which the lodestone's script shows one each carry a mark:
# half its side, and for each how far along z its centre lies from the
# piece's origin and the block of the plain picture it is coloured.
MARK_HALF_SIDE = 6.0
MARKS = {"tarlode": (-30.0, 0), "tarlode_off": (30.0, 1)}

# The four blocks of the plain picture: top left, top right, bottom left and
# bottom right.
BODY_BLOCKS = ((200, 48, 40), (48, 176, 64), (56, 72, 208), (232, 192, 48))

# Its blocks for the bright check: white, gold, bone and pale blue. The light
# on a level face takes each past white in one channel at least.
BRIGHT_BLOCKS = ((255, 251, 255), (239, 211, 90), (231, 227, 206), (148, 190, 255))

# The two blocks of the owner's picture, left and right.
OWNER_BLOCKS = ((96, 96, 96), (224, 224, 224))


def blocks(colours, across):
    """A picture of blocks of one colour each, `across` to a row, as RGBA bytes."""
    down = len(colours) // across
    pixels = bytearray()
    for y in range(EDGE):
        for x in range(EDGE):
            pixels += bytes((*colours[(y * down // EDGE) * across + x * across // EDGE], 255))
    return bytes(pixels)


def square(centre):
    """A level square about a point above the x axis, in two triangles."""
    low, high = centre - HALF_SIDE, centre + HALF_SIDE
    points = ((low, HEIGHT, -HALF_SIDE), (high, HEIGHT, -HALF_SIDE),
              (high, HEIGHT, HALF_SIDE), (low, HEIGHT, HALF_SIDE))
    coordinates = ((1.0, 0.0), (0.0, 0.0), (0.0, 1.0), (1.0, 1.0))
    return points, coordinates, (0, 3, 2, 0, 2, 1)


def mark(along, block):
    """A small level square as high, about a point on the z axis, all of one block of the picture."""
    low, high = along - MARK_HALF_SIDE, along + MARK_HALF_SIDE
    points = ((-MARK_HALF_SIDE, HEIGHT, low), (MARK_HALF_SIDE, HEIGHT, low),
              (MARK_HALF_SIDE, HEIGHT, high), (-MARK_HALF_SIDE, HEIGHT, high))
    inside = (block % 2 * 0.5 + 0.25, block // 2 * 0.5 + 0.25)
    return points, (inside,) * 4, (0, 3, 2, 0, 2, 1)


def level(height):
    """A level square about a point above the piece's origin, as `square` lays it."""
    points, coordinates, indices = square(0.0)
    return tuple((x, height, z) for x, _, z in points), coordinates, indices


def model(pieces, squares):
    """A glTF binary with one node for each piece.

    `squares` are the first piece's: one of the plain picture and one of the
    owner's, or none. With them each piece named in MARKS has a mark of its own.
    """
    blob = bytearray()
    views = []
    accessors = []

    def add(data, component, kind, count):
        while len(blob) % 4:
            blob.append(0)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data)})
        blob.extend(data)
        accessors.append({"bufferView": len(views) - 1, "componentType": component,
                          "count": count, "type": kind})
        return len(accessors) - 1

    def triangles(points, coordinates, indices, material):
        part = {"attributes": {
            "POSITION": add(b"".join(struct.pack("<3f", *point) for point in points),
                            5126, "VEC3", len(points)),
            "TEXCOORD_0": add(b"".join(struct.pack("<2f", *pair) for pair in coordinates),
                              5126, "VEC2", len(coordinates))}, "material": material}
        if indices:
            part["indices"] = add(struct.pack(f"<{len(indices)}H", *indices), 5123, "SCALAR",
                                  len(indices))
        return part

    meshes = []
    for index, name in enumerate(pieces):
        if index == 0 and squares:
            meshes.append({"primitives": [triangles(*shape, material)
                                          for material, shape in enumerate(squares)]})
            continue
        if squares and name in MARKS:
            meshes.append({"primitives": [triangles(*mark(*MARKS[name]), 0)]})
            continue
        origin = index * 0.05
        points = ((origin, -0.1, 0.0), (origin + 0.1, -0.1, 0.0), (origin + 0.05, 0.1, 0.0))
        meshes.append({"primitives": [triangles(points, ((0.0, 1.0), (1.0, 1.0), (0.5, 0.0)), (), 0)]})
    while len(blob) % 4:
        blob.append(0)
    document = {
        "asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": list(range(len(pieces)))}],
        "nodes": [{"name": name, "mesh": index} for index, name in enumerate(pieces)],
        "materials": [{"name": "body"}, {"name": "owner"}], "meshes": meshes,
        "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(blob)}],
    }
    text = json.dumps(document, separators=(",", ":")).encode("utf-8")
    text += b" " * (-len(text) % 4)
    return (b"glTF" + struct.pack("<3I", 2, 28 + len(text) + len(blob), len(text)) + b"JSON" + text +
            struct.pack("<I", len(blob)) + b"BIN\x00" + bytes(blob))


SURFACES = f"""    surfaces:
      - material: body
        texture: {PACK}/body
      - material: owner
        texture: {PACK}/owner
        owner-colour: true
"""


def manifest(models):
    """The pack's manifest. `models` names each unit's model and whether its parts take the pictures."""
    listed = "".join(f"  - original: objects3d/{name}.3do\n    file: objects3d/{name}.glb\n    role: model\n" +
                     (SURFACES if pictured else "") for name, pictured in models)
    return f"""oagfx: 1
id: {PACK}
name: Pack models check
version: "1.0"
author:
  name: The Open Annihilation Authors
description: Models drawn for one check.
priority: 10
licence: GPL-3.0-only. Original work of the Open Annihilation Authors.
supportedGames: [kingdoms]
assets:
{listed}  - original: {PACK}/body
    file: textures/body.rgba
    role: texture
    format: rgba8
    width: {EDGE}
    height: {EDGE}
  - original: {PACK}/owner
    file: textures/owner.rgba
    role: texture
    format: rgba8
    width: {EDGE}
    height: {EDGE}
"""


LODESTONE_AND_HALL = {"tarlode": (LODESTONE, (square(-CENTRE), square(CENTRE))),
                      "tarhell": (("no-piece-of-the-hall",), ())}


def write_pack(user, models, body=BODY_BLOCKS, surfaces=True):
    """Write the pack into the player's Graphics folder. Returns how many bytes its models take.

    `body` are the blocks of the plain picture. Without `surfaces` it names no
    picture for any model.
    """
    root = Path(user) / "Graphics" / PACK
    (root / "objects3d").mkdir(parents=True)
    (root / "textures").mkdir()
    listed = [(name, surfaces and bool(squares)) for name, (_, squares) in models.items()]
    (root / "oagfx.yaml").write_text(manifest(listed), encoding="utf-8")
    (root / "textures" / "body.rgba").write_bytes(blocks(body, 2))
    (root / "textures" / "owner.rgba").write_bytes(blocks(OWNER_BLOCKS, 2))
    size = 0
    for name, (pieces, squares) in models.items():
        size += (root / "objects3d" / f"{name}.glb").write_bytes(model(pieces, squares))
    return size


# The renderers, and how a report names each where it has no window.
RENDERERS = {"full-3d": "SDL software card executor", "software": "software",
             "hardware-2d": "SDL software texture"}


def battle(command, name, ticks, display, renderer, models, steps=(None,), facts=(), body=BODY_BLOCKS,
           surfaces=True, turned=False):
    """Run one battle to a tick, with a pack of `models` or without one.

    `body` are the blocks of the pack's plain picture. Without `surfaces` the
    pack names no picture for any model. A turned battle's last frame is drawn
    with the view turned, and everything the frame holds has a place in it.

    Returns its report, the lines it wrote of the pack and its picture.
    """
    drawn = RENDERERS[renderer]
    without = ()
    if turned:
        command = [*command, "--check-live-renderer"]
        drawn = "CPU depth fallback"
        facts = (*facts, "Turned view: 512x432 at zoom 1, ")
        without = ("Without a place in the turned view",)
    with tempfile.TemporaryDirectory() as folder:
        user = Path(folder) / "player"
        (user / "Graphics").mkdir(parents=True)
        size = write_pack(user, models, body, surfaces) if models else 0
        pictures, notes = [], []
        report = check([*command, f"--renderer={renderer}", "--match-ticks", str(ticks)], name, list(steps), None,
                       f"Renderer: {renderer} ({drawn})", f"Ticks run: {ticks} of {ticks}.",
                       *facts, display=display, snapshot=True, pictures=pictures, notes=notes,
                       without=without, extra=("--user-folder", str(user)), timeout=240)
        if models:
            # The models and the two pictures are all this pack has, and all
            # any renderer holds of it.
            held = (f"open-annihilation: graphics packs for {renderer}: {len(models)} models of {size} bytes, "
                    f"pictures of {2 * EDGE * EDGE * 4} bytes, materials of 0 bytes, 0 suns, 0 effect lists, "
                    "0 shader sources")
            if notes.count(held) != 1:
                sys.exit(f"{name}: the game did not say once {held!r}: {notes}")
            notes.remove(held)
        return report, notes, pictures[0]


# What the game says of the pack: the lodestone is drawn from it, and the
# hall, whose model has none of its pieces, is not.
SAID = f"open-annihilation: graphics pack {PACK}: objects3d/"
LODESTONE_NOTE = SAID + "tarlode.3do: drawn from the pack's model, 19 points"
HALL_NOTE = (SAID + "tarhell.3do: the replacement is missing pieces: targround, buildpad, emitbuild, "
             "damage1, damage2, damage10, damage3, damage4, damage5, damage6, damage7, damage8, "
             "damage9, emitfire1, emitfire2, emitweap1, emitweap2, Wizguild, doorLeft, doorRight, "
             "Flatpoly; the game's own model is drawn")

# The first battle: the player, Taros, builds a lodestone on the sacred site
# south of the start, slot 131, and then a hall, slot 30. The computer's
# first raid reaches the lodestone near tick 11400.
LAKES = dict(sides=dict(player="Taros", computer="Taros"), random_start_locations=False)
LAKES_MOVES = [dict(tick=1, slot=54, x=200, z=106, build="tarlode"),
               dict(tick=1200, slot=54, x=206, z=89, build="TARHELL")]
# The second: the computer, seat 1, has a lodestone in slot 299 by tick 3000.
CIRCLE = dict(random_start_locations=False)
CIRCLE_MOVES = [dict(tick=1, slot=54, x=34, z=164, build="ARAAT")]

# Each view: its battle, the tick, the unit the view is centred on, what the
# report says of that unit, the lines the game writes of the pack, and the
# frame without the pack, recorded from the game before this check was added.
VIEWS = {
    "being built": ("Mud Fern Lakes", LAKES, LAKES_MOVES[:1], 400, 131,
                    "Viewing seat 0, slot 131, build remaining 0.188235.", [LODESTONE_NOTE],
                    "ecacb85ca3fb2daeddb88366436548b5c7e2041d745aae998fbdf283e6e32601"),
    "finished": ("Mud Fern Lakes", LAKES, LAKES_MOVES, 2500, 131,
                 "Viewing seat 0, slot 131, build remaining 0.", [HALL_NOTE, LODESTONE_NOTE],
                 "57655f0df20428a01ddcc7945f8ab83151e8a590b5adc851aa924fa26e479905"),
    "damaged": ("Mud Fern Lakes", LAKES, LAKES_MOVES, 11500, 131,
                "Viewing seat 0, slot 131, build remaining 0.", [HALL_NOTE, LODESTONE_NOTE],
                "117cb739847b858d53ac1ef4f7c12a3562a63124c4424b5ffebf1a542ea02b44"),
    "hall": ("Mud Fern Lakes", LAKES, LAKES_MOVES, 2500, 30,
             "Viewing seat 0, slot 30, build remaining 0.", [HALL_NOTE, LODESTONE_NOTE],
             "376ba281ca10a3cd161f38c1aa36682db1d2c2240a10651002e50165663d18d6"),
    "other owner": ("Inner Circle", CIRCLE, CIRCLE_MOVES, 3000, 299,
                    "Viewing seat 1, slot 299, build remaining 0.", [LODESTONE_NOTE],
                    "159c9d4ad5bc03112bcb03f8ac6465bb1795c1d52e1403d1d0db9d71689f5d01"),
}

# Three more that the processor's check also reads: the computer's lodestone
# while it is built and once the player's king has struck it, and the
# player's less than half built, when its glow is all there is of it.
OTHER_BUILT = "other owner, being built"
OTHER_HURT = "other owner, damaged"
JUST_BEGUN = "just begun"
PROCESSOR_VIEWS = {
    OTHER_BUILT: ("Inner Circle", CIRCLE, CIRCLE_MOVES, 500, 299,
                  "Viewing seat 1, slot 299, build remaining 0.329412.", [LODESTONE_NOTE], None),
    OTHER_HURT: ("Inner Circle", CIRCLE, [*CIRCLE_MOVES, dict(tick=1500, slot=54, target=299)], 4450, 299,
                 "Viewing seat 1, slot 299, build remaining 0.", [LODESTONE_NOTE], None),
    JUST_BEGUN: ("Mud Fern Lakes", LAKES, LAKES_MOVES[:1], 300, 131,
                 "Viewing seat 0, slot 131, build remaining 0.580392.", [LODESTONE_NOTE], None),
}

# Points of the frame, counted from where the lodestone stands in it. The
# squares are held 56 above it, which lifts them 28 rows. The game turns a
# model half way round, so the plain square lies to the west with its
# picture's last block at its top left.
BODY_POINTS = ((-20, -35, 3), (-8, -35, 2), (-20, -22, 1), (-8, -22, 0))
# The owner's square lies to the east: its light block, then its dark one.
OWNER_POINTS = ((8, -28), (20, -28))
# Ground east of the squares that only their own shadow reaches: it leans
# east by a quarter of their height and rises by as much.
SHADOW_POINTS = ((36, -22), (40, -18), (42, -10))

# Where each mark would lie. The lodestone's script shows the piece `tarlode`
# and hides `tarlode_off`, so the first mark is drawn and the second is not.
SHOWN_MARK = (0, 2)
HIDDEN_MARK = (0, -58)

# The two shades of the owner's square for each owner, light then dark, lit as
# a level face is. kingdoms-app-card-models holds them to the installed team
# textures and shade table.
OWNER_SHADES = {0: ((165, 195, 255), (57, 81, 132)), 1: ((255, 73, 0), (148, 0, 0))}

# The views seen again with the view turned: the lines the game writes of
# the pack, and the turned frame without the pack, recorded from the game
# without these pictures. A turned view reaches past the window. In the first
# battle the player's hall is going up there, its glow lying on its ground
# plate, and in the second the computer's own hall stands there.
TURNED_VIEWS = {
    "finished": ([HALL_NOTE, LODESTONE_NOTE],
                 "553183359e46bffb2cd20ee75511e23ed6e4f85bb879e8970b7d874a0a40e887"),
    "other owner": ([HALL_NOTE, LODESTONE_NOTE],
                    "90c2c0237076549ecf2ba260cfb623336e7d7983c5a143d3e266789a6ce9e5c5"),
}

# The same on a Mac, where it differs. A glow's pattern is measured by a length of three numbers,
# whose last bit Apple's C++ library rounds its own way: 453 pixels of the hall's glow are off, by
# at most 6 of a colour's 255 steps.
TURNED_ON_MAC = {"finished": "551ea3fa6597d5166a030b664ed55b086286f0e3218d8869fa38227dbccf69bc"}

# Each view's frame in Software without the pack, recorded as the ones above.
PROCESSOR_FRAMES = {
    "being built": "2331f8d5aadffbe0ce2e0fa0d0f4afa2ebefd97d64397780ee4285d2bbaf9264",
    "finished": "39aa74feabe56e1b84afb5793831af3dca435a4c40a25ef1ff1de98ba1e2f760",
    "damaged": "e41c6952a442b55b7a44d031e9a4f52e19db3c37d091fd043a8e1d23f3427012",
    "other owner": "8fa2366abb47d12d744d0406c2ccb6fc6b90bc1d2f563dde4bde7359b46ba347",
    OTHER_BUILT: "61d91cb2af7125613461258e62d52601af0d0f6ec3bdec0670dc806fee4f2146",
    OTHER_HURT: "d11f5f49bf1122075b3594f36e8fe62474898a16b8eec6a52f5b4a6b8b16358e",
    JUST_BEGUN: "9fd4e468bec575576f980577c72e2c4b97f9c0306633ad17f8ffe91c2ebf6c0f",
}


# Points of a turned frame, counted from where the report places the
# lodestone in the frame that is not turned. The view turns 12 degrees and
# tilts 2 about the middle of the battlefield, where the lodestone stands,
# so the squares held above it swing a little round it: the plain square's
# blocks, the owner's light and dark blocks, and ground only the squares'
# shadow reaches. Found in these frames.
TURNED_BODY_POINTS = ((-22, -33, 3), (-10, -35, 2), (-19, -21, 1), (-6, -23, 0))
TURNED_OWNER_POINTS = ((7, -33), (19, -35))
TURNED_SHADOW_POINTS = ((31, -22), (36, -20), (33, -12))


def view(command, name, pack, renderer="full-3d", body=BODY_BLOCKS, surfaces=True, turned=False):
    """Play one view's battle, with the pack or without. Returns its report, notes and frame."""
    terrain, display, moves, ticks, slot, fact, _, _ = {**VIEWS, **PROCESSOR_VIEWS}[name]
    return battle([*command, "--terrain", terrain, "--resolution", "640x480"],
                  f"{name}, {renderer}{', turned' if turned else ''}, {'with' if pack else 'without'} the pack"
                  f"{'' if surfaces else ', no surfaces'}", ticks,
                  dict(display, moves=moves, view_unit=slot), renderer, LODESTONE_AND_HALL if pack else None,
                  facts=(fact,), body=body, surfaces=surfaces, turned=turned)


def peak(command, name, pack, renderer):
    """Play one view's battle and return the most memory the game held, in KiB."""
    terrain, display, moves, ticks, slot, fact, _, _ = VIEWS[name]
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        user = home / "player"
        (user / "Graphics").mkdir(parents=True)
        if pack:
            write_pack(user, LODESTONE_AND_HALL)
        return measured_run(
            [*command, f"--renderer={renderer}", "--terrain", terrain, "--resolution", "640x480", "--match-ticks",
             str(ticks), "--user-folder", user, "--snapshot", home / "frame.ppm"], f"{name}, measured", home,
            dict(display, steps=[], moves=moves, view_unit=slot), 1, fact)[1]


def placed(report, slot):
    """Where the report says a unit's model stands in the frame, and its picture's box."""
    found = re.search(rf"^Model slot {slot} at (-?\d+),(-?\d+) layers (-?\d+),(-?\d+)\.\.(-?\d+),(-?\d+) ",
                      report, re.MULTILINE)
    if not found:
        sys.exit(f"The report places no model for slot {slot}\n{report}")
    return tuple(int(word) for word in found.groups())


def darker(shaded, plain, least=30):
    """Tells whether a pixel is the other one darkened: no channel brighter, and less light in all."""
    return all(a <= b for a, b in zip(shaded, plain)) and sum(shaded) + least <= sum(plain)


def nearest_block(colour):
    """The block of the plain picture a colour is nearest to."""
    return min(range(len(BODY_BLOCKS)),
               key=lambda block: sum((a - b) ** 2 for a, b in zip(colour, BODY_BLOCKS[block])))


def health(report, slot):
    """A unit's health when its battle ended."""
    found = re.search(rf"^FINAL slot {slot} \S+ .* health (\d+)$", report, re.MULTILINE)
    if not found:
        sys.exit(f"Slot {slot} did not live to the end\n{report}")
    return int(found[1])


def hold_memory(command, renderer, allowance):
    """Play the longest battle with the pack and without for the memory it takes.

    Where an allowance is given the pack takes no more than its KiB.
    """
    with ThreadPoolExecutor(max_workers=2) as pool:
        with_pack, without = pool.map(lambda pack: peak(command, "damaged", pack, renderer), (True, False))
    print(f"pack models: the damaged battle in {renderer} peaks at {with_pack} KiB with the pack and {without} KiB "
          "without")
    if allowance and with_pack > without + allowance:
        sys.exit(f"The pack takes more than {allowance} KiB")


def card(command, allowance):
    """Play every view both ways in Full 3D at once, then hold each frame to its rules."""
    runs = [(name, pack) for name in VIEWS for pack in (True, False)]
    with ThreadPoolExecutor(max_workers=len(runs)) as pool:
        results = dict(zip(runs, pool.map(lambda run: view(command, *run), runs)))
    hold_memory(command, "full-3d", allowance)
    failures = []
    shown = {}
    for name, (_, _, _, _, slot, _, said, base) in VIEWS.items():
        report, notes, frame = results[name, True]
        _, silent, plain = results[name, False]
        # Without the pack the game says nothing of one and draws what it drew.
        digest = hashlib.sha256(plain).hexdigest()
        if silent or digest != base:
            failures.append(f"{name}: without the pack the frame is {digest} with notes {silent}")
        if sorted(notes) != sorted(said):
            failures.append(f"{name}: the game said {notes}, not {said}")
        x, y, left, top, right, bottom = placed(report, slot)
        at = lambda point, picture=frame: ppm_pixel(picture, x + point[0], y + point[1])
        if name == "hall":
            # The hall is drawn as without the pack, over its whole picture.
            apart = sum(ppm_pixel(frame, across, down) != ppm_pixel(plain, across, down)
                        for down in range(max(top, 0), min(bottom, 430))
                        for across in range(max(left, 0), min(right, 512)))
            if apart:
                failures.append(f"hall: {apart} pixels of the hall differ with the pack installed")
            continue
        body = [at(point) for point in BODY_POINTS]
        owner = [at(point) for point in OWNER_POINTS]
        shadow = [at(point) for point in SHADOW_POINTS]
        ground = [at(point, plain) for point in SHADOW_POINTS]
        shown[name] = (body, owner, shadow)
        if not all(darker(*pair) for pair in zip(shadow, ground)):
            failures.append(f"{name}: no shadow of the squares at {SHADOW_POINTS}: {shadow} over {ground}")
        if name == "being built":
            continue
        for (_, _, block), colour in zip(BODY_POINTS, body):
            if nearest_block(colour) != block:
                failures.append(f"{name}: {colour} is not block {block} of the pack's picture")
        # A mark is lit as the plain square is, so the shown one is the
        # colour of its block there, and the hidden one's block shows nowhere
        # at its place.
        first, second = (body[[block for _, _, block in BODY_POINTS].index(MARKS[piece][1])]
                         for piece in ("tarlode", "tarlode_off"))
        if at(SHOWN_MARK) != first or at(HIDDEN_MARK) == second:
            failures.append(f"{name}: the shown piece's mark is {at(SHOWN_MARK)} for {first}, and "
                            f"the hidden piece's place {at(HIDDEN_MARK)} beside {second}")
        seat = int(re.search(r"Viewing seat (\d+),", report)[1])
        if tuple(owner) != OWNER_SHADES[seat]:
            failures.append(f"{name}: the owner's square shows {owner}, not {OWNER_SHADES[seat]}")
    if failures:
        sys.exit("\n".join(failures))
    built, done, hurt, other = (shown[name]
                                for name in ("being built", "finished", "damaged", "other owner"))
    # While it is built the glow lies over the squares and their shadow is
    # still fading in.
    plain_built = results["being built", False][2]
    x, y = placed(results["being built", True][0], 131)[:2]
    for point, glowing, finished in zip((*BODY_POINTS, *OWNER_POINTS), built[0] + built[1], done[0] + done[1]):
        if glowing in (finished, ppm_pixel(plain_built, x + point[0], y + point[1])):
            sys.exit(f"being built: no glow over the squares at {point[:2]}: {glowing}")
    if not all(sum(early) > sum(late) for early, late in zip(built[2], done[2])):
        sys.exit(f"being built: the squares' shadow is as dark as when finished: {built[2]}, {done[2]}")
    # The owner's square follows the owner, and the plain square does not.
    if other[0] != done[0] or set(other[1]) & set(done[1]):
        sys.exit(f"The two owners' lodestones show {done[:2]} and {other[:2]}")
    # The raid has hurt the lodestone, and it is drawn as before.
    full, left = (health(results[name, True][0], 131) for name in ("finished", "damaged"))
    if not 0 < left < full or hurt != done:
        sys.exit(f"damaged: health {left} of {full}, showing {hurt} for {done}")
    print(f"pack models: built, finished at {full}, damaged at {left}; owners {done[1]} and {other[1]}; "
          f"shadow {done[2]}")


# A channel of a colour the processor draws is this near the card's at most:
# it takes the nearest of the game's own colours, and lights by its table.
PROCESSOR_LEVELS = 48

# How far from where a lodestone stands its picture, the pack's squares and
# either model's shadow reach, in columns and rows.
REACH = (-34, -62, 46, 28)


def near(colour, other):
    """Tells whether every channel of a colour is near another's, as the processor's is to the card's."""
    return all(abs(a - b) <= PROCESSOR_LEVELS for a, b in zip(colour, other))


def apart(frame, plain):
    """The pixels two frames differ at."""
    header = len(plain) - 640 * 480 * 3
    if len(frame) != len(plain) or frame[:header] != plain[:header]:
        sys.exit("two frames of one battle have not one size")
    return {((at - header) // 3 % 640, (at - header) // 3 // 640)
            for at in range(header, len(plain)) if frame[at] != plain[at]}


def processor(command, allowance):
    """Play the lodestones' views in Software and in Hardware 2D, and hold each frame to its rules."""
    views = [*(name for name in VIEWS if name != "hall"), *PROCESSOR_VIEWS]
    runs = [(name, pack, renderer) for name in views
            for pack, renderer in ((True, "software"), (False, "software"), (True, "hardware-2d"))]
    with ThreadPoolExecutor(max_workers=len(runs)) as pool:
        results = dict(zip(runs, pool.map(lambda run: view(command, *run), runs)))
    hold_memory(command, "software", allowance)
    failures = []
    shown = {}
    for name in views:
        slot, said = ({**VIEWS, **PROCESSOR_VIEWS}[name][field] for field in (4, 6))
        report, notes, frame = results[name, True, "software"]
        _, silent, plain = results[name, False, "software"]
        _, second_notes, second = results[name, True, "hardware-2d"]
        if silent or sorted(notes) != sorted(said) or sorted(second_notes) != sorted(said):
            failures.append(f"{name}: the game said {notes}, {second_notes} and without the pack {silent}")
        digest = hashlib.sha256(plain).hexdigest()
        if digest != PROCESSOR_FRAMES[name]:
            failures.append(f"{name}: without the pack the frame is {digest}")
        if second != frame:
            failures.append(f"{name}: Hardware 2D's picture is not Software's")
        # Every lodestone of the frame is the pack's, and nothing else is.
        lodestones = re.findall(r"^FINAL slot (\d+) tarlode ", report, re.MULTILINE)
        places = [(int(x), int(y)) for each, x, y in re.findall(
            r"^Model slot (\d+) at (-?\d+),(-?\d+) ", report, re.MULTILINE) if each in lodestones]
        differing = apart(frame, plain)
        outside = [(x, y) for x, y in differing if not any(
            left <= x - at_x <= right and top <= y - at_y <= bottom
            for at_x, at_y in places for left, top, right, bottom in (REACH,))]
        if not differing or outside:
            failures.append(f"{name}: of {len(differing)} pixels the pack changes, {len(outside)} are away from the "
                            f"lodestones at {places}: {sorted(outside)[:5]}")
        x, y = placed(report, slot)[:2]
        at = lambda point, picture=frame: ppm_pixel(picture, x + point[0], y + point[1])
        body = [at(point) for point in BODY_POINTS]
        owner = [at(point) for point in OWNER_POINTS]
        shadow = [at(point) for point in SHADOW_POINTS]
        ground = [at(point, plain) for point in SHADOW_POINTS]
        bare = [at(point, plain) for point in (*BODY_POINTS, *OWNER_POINTS)]
        shown[name] = (body, owner, shadow, bare)
        if name == JUST_BEGUN:
            # It casts no shadow yet, and the glow is laid over the ground.
            if any(glow == without for glow, without in zip(body + owner, bare)):
                failures.append(f"{name}: no glow where the squares will stand: {body + owner} over {bare}")
            continue
        # A shadow that is still fading in darkens the ground by less.
        growing = name in ("being built", OTHER_BUILT)
        if not all(darker(*pair, 15 if growing else 30) for pair in zip(shadow, ground)):
            failures.append(f"{name}: no shadow of the squares at {SHADOW_POINTS}: {shadow} over {ground}")
        if growing:
            continue
        for (_, _, block), colour in zip(BODY_POINTS, body):
            if nearest_block(colour) != block:
                failures.append(f"{name}: {colour} is not block {block} of the pack's picture")
        first, second_block = (body[[block for _, _, block in BODY_POINTS].index(MARKS[piece][1])]
                               for piece in ("tarlode", "tarlode_off"))
        if at(SHOWN_MARK) != first or at(HIDDEN_MARK) == second_block:
            failures.append(f"{name}: the shown piece's mark is {at(SHOWN_MARK)} for {first}, and "
                            f"the hidden piece's place {at(HIDDEN_MARK)} beside {second_block}")
        seat = int(re.search(r"Viewing seat (\d+),", report)[1])
        if not all(near(*pair) for pair in zip(owner, OWNER_SHADES[seat])):
            failures.append(f"{name}: the owner's square shows {owner}, far from {OWNER_SHADES[seat]}")
    if failures:
        sys.exit("\n".join(failures))
    built, done, hurt, other, other_built, other_hurt, _ = (shown[name] for name in views)
    for name, early, late in (("being built", built, done), (OTHER_BUILT, other_built, other)):
        for point, glowing, finished, without in zip((*BODY_POINTS, *OWNER_POINTS), early[0] + early[1],
                                                     late[0] + late[1], early[3]):
            if glowing in (finished, without):
                sys.exit(f"{name}: no glow over the squares at {point[:2]}: {glowing}")
        if not all(sum(fading) > sum(dark) for fading, dark in zip(early[2], late[2])):
            sys.exit(f"{name}: the squares' shadow is as dark as when finished: {early[2]}, {late[2]}")
    if other[0] != done[0] or set(other[1]) & set(done[1]):
        sys.exit(f"The two owners' lodestones show {done[:2]} and {other[:2]}")
    for before, name, slot, whole, struck in (("finished", "damaged", 131, done, hurt),
                                              ("other owner", OTHER_HURT, 299, other, other_hurt)):
        full, left = (health(results[each, True, "software"][0], slot) for each in (before, name))
        if not 0 < left < full or struck[:3] != whole[:3]:
            sys.exit(f"{name}: health {left} of {full}, showing {struck} for {whole}")
    print(f"pack models by the processor: built, finished and damaged; body {done[0]}; "
          f"owners {done[1]} and {other[1]}; shadow {done[2]}")


# The most a pixel of a pack's model in Full 3D's default view may lie from
# Software's, by the largest of its three channel differences: on average, for
# 95 of 100 pixels and for 99.
MOST_MEAN, MOST_OF_95, MOST_OF_99 = 16, 32, 48

# The insides of the plain square's blocks, in columns and rows as BODY_POINTS
# are: no pixel lies on a line between two blocks, where the renderers may
# round to texels of different ones.
BRIGHT_INSIDES = tuple((x + across, y + down) for x, y, _ in BODY_POINTS
                       for down in range(-2, 3) for across in range(-3, 4))


def bright(command):
    """The pack's bright colours, in the light, are in Full 3D what they are in Software."""
    renderers = ("full-3d", "software")
    with ThreadPoolExecutor(max_workers=len(renderers)) as pool:
        results = list(pool.map(lambda renderer: view(command, "finished", True, renderer, BRIGHT_BLOCKS), renderers))
    places = {placed(report, 131)[:2] for report, _, _ in results}
    if len(places) != 1:
        sys.exit(f"bright: the lodestone stands at {places}")
    (x, y), = places
    colours = [[ppm_pixel(frame, x + across, y + down) for across, down in BRIGHT_INSIDES] for _, _, frame in results]
    differences = sorted(max(abs(a - b) for a, b in zip(*pair)) for pair in zip(*colours))
    count = len(differences)
    mean, of_95, of_99 = sum(differences) / count, differences[count * 95 // 100], differences[count * 99 // 100]
    middles = [[ppm_pixel(frame, x + across, y + down) for across, down, _ in BODY_POINTS] for _, _, frame in results]
    print(f"pack models: bright blocks {middles[0]} in Full 3D and {middles[1]} in Software; the largest channel "
          f"difference: mean {mean:.1f}, 95% within {of_95}, 99% within {of_99}")
    if mean > MOST_MEAN or of_95 > MOST_OF_95 or of_99 > MOST_OF_99:
        sys.exit("bright: Full 3D's bright colours are not Software's")


# The pieces of the zombie, as the game's files name them.
ZOMBIE = ("targround", "hip", "torso", "ruparm", "rarm", "rhand", "emitwpnR", "rhand_10", "luparm", "larm", "lhand",
          "emitwpnL", "lhand_10", "neck", "head", "head_5", "emitbloodL1", "emitbloodL2", "emitbloodR1",
          "emitbloodR2", "rupleg", "rleg", "rfoot", "emitwakeR", "lupleg", "lleg", "lfoot", "emitwakeL")
# A zombie of the computer's walks to Emen, and is struck between these ticks.
ALIVE, FROZEN = 190, 250
WALKER = 265
# The two shades of its owner's square, light then dark, in the campaign's
# colours for the computer's army: measured from Full 3D's frame.
WALKER_SHADES = ((198, 40, 8), (99, 0, 0))

# The zombie turns as it walks, so its two squares lie over its first piece's
# own upright line, the owner's above the plain one: whichever way it faces,
# their middles are these rows above where it stands.
BODY_HEIGHT, OWNER_HEIGHT = 80.0, 128.0
BODY_MIDDLE, OWNER_MIDDLE = -40, -64
# How far around the middle a square reaches however it is turned.
INSIDE = 5


ZOMBIE_MODEL = {"tarzom": (ZOMBIE, (level(BODY_HEIGHT), level(OWNER_HEIGHT)))}

# What a mod changes of the archers' weapon: a line of sight that freezes, or
# arrows that explode and leave nothing whole.
BALLISTIC = rb"(?m)^\ttype = Ballistic;"
FREEZING = ((BALLISTIC, b"\ttype = line of sight;\r\n\tsubtype = turntofrozen;"),)
EXPLODING = ((BALLISTIC, b"\ttype = Ballistic;\r\n\tdamagetype = explosion;"),
             (rb"(?m)^\t\tdefault = 213;", b"\t\tdefault = 21300;"))


def changed_unit(tool, folder, unit, changes):
    """A mod folder in which some lines of a unit's file are changed."""
    install = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    empty, stock = folder / "empty", folder / f"{unit}.fbi"
    empty.mkdir(parents=True)
    subprocess.run([tool, "asset-extract", empty, f"units/{unit}.fbi", stock, *archives(install)],
                   capture_output=True, timeout=120, check=True)
    text = stock.read_bytes()
    for line, changed in changes:
        text, count = re.subn(line, changed, text)
        if count != 1:
            sys.exit(f"{unit}.fbi has {count} lines {line!r}, not one")
    (folder / "mod" / "units").mkdir(parents=True)
    (folder / "mod" / "units" / f"{unit}.fbi").write_bytes(text)
    return folder / "mod"


def chapter(command, mod, ticks, renderer, pack):
    """Play the first chapter with a mod, and the zombie's pack or none, and look at Emen.

    Emen walks to where the archers' range ends, and the zombie that meets
    him there is struck.
    """
    display = dict(view_unit=72, moves=[dict(tick=1, slot=72, x=81, z=156)])
    return battle([*command, "--mod-dir", str(mod)],
                  f"chapter 1 at {ticks}, {renderer}, {'with' if pack else 'without'} the pack", ticks, display,
                  renderer, ZOMBIE_MODEL if pack else None, darien_steps(),
                  ("Book of Darien, chapter 1: All Hell Broken Loose",))


def middle(frame, x, y):
    """The pixels well inside a square, by row, whichever way it is turned."""
    return [ppm_pixel(frame, x + across, y + down)
            for down in range(-INSIDE, INSIDE + 1) for across in range(-INSIDE, INSIDE + 1)]


# The fewest pixels of the turned frame each block of the plain picture fills.
TURNED_BLOCK_PIXELS = 20


def turned(command):
    """With the camera turned each owner's finished lodestone is drawn with the pack's own pictures."""
    runs = [(name, pack, True) for name in TURNED_VIEWS for pack in (True, False)]
    runs.append(("finished", True, False))
    with ThreadPoolExecutor(max_workers=len(runs)) as pool:
        results = dict(zip(runs, pool.map(
            lambda run: view(command, run[0], run[1], surfaces=run[2], turned=True), runs)))
    failures = []
    shown = {}
    for name, (said, base) in TURNED_VIEWS.items():
        slot = VIEWS[name][4]
        report, notes, frame = results[name, True, True]
        _, silent, plain = results[name, False, True]
        # Without the pack the turned frame is the one the game drew before.
        if sys.platform == "darwin":
            base = TURNED_ON_MAC.get(name, base)
        digest = hashlib.sha256(plain).hexdigest()
        # A turned view's places come from the C library's sines, whose last bit is
        # Windows' own, so a glow's texels there differ a little from the recorded ones.
        if silent or digest != base and os.name != "nt":
            failures.append(f"{name}, turned: without the pack the frame is {digest} with notes {silent}")
        if sorted(notes) != sorted(said):
            failures.append(f"{name}, turned: the game said {notes}, not {said}")
        x, y = placed(report, slot)[:2]
        at = lambda point, picture=frame: ppm_pixel(picture, x + point[0], y + point[1])
        body = [at(point) for point in TURNED_BODY_POINTS]
        owner = [at(point) for point in TURNED_OWNER_POINTS]
        shadow = [at(point) for point in TURNED_SHADOW_POINTS]
        ground = [at(point, plain) for point in TURNED_SHADOW_POINTS]
        shown[name] = (body, owner, shadow)
        # The turned view lights no face of the pack's model, so each block
        # is the picture's own colour.
        for (_, _, block), colour in zip(TURNED_BODY_POINTS, body):
            if colour != BODY_BLOCKS[block]:
                failures.append(f"{name}, turned: {colour} is not block {block} of the pack's picture, "
                                f"{BODY_BLOCKS[block]}")
        seat = int(re.search(r"Viewing seat (\d+),", report)[1])
        if tuple(owner) != OWNER_SHADES[seat]:
            failures.append(f"{name}, turned: the owner's square shows {owner}, not {OWNER_SHADES[seat]}")
        if not all(darker(*pair) for pair in zip(shadow, ground)):
            failures.append(f"{name}, turned: no shadow of the squares at {TURNED_SHADOW_POINTS}: "
                            f"{shadow} over {ground}")
    # A pack that names no pictures for the lodestone shows none of the plain one's blocks.
    _, notes, without = results["finished", True, False]
    if sorted(notes) != sorted(TURNED_VIEWS["finished"][0]):
        failures.append(f"finished, turned, no surfaces: the game said {notes}")
    with_pictures, shipped = (results["finished", pack, True][2] for pack in (True, False))
    if shipped in (with_pictures, without):
        failures.append("turned: the pack's lodestone is not drawn")
    texels = (frame.split(b"\n", 3)[3] for frame in (with_pictures, without))
    pictured, bare = (Counter(zip(body[0::3], body[1::3], body[2::3])) for body in texels)
    counts = [(pictured[block], bare[block]) for block in BODY_BLOCKS]
    if any(own < TURNED_BLOCK_PIXELS or other for own, other in counts):
        failures.append(f"turned: the plain picture's blocks show in {counts} pixels with the pack's pictures and "
                        f"without; most new colours: {(pictured - bare).most_common(12)}")
    if failures:
        sys.exit("\n".join(failures))
    done, other = shown["finished"], shown["other owner"]
    # Turned too, the owner's square follows the owner and the plain one does not.
    if other[0] != done[0] or set(other[1]) & set(done[1]):
        sys.exit(f"Turned, the two owners' lodestones show {done[:2]} and {other[:2]}")
    print(f"pack models, turned: owners {done[1]} and {other[1]}; shadow {done[2]} and {other[2]}")


def hold_statue(report, frame, plain):
    """Hold the frozen zombie of a frame to the ice's picture.

    Both squares show one picture, the ice's: every colour of it is one the
    statue of the game's own model shows, in the frame without the pack.
    """
    statues = re.findall(r"^Feature model \d+ at (-?\d+),(-?\d+) layers (-?\d+),(-?\d+)\.\.(-?\d+),(-?\d+) ",
                         report, re.MULTILINE)
    if len(statues) != 1 or re.search(rf"^Model slot {WALKER} ", report, re.MULTILINE):
        sys.exit(f"frozen: not one statue in the zombie's place: {statues}\n{report}")
    x, y, left, top, right, bottom = (int(word) for word in statues[0])
    body, owner = (middle(frame, x, y + rows) for rows in (BODY_MIDDLE, OWNER_MIDDLE))
    own = {ppm_pixel(plain, across, down) for across in range(left, right) for down in range(top, bottom)
           if ppm_pixel(plain, across, down) != ppm_pixel(frame, across, down)}
    if body != owner or len(set(body)) < 2 or not set(body) <= own:
        sys.exit(f"frozen: the squares show {set(body)} and {set(owner)}, and the game's own statue {own}")
    print(f"pack models in the ice: {len(set(body))} colours of the ice on both squares at {x},{y}")


def ice(command):
    """A zombie drawn from the pack's model is drawn from it in the ice too, under the ice's own picture."""
    tool, *command = command
    with tempfile.TemporaryDirectory() as folder:
        mod = changed_unit(tool, Path(folder), "ARAARCH", FREEZING)
        runs = [*((ticks, renderer, True) for ticks in (ALIVE, FROZEN) for renderer in ("software", "hardware-2d")),
                (FROZEN, "software", False)]
        with ThreadPoolExecutor(max_workers=len(runs)) as pool:
            results = dict(zip(runs, pool.map(lambda run: chapter(command, mod, *run), runs)))
    for ticks in (ALIVE, FROZEN):
        if results[ticks, "software", True][2] != results[ticks, "hardware-2d", True][2]:
            sys.exit(f"ice at {ticks}: Hardware 2D's picture is not Software's")
    # Alive it shows the pack's four blocks, and its owner's two shades.
    report, _, frame = results[ALIVE, "software", True]
    x, y = placed(report, WALKER)[:2]
    body, owner = (set(middle(frame, x, y + rows)) for rows in (BODY_MIDDLE, OWNER_MIDDLE))
    if len(body) != 4 or {nearest_block(colour) for colour in body} != {0, 1, 2, 3}:
        sys.exit(f"alive: the plain square shows {body}")
    if len(owner) != 2 or not all(near(*pair) for pair in zip(sorted(owner, reverse=True), WALKER_SHADES)):
        sys.exit(f"alive: the owner's square shows {owner}, far from {WALKER_SHADES}")
    report, _, frame = results[FROZEN, "software", True]
    hold_statue(report, frame, results[FROZEN, "software", False][2])


# The archers' exploding arrows throw the zombie's limbs, and at this tick
# they are in the air and it is gone.
THROWN = 220

# Where the player holds the lodestone about to be placed, and where it is
# held to see the ground there. No sacred site is near either.
HELD, ASIDE = (300, 260), (420, 330)
# The points of the squares that the mark of a refused site leaves free, and
# the block or the owner's shade of each.
HELD_BODY = tuple(point for point in BODY_POINTS if point[0] == -20)
HELD_OWNER = (OWNER_POINTS[1], OWNER_SHADES[0][1])
# A preview is half see-through: half its colour and half the ground's, each
# rounded down, so what the two give back is up to two levels short.
HALVING = 2


def held(command, at):
    """Play until the player has picked the lodestone from the build menu and holds it at a point."""
    steps = [dict(frame=frame, events=events)
             for frame, events in ((3, click(256, 185)), (6, click(96, 405)), (9, click(*at)[:1]))]
    return battle([*command, "--terrain", "Mud Fern Lakes", "--resolution", "640x480"],
                  f"lodestone held at {at}", 20, dict(LAKES, steps=steps),
                  "full-3d", LODESTONE_AND_HALL,
                  facts=("Place tarlode from slot 54", f"Build preview tarlode at {at[0]},{at[1]} "))


def scenes(command):
    """Hold Full 3D's pictures of a statue, a lodestone about to be placed and thrown pieces to their rules."""
    tool, *command = command
    with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(max_workers=6) as pool:
        frozen = changed_unit(tool, Path(folder) / "frozen", "ARAARCH", FREEZING)
        blown = changed_unit(tool, Path(folder) / "blown", "ARAARCH", EXPLODING)
        runs = [pool.submit(chapter, command, mod, ticks, "full-3d", pack)
                for mod, ticks in ((frozen, FROZEN), (blown, THROWN)) for pack in (True, False)]
        runs += [pool.submit(held, command, at) for at in (HELD, ASIDE)]
        statue, own_statue, thrown, own_thrown, preview, ground = (run.result() for run in runs)
    hold_statue(statue[0], statue[2], own_statue[2])
    # The pieces an explosion throws are the game's own, though the pack
    # gives the zombie a model.
    pieces = re.findall(r"^Flying piece TARZOM at .*$", thrown[0], re.MULTILINE)
    if not pieces or re.search(rf"^Model slot {WALKER} ", thrown[0], re.MULTILINE):
        sys.exit(f"thrown: the zombie is not in pieces: {pieces}\n{thrown[0]}")
    differing = apart(thrown[2], own_thrown[2])
    if thrown[1] or differing:
        sys.exit(f"thrown: the game said {thrown[1]}, and {len(differing)} pixels differ with the pack")
    # The lodestone about to be placed is the pack's, over the ground there.
    if preview[1] != [LODESTONE_NOTE]:
        sys.exit(f"held: the game said {preview[1]}")
    shown = {}
    for point in (*(point[:2] for point in HELD_BODY), HELD_OWNER[0]):
        mixed, under = (ppm_pixel(frame, HELD[0] + point[0], HELD[1] + point[1])
                        for frame in (preview[2], ground[2]))
        shown[point] = tuple(2 * a - b for a, b in zip(mixed, under))
    for x, y, block in HELD_BODY:
        if nearest_block(shown[x, y]) != block:
            sys.exit(f"held: {shown[x, y]} at {x},{y} is not block {block} of the pack's picture")
    point, shade = HELD_OWNER
    if any(abs(a - b) > HALVING for a, b in zip(shown[point], shade)):
        sys.exit(f"held: the owner's square shows {shown[point]}, not {shade}")
    print(f"pack models: {len(pieces)} thrown pieces are the game's own; a lodestone about to be placed shows {shown}")


def record(command):
    """Print each view's frame without the pack, to record from an earlier game."""
    for name in (*VIEWS, *PROCESSOR_VIEWS):
        for renderer in ("full-3d", "software"):
            print(name, renderer, hashlib.sha256(view(command, name, False, renderer)[2]).hexdigest())
    for name in TURNED_VIEWS:
        print(name, "turned", hashlib.sha256(view(command, name, False, turned=True)[2]).hexdigest())


if __name__ == "__main__":
    mode, *arguments = sys.argv[1:]
    allowed = 0
    if arguments[0] == "--pack-memory":
        allowed, arguments = int(arguments[1]), arguments[2:]
    if mode in ("card", "processor"):
        {"card": card, "processor": processor}[mode](arguments, allowed)
    else:
        {"turned": turned, "ice": ice, "scenes": scenes, "bright": bright, "--record": record}[mode](arguments)
