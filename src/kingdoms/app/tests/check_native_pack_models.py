#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A Kingdoms battle in Full 3D draws a unit from an installed pack's model.

Usage: check_native_pack_models.py [--pack-memory KIB] GAME [ARGUMENT...]

The check writes a small graphics pack into the player's Graphics folder. It
is drawn here: nothing in it is read from a game. The pack names two models.

The lodestone's is two level squares held high above its first piece, 24 map
pixels across. One takes a picture of four blocks of one colour each. The
other takes a picture of two greys in the colour of the unit's owner. Two
more pieces, of which the lodestone's script shows one and hides the other,
carry a small square each, and the last piece is one small triangle.

The hall's model has one node, which is no piece of the hall, so the hall is
drawn as the game draws it and the log names the pieces.

Two battles are played, each with the pack and without it. In the first the
player builds a lodestone and a hall, and a raid reaches the lodestone: the
lodestone is seen while it is built, finished and damaged, and the hall
finished. In the second the computer, the other owner, has a lodestone.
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
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from battle_steps import check, native_offline, ppm_pixel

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


def model(pieces, squares):
    """A glTF binary with one node for each piece.

    With `squares`, the first piece carries the two squares and each piece
    named in MARKS a mark of its own.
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
            meshes.append({"primitives": [triangles(*square(-CENTRE), 0),
                                          triangles(*square(CENTRE), 1)]})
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


MANIFEST = f"""oagfx: 1
id: {PACK}
name: Pack models check
version: "1.0"
author:
  name: The Open Annihilation Authors
description: Two models drawn for one check.
priority: 10
licence: GPL-3.0-only. Original work of the Open Annihilation Authors.
supportedGames: [kingdoms]
assets:
  - original: objects3d/tarlode.3do
    file: objects3d/tarlode.glb
    role: model
    surfaces:
      - material: body
        texture: {PACK}/body
      - material: owner
        texture: {PACK}/owner
        owner-colour: true
  - original: objects3d/tarhell.3do
    file: objects3d/tarhell.glb
    role: model
  - original: {PACK}/body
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


def write_pack(user, lodestone=LODESTONE, hall=("no-piece-of-the-hall",)):
    """Write the pack into the player's Graphics folder."""
    root = Path(user) / "Graphics" / PACK
    (root / "objects3d").mkdir(parents=True)
    (root / "textures").mkdir()
    (root / "oagfx.yaml").write_text(MANIFEST, encoding="utf-8")
    (root / "objects3d" / "tarlode.glb").write_bytes(model(lodestone, True))
    (root / "objects3d" / "tarhell.glb").write_bytes(model(hall, False))
    (root / "textures" / "body.rgba").write_bytes(blocks(BODY_BLOCKS, 2))
    (root / "textures" / "owner.rgba").write_bytes(blocks(OWNER_BLOCKS, 2))


def battle(command, name, ticks, display, terrain, pack, lodestone=LODESTONE, facts=()):
    """Run one battle to a tick in Full 3D. Returns its report, its notes and its picture."""
    with tempfile.TemporaryDirectory() as folder:
        user = Path(folder) / "player"
        (user / "Graphics").mkdir(parents=True)
        if pack:
            write_pack(user, lodestone)
        pictures, notes = [], []
        report = check([*command, "--renderer=full-3d", "--terrain", terrain, "--resolution", "640x480",
                        "--match-ticks", str(ticks)], name, [None], None,
                       "Renderer: full-3d (SDL software card executor)", f"Ticks run: {ticks} of {ticks}.",
                       *facts, display=display, snapshot=True, pictures=pictures, notes=notes,
                       extra=("--user-folder", str(user)), timeout=240)
        return report, notes, pictures[0]


# What the game says of the pack: the lodestone is drawn from it, and the
# hall, whose model has none of its pieces, is not.
SAID = f"open-annihilation: graphics pack {PACK}: objects3d/"
# The start of the one line that says what the packs hold: this one's two models.
HELD = "open-annihilation: graphics packs for full-3d: 2 models of "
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
                    "e323846c1f8924aa915b728602c3031d240e59d9fdf750e14cdd88ee5751dab3"),
    "finished": ("Mud Fern Lakes", LAKES, LAKES_MOVES, 2500, 131,
                 "Viewing seat 0, slot 131, build remaining 0.", [HALL_NOTE, LODESTONE_NOTE],
                 "553ca6288751bb5c26a96f5bd14cf2de9154a97a17720f213e1ffdd6bdbb335c"),
    "damaged": ("Mud Fern Lakes", LAKES, LAKES_MOVES, 11500, 131,
                "Viewing seat 0, slot 131, build remaining 0.", [HALL_NOTE, LODESTONE_NOTE],
                "901081d7a69b8cfb0ce28ae75e4b2fa44187dbb261a5f14863fbf30537cb88d0"),
    "hall": ("Mud Fern Lakes", LAKES, LAKES_MOVES, 2500, 30,
             "Viewing seat 0, slot 30, build remaining 0.", [HALL_NOTE, LODESTONE_NOTE],
             "5d7fd1d75bd3f1c332cab149ca91ea61a5d195329c45163569d056c041d7f365"),
    "other owner": ("Inner Circle", CIRCLE, CIRCLE_MOVES, 3000, 299,
                    "Viewing seat 1, slot 299, build remaining 0.", [LODESTONE_NOTE],
                    "159c9d4ad5bc03112bcb03f8ac6465bb1795c1d52e1403d1d0db9d71689f5d01"),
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

# The two shades of the owner's square for each owner, light then dark, as
# the game's team pictures colour them: measured from these frames.
OWNER_SHADES = {0: ((165, 195, 255), (57, 81, 132)), 1: ((255, 73, 0), (148, 0, 0))}


def view(command, name, pack):
    """Play one view's battle, with the pack or without. Returns its report, notes and frame."""
    terrain, display, moves, ticks, slot, fact, _, _ = VIEWS[name]
    return battle(command, f"{name}, {'with' if pack else 'without'} the pack", ticks,
                  dict(display, moves=moves, view_unit=slot), terrain, pack, facts=(fact,))


def peak(command, name, pack):
    """Play one view's battle and return the most memory the game held, in KiB."""
    terrain, display, moves, ticks, slot, fact, _, _ = VIEWS[name]
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        user = home / "player"
        (user / "Graphics").mkdir(parents=True)
        if pack:
            write_pack(user)
        inputs = home / "events.json"
        inputs.write_text(json.dumps(dict(display, steps=[], moves=moves, view_unit=slot)),
                          encoding="utf-8")
        output = home / "report.txt"
        with output.open("wb") as report_file:
            child = subprocess.Popen(
                [*command, "--renderer=full-3d", "--terrain", terrain, "--resolution", "640x480",
                 "--match-ticks", str(ticks), "--user-folder", user, "--preferences-file",
                 native_offline.ensure(home / "preferences.conf"), "--frames", "1",
                 "--input-events", inputs, "--snapshot", home / "frame.ppm"],
                env=dict(os.environ, HOME=folder, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
                stdout=report_file, stderr=subprocess.DEVNULL)
            _, status, usage = os.wait4(child.pid, 0)
        report = output.read_bytes().decode("cp1252", errors="replace")
        if os.waitstatus_to_exitcode(status) or fact not in report:
            sys.exit(f"{name}, measured, exited {os.waitstatus_to_exitcode(status)}\n{report}")
        return usage.ru_maxrss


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


def main(command, allowance):
    """Play every view both ways at once, then hold each frame to its rules.

    The longest battle is played twice more for the memory it takes with the
    pack and without: no more than `allowance` KiB apart, where one is given.
    """
    runs = [(name, pack) for name in VIEWS for pack in (True, False)]
    with ThreadPoolExecutor(max_workers=len(runs) + 2) as pool:
        held = [pool.submit(peak, command, "damaged", pack) for pack in (True, False)]
        results = dict(zip(runs, pool.map(lambda run: view(command, *run), runs)))
        with_pack, without = (run.result() for run in held)
    print(f"pack models: the damaged battle peaks at {with_pack} KiB with the pack and {without} KiB "
          "without")
    if allowance and with_pack > without + allowance:
        sys.exit(f"The pack takes more than {allowance} KiB")
    failures = []
    shown = {}
    for name, (_, _, _, _, slot, _, said, base) in VIEWS.items():
        report, notes, frame = results[name, True]
        _, silent, plain = results[name, False]
        # Without the pack the game says nothing of one and draws what it drew.
        digest = hashlib.sha256(plain).hexdigest()
        if silent or digest != base:
            failures.append(f"{name}: without the pack the frame is {digest} with notes {silent}")
        about = [note for note in notes if not note.startswith(HELD)]
        if len(notes) != len(about) + 1 or sorted(about) != sorted(said):
            failures.append(f"{name}: the game said {notes}, not {HELD!r} once and {said}")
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


def record(command):
    """Print each view's frame without the pack, to record from an earlier game."""
    for name in VIEWS:
        print(name, hashlib.sha256(view(command, name, False)[2]).hexdigest())


if __name__ == "__main__":
    if sys.argv[1] == "--record":
        record(sys.argv[2:])
    elif sys.argv[1] == "--pack-memory":
        main(sys.argv[3:], int(sys.argv[2]))
    else:
        main(sys.argv[1:], 0)
