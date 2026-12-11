#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Reads an animated PNG (APNG) of 8-bit palette frames, as a decoder plays it.

read_apng() checks the signature, every chunk's CRC, the order of the
chunks and the sequence numbers of fcTL and fdAT, inflates each frame with
zlib and lays it over the canvas as its fcTL says: blend 0 replaces the
rectangle, blend 1 keeps the canvas wherever the frame's index is
transparent (tRNS alpha 0), and dispose 0, 1 or 2 leaves, clears or
restores the rectangle after the frame. The canvas holds palette indices;
a cleared pixel is None. It reads what the engine's writer
(src/formats/apng) writes, and refuses what it does not read.
"""

import re
import struct
import zlib

SIGNATURE = b"\x89PNG\r\n\x1a\n"


class ApngError(Exception):
    """A file that is not an APNG this reader plays."""


class Frame:
    """One frame: its control chunk's fields and the canvas after it."""

    def __init__(self, control, canvas):
        self.sequence, self.width, self.height, self.x, self.y = control[:5]
        self.delay_num, self.delay_den, self.dispose, self.blend = control[5:]
        self.canvas = canvas


class Movie:
    """What a file holds and shows."""

    def __init__(self):
        self.width = 0
        self.height = 0
        self.palette = []
        self.alpha = b""
        self.frame_count = 0
        self.plays = 0
        self.frames = []

    def rgb(self, frame, x, y):
        """The colour a frame shows at a pixel, or None where it is clear."""
        index = self.frames[frame].canvas[y * self.width + x]
        return None if index is None else self.palette[index]

    def index(self, frame, x, y):
        """The palette index a frame shows at a pixel, or None where it is clear."""
        return self.frames[frame].canvas[y * self.width + x]


def chunks_of(data):
    """The chunks of a PNG file as (type, data), each CRC checked."""
    if not data.startswith(SIGNATURE):
        raise ApngError("no PNG signature")
    at = len(SIGNATURE)
    chunks = []
    while at < len(data):
        if len(data) - at < 12:
            raise ApngError(f"a chunk is cut short at byte {at}")
        (length,) = struct.unpack(">I", data[at : at + 4])
        kind = data[at + 4 : at + 8]
        body = data[at + 8 : at + 8 + length]
        if len(body) != length or len(data) < at + 12 + length:
            raise ApngError(f"chunk {kind!r} at byte {at} is cut short")
        (crc,) = struct.unpack(">I", data[at + 8 + length : at + 12 + length])
        if zlib.crc32(kind + body) & 0xFFFFFFFF != crc:
            raise ApngError(f"chunk {kind!r} at byte {at} has a wrong CRC")
        chunks.append((kind.decode("latin-1"), body))
        at += 12 + length
    return chunks


def read_apng(data):
    """Plays an APNG file. Returns a Movie; raises ApngError when it cannot."""
    chunks = chunks_of(data)
    if not chunks or chunks[0][0] != "IHDR" or chunks[-1][0] != "IEND":
        raise ApngError("the file does not open with IHDR and close with IEND")
    header = chunks[0][1]
    if len(header) != 13:
        raise ApngError("IHDR is not 13 bytes")
    movie = Movie()
    movie.width, movie.height, depth, colour, method, filtering, interlace = struct.unpack(
        ">IIBBBBB", header
    )
    if (depth, colour, method, filtering, interlace) != (8, 3, 0, 0, 0):
        raise ApngError("only 8-bit palette pictures without interlace are read")
    size = movie.width * movie.height
    canvas = [None] * size
    expected = 0
    pending = []
    control = None
    seen_actl = False
    seen_idat = False

    def close_frame(canvas):
        if control is None:
            return canvas
        _, width, height, x, y, _, _, dispose, blend = control
        rows = zlib.decompress(b"".join(pending))
        stride = width + 1
        if len(rows) != stride * height:
            raise ApngError(f"frame {len(movie.frames)} inflates to {len(rows)} bytes, not {stride * height}")
        before = canvas[:]
        clear = bytes(index for index in range(256) if index < len(movie.alpha) and movie.alpha[index] == 0)
        kept = re.compile(b"[^" + re.escape(clear) + b"]+") if clear else None
        for row in range(height):
            line = rows[row * stride : (row + 1) * stride]
            if line[0] != 0:
                raise ApngError("a row uses a filter other than None")
            pixels = line[1:]
            start = (y + row) * movie.width + x
            if blend == 1 and kept is not None:
                for run in kept.finditer(pixels):
                    canvas[start + run.start() : start + run.end()] = list(run.group())
            else:
                canvas[start : start + width] = list(pixels)
        movie.frames.append(Frame(control, canvas[:]))
        if dispose == 1:
            for row in range(height):
                start = (y + row) * movie.width + x
                canvas[start : start + width] = [None] * width
        elif dispose == 2:
            canvas = before
        pending.clear()
        return canvas

    for kind, body in chunks[1:-1]:
        if kind == "PLTE":
            if len(body) % 3 != 0:
                raise ApngError("PLTE is not a whole number of colours")
            movie.palette = [tuple(body[at : at + 3]) for at in range(0, len(body), 3)]
        elif kind == "tRNS":
            movie.alpha = body
        elif kind == "acTL":
            if len(body) != 8 or seen_idat:
                raise ApngError("acTL is malformed or after the image data")
            seen_actl = True
            movie.frame_count, movie.plays = struct.unpack(">II", body)
        elif kind == "fcTL":
            canvas = close_frame(canvas)
            if len(body) != 26:
                raise ApngError("fcTL is not 26 bytes")
            control = struct.unpack(">IIIIIHHBB", body)
            sequence, width, height, x, y, _, delay_den, dispose, blend = control
            if sequence != expected:
                raise ApngError(f"fcTL has sequence {sequence}, not {expected}")
            expected += 1
            if width == 0 or height == 0 or x + width > movie.width or y + height > movie.height:
                raise ApngError(f"frame {len(movie.frames)} lies outside the picture")
            if dispose > 2 or blend > 1 or delay_den == 0:
                raise ApngError(f"frame {len(movie.frames)} has an unknown operation or no delay unit")
        elif kind == "IDAT":
            if not seen_actl or control is None or movie.frames:
                raise ApngError("IDAT is not the first frame of an animation")
            seen_idat = True
            pending.append(body)
        elif kind == "fdAT":
            (sequence,) = struct.unpack(">I", body[:4])
            if sequence != expected:
                raise ApngError(f"fdAT has sequence {sequence}, not {expected}")
            expected += 1
            pending.append(body[4:])
        elif kind[0].isupper():
            raise ApngError(f"unknown critical chunk {kind}")
    close_frame(canvas)
    if not seen_idat:
        raise ApngError("no image data")
    if movie.frame_count != len(movie.frames):
        raise ApngError(f"acTL names {movie.frame_count} frames; the file holds {len(movie.frames)}")
    return movie
