# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Reading the pictures the game writes, for the native checks."""
import struct
import zlib

from apng_reader import ApngError, chunks_of, SIGNATURE
from native_offline import Failure


def png_pixels(data, what="the picture", filtered=False):
    """Returns the width, height and RGB bytes of a PNG of 8-bit RGB without interlacing.

    The game's own endpoint stores its rows without a filter; filtered takes
    a picture that uses them too.
    """
    try:
        chunks = chunks_of(data)
    except ApngError as error:
        raise Failure(f"{what}: {error}") from error
    header = next((struct.unpack(">IIBBBBB", body) for kind, body in chunks if kind == "IHDR"), None)
    if header is None or header[2:4] != (8, 2) or header[6] != 0:
        raise Failure(f"{what}: the header is {header}, not 8-bit RGB without interlacing")
    width, height = header[:2]
    stride = width * 3
    rows = zlib.decompress(b"".join(body for kind, body in chunks if kind == "IDAT"))
    if len(rows) != (stride + 1) * height:
        raise Failure(f"{what}: the rows do not fill the picture")
    pixels = bytearray()
    above = bytes(stride)
    for start in range(0, len(rows), stride + 1):
        kind, line = rows[start], bytearray(rows[start + 1:start + 1 + stride])
        if kind > (4 if filtered else 0):
            raise Failure(f"{what}: row {start // (stride + 1)} has filter {kind}")
        for i in range(stride) if kind else ():
            left, up, corner = line[i - 3] if i >= 3 else 0, above[i], above[i - 3] if i >= 3 else 0
            if kind == 1:
                added = left
            elif kind == 2:
                added = up
            elif kind == 3:
                added = (left + up) >> 1
            else:
                near_left, near_up, near_corner = abs(up - corner), abs(left - corner), abs(left + up - 2 * corner)
                added = left if near_left <= near_up and near_left <= near_corner else (
                    up if near_up <= near_corner else corner)
            line[i] = (line[i] + added) & 0xFF
        pixels += line
        above = bytes(line)
    return width, height, bytes(pixels)


def png_size(data, what="the picture"):
    """Returns the width and height a PNG's header gives, without its pixels."""
    if not data.startswith(SIGNATURE) or data[12:16] != b"IHDR":
        raise Failure(f"{what} is not a PNG")
    return struct.unpack(">II", data[16:24])


def read_ppm(path, size_wanted=None):
    """Returns the width, height and RGB bytes of a binary PPM file of 8 bits a channel."""
    magic, size, depth, pixels = path.read_bytes().split(b"\n", 3)
    width, height = map(int, size.split())
    if magic != b"P6" or depth != b"255" or len(pixels) != width * height * 3:
        raise Failure(f"{path.name} is not a 24-bit PPM")
    if size_wanted not in (None, (width, height)):
        raise Failure(f"{path.name} is {width}x{height}, not {size_wanted[0]}x{size_wanted[1]}")
    return width, height, pixels


def components(points):
    """Returns the connected groups of points, each a list of (x, y)."""
    remaining = set(points)
    groups = []
    while remaining:
        group = [remaining.pop()]
        for x, y in group:
            for neighbour in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                if neighbour in remaining:
                    remaining.remove(neighbour)
                    group.append(neighbour)
        groups.append(group)
    return groups


def span(group):
    """Returns the width and height of a group of points."""
    xs, ys = zip(*group)
    return max(xs) - min(xs) + 1, max(ys) - min(ys) + 1
