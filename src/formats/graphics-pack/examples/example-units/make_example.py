#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Draw the example pack's pictures and model.

The pictures are 64 by 64, raw, with no header: red, green, blue, alpha,
one byte each, rows from top to bottom. The colours, the border, the cross
and the panels come from the pixel's place and a seed. Nothing is read
from a game.

The model is a glTF 2.0 binary. Each node is one triangle and is named for
one piece of the commander. The positions are small and invented here.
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


def write_model():
    blob = bytearray()
    for index, _name in enumerate(PIECES):
        origin = (index - 7) * 0.05
        for point in (
            (origin, -0.1, 0.0),
            (origin + 0.1, -0.1, 0.0),
            (origin + 0.05, 0.1, 0.0),
        ):
            for value in point:
                blob += struct.pack("<f", value)
    nodes = [{"name": name, "mesh": index} for index, name in enumerate(PIECES)]
    meshes = [
        {"primitives": [{"attributes": {"POSITION": index}}]}
        for index in range(len(PIECES))
    ]
    accessors = [
        {
            "bufferView": index,
            "componentType": 5126,
            "count": 3,
            "type": "VEC3",
        }
        for index in range(len(PIECES))
    ]
    views = [
        {"buffer": 0, "byteOffset": index * 36, "byteLength": 36}
        for index in range(len(PIECES))
    ]
    document = {
        "asset": {"version": "2.0"},
        "scene": 0,
        "scenes": [{"nodes": list(range(len(PIECES)))}],
        "nodes": nodes,
        "meshes": meshes,
        "accessors": accessors,
        "bufferViews": views,
        "buffers": [{"byteLength": len(blob)}],
    }
    text = json.dumps(document, separators=(",", ":")).encode("utf-8")
    while len(text) % 4 != 0:
        text += b" "
    while len(blob) % 4 != 0:
        blob.append(0)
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
    write_model()


if __name__ == "__main__":
    main()
