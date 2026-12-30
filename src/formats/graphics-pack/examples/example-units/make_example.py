#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Draw the example pack's pictures and model.

The pictures are 64 by 64, raw, with no header: red, green, blue, alpha,
one byte each, rows from top to bottom. The colours, the border, the cross
and the panels come from the pixel's place and a seed. Nothing is read
from a game.

The model is a glTF 2.0 binary. Each node is named for one piece of the
commander. The torso's node is two squares 24 map pixels across, level with
the ground, one in each of the model's two materials; every other node is one
small triangle. The positions are invented here.

The model has two pictures of its own. The body's is four blocks of one
colour each. The owner's is two blocks of grey, a dark one and a light one:
the game draws each in a shade of the colour of the unit's owner.
"""

import json
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent
EDGE = 64

# One picture for one real face-texture sequence, and a seed of its own.
PICTURES = (
    ("armpanel3", 1),
    ("corve01b", 2),
    ("armpanel2", 3),
    ("armpanel1", 4),
    ("graynoise3", 5),
)

# Piece names of the commander, one node each.
PIECES = (
    "ground",
    "pelvis",
    "lthigh",
    "lleg",
    "rthigh",
    "rleg",
    "torso",
    "ruparm",
    "biggun",
    "rbigflash",
    "luparm",
    "nanolath",
    "lfirept",
    "nanospray",
    "head",
)


# The piece that carries the two squares.
SQUARE_PIECE = "torso"

# Half the side of a square, and how far its centre lies from the piece's
# origin along x: the body's square on one side, the owner's on the other.
SQUARE_HALF_SIDE = 12.0
SQUARE_CENTRE = 14.0

# The model's materials, in the order the file lists them.
BODY_MATERIAL = 0
OWNER_MATERIAL = 1
MATERIALS = ("body", "owner")

# The four blocks of the body's picture: top left, top right, bottom left
# and bottom right.
BODY_BLOCKS = (
    (200, 48, 40),
    (48, 176, 64),
    (56, 72, 208),
    (232, 192, 48),
)

# The two blocks of the owner's picture, left and right.
OWNER_BLOCKS = (
    (96, 96, 96),
    (224, 224, 224),
)


def channel(value):
    return value % 256


def colour_of(x, y, seed):
    """One pixel. A grey result is nudged so it is not a palette grey."""
    if x < 3 or y < 3 or x >= EDGE - 3 or y >= EDGE - 3:
        red, green, blue = 16, 18, 22
    elif abs(x - EDGE // 2) <= 1 or abs(y - EDGE // 2) <= 1:
        red, green, blue = 230, 190, 40
    elif ((x // 8) + (y // 8) + seed) % 2 == 0:
        red = channel(40 + seed * 37 + x * 3)
        green = channel(20 + seed * 19 + y * 5)
        blue = channel(80 + seed * 11 + x)
    else:
        red = channel(10 + seed * 23)
        green = channel(100 + y * 2)
        blue = channel(140 + x + seed)
    if red == green == blue:
        blue = channel(blue + 40)
    return red, green, blue, 255


def write_picture(name, seed):
    pixels = bytearray(EDGE * EDGE * 4)
    for y in range(EDGE):
        for x in range(EDGE):
            start = (y * EDGE + x) * 4
            pixels[start : start + 4] = bytes(colour_of(x, y, seed))
    path = ROOT / "textures" / f"{name}.rgba"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(pixels)


def write_blocks(name, blocks, across):
    """A picture of blocks of one colour each, `across` to a row."""
    down = len(blocks) // across
    pixels = bytearray(EDGE * EDGE * 4)
    for y in range(EDGE):
        for x in range(EDGE):
            block = blocks[(y * down // EDGE) * across + x * across // EDGE]
            start = (y * EDGE + x) * 4
            pixels[start : start + 4] = bytes((*block, 255))
    path = ROOT / "textures" / f"{name}.rgba"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(pixels)


def square(centre):
    """A level square about a point on the x axis, in two triangles.

    Its four points take the picture's corners: the first its top right, the
    second its top left, the third its bottom left and the fourth its bottom
    right.
    """
    low = centre - SQUARE_HALF_SIDE
    high = centre + SQUARE_HALF_SIDE
    side = SQUARE_HALF_SIDE
    points = (
        (low, 0.0, -side),
        (high, 0.0, -side),
        (high, 0.0, side),
        (low, 0.0, side),
    )
    coordinates = ((1.0, 0.0), (0.0, 0.0), (0.0, 1.0), (1.0, 1.0))
    return points, coordinates, (0, 3, 2, 0, 2, 1)


def write_model():
    blob = bytearray()
    views = []
    accessors = []

    def add(data, component, kind, count):
        """One buffer view and its accessor; returns the accessor's number."""
        while len(blob) % 4 != 0:
            blob.append(0)
        views.append(
            {"buffer": 0, "byteOffset": len(blob), "byteLength": len(data)}
        )
        blob.extend(data)
        accessors.append(
            {
                "bufferView": len(views) - 1,
                "componentType": component,
                "count": count,
                "type": kind,
            }
        )
        return len(accessors) - 1

    def triangles(points, coordinates, indices, material):
        """One triangle list of a mesh."""
        attributes = {
            "POSITION": add(
                b"".join(struct.pack("<3f", *point) for point in points),
                5126,
                "VEC3",
                len(points),
            ),
            "TEXCOORD_0": add(
                b"".join(struct.pack("<2f", *pair) for pair in coordinates),
                5126,
                "VEC2",
                len(coordinates),
            ),
        }
        part = {"attributes": attributes, "material": material}
        if indices:
            part["indices"] = add(
                struct.pack(f"<{len(indices)}H", *indices),
                5123,
                "SCALAR",
                len(indices),
            )
        return part

    meshes = []
    for index, name in enumerate(PIECES):
        if name == SQUARE_PIECE:
            meshes.append(
                {
                    "primitives": [
                        triangles(*square(-SQUARE_CENTRE), BODY_MATERIAL),
                        triangles(*square(SQUARE_CENTRE), OWNER_MATERIAL),
                    ]
                }
            )
            continue
        origin = (index - 7) * 0.05
        points = (
            (origin, -0.1, 0.0),
            (origin + 0.1, -0.1, 0.0),
            (origin + 0.05, 0.1, 0.0),
        )
        coordinates = ((0.0, 1.0), (1.0, 1.0), (0.5, 0.0))
        meshes.append(
            {"primitives": [triangles(points, coordinates, (), BODY_MATERIAL)]}
        )
    while len(blob) % 4 != 0:
        blob.append(0)
    nodes = [{"name": name, "mesh": index} for index, name in enumerate(PIECES)]
    document = {
        "asset": {"version": "2.0"},
        "scene": 0,
        "scenes": [{"nodes": list(range(len(PIECES)))}],
        "nodes": nodes,
        "materials": [{"name": name} for name in MATERIALS],
        "meshes": meshes,
        "accessors": accessors,
        "bufferViews": views,
        "buffers": [{"byteLength": len(blob)}],
    }
    text = json.dumps(document, separators=(",", ":")).encode("utf-8")
    while len(text) % 4 != 0:
        text += b" "
    total = 12 + 8 + len(text) + 8 + len(blob)

    def u32(value):
        return struct.pack("<I", value)

    glb = bytearray()
    glb += b"glTF"
    glb += u32(2)
    glb += u32(total)
    glb += u32(len(text))
    glb += b"JSON"
    glb += text
    glb += u32(len(blob))
    glb += b"BIN\x00"
    glb += blob
    path = ROOT / "objects3d" / "armcom.glb"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(glb)


def main():
    for name, seed in PICTURES:
        write_picture(name, seed)
    write_blocks("armcom-body", BODY_BLOCKS, 2)
    write_blocks("armcom-owner", OWNER_BLOCKS, 2)
    write_model()


if __name__ == "__main__":
    main()
