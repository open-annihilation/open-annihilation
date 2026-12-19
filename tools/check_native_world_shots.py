#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A headless brain match writes its world shots and plays on unchanged.

Each play is the built-in player against itself on Ashap Plateau at seed
4242 for 900 ticks. The first has no world shots. The second names a folder
and a spacing of 400 ticks: it must write a picture at ticks 400 and 800 and
at the last tick, 900, each a PNG of the whole map at half size that the
index describes, and print the report the first play printed, digest
included. The third names a scale of 8 and no spacing: one picture, of the
last tick, an eighth of the map a side, with the map's ground showing where
neither player has looked, and the same report again. Its match export
names what the second player built, and the picture must show something
there that a picture of the same match after one tick does not: the units
of both players are drawn. The same match played for 30000 ticks, long
enough for the two players to fight, prints the same report and writes the
same match export with a picture every 500 ticks as without them. A folder
that cannot be made stops the run.
"""

import argparse
import json
from pathlib import Path
import struct
import tempfile
import zlib

import check_native_brain_match as brain_match

TICKS = 900
SPACING = 400
# A match long enough for the players to fight, so that shots, deaths and
# wreckage are drawn, and the spacing of its pictures.
FIGHT_TICKS = 30000
FIGHT_SPACING = 500
SEATS = "builtin,builtin"
LEVELS = "hard,hard"
# The share of a picture's pixels that may be black. A match of 900 ticks
# has mapped little of the map, and ground never mapped is drawn black to
# the player: a picture drawn as the player sees the map is nearly all black.
MOST_BLACK_SHARE = 0.25
# Where a unit at a world point is looked for in a picture, in map pixels:
# this far to each side of its x, and from this far above its z, since
# ground of height h is drawn h / 2 rows up the map, to this far below it.
UNIT_REACH_ACROSS = 40
UNIT_REACH_ABOVE = 170
UNIT_REACH_BELOW = 40
# The fewest pixels of that part a unit must change.
UNIT_LEAST_PIXELS = 4
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
INDEX_NAME = "world-shots.jsonl"


def read_png(path):
    """Reads an 8-bit RGB PNG without interlacing. Returns width, height and the pixels."""
    data = path.read_bytes()
    if not data.startswith(PNG_SIGNATURE):
        raise brain_match.ScriptFailure(f"{path.name} is not a PNG")
    header = None
    image_data = b""
    at = len(PNG_SIGNATURE)
    while at + 12 <= len(data):
        length = int.from_bytes(data[at:at + 4], "big")
        kind, body = data[at + 4:at + 8], data[at + 8:at + 8 + length]
        if zlib.crc32(kind + body) != int.from_bytes(data[at + 8 + length:at + 12 + length], "big"):
            raise brain_match.ScriptFailure(f"{path.name}: the {kind!r} chunk fails its CRC")
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            image_data += body
        at += 12 + length
    if header is None or header[2:4] != (8, 2) or header[6] != 0:
        raise brain_match.ScriptFailure(f"{path.name}: the header is {header}, not 8-bit RGB")
    width, height = header[0], header[1]
    stride = width * 3
    rows = zlib.decompress(image_data)
    if len(rows) != (stride + 1) * height:
        raise brain_match.ScriptFailure(f"{path.name}: the rows do not fill the picture")
    pixels = bytearray()
    above = bytes(stride)
    for row in range(height):
        start = row * (stride + 1)
        kind = rows[start]
        line = bytearray(rows[start + 1:start + 1 + stride])
        if kind == 1:
            for i in range(3, stride):
                line[i] = (line[i] + line[i - 3]) & 0xFF
        elif kind == 2:
            for i in range(stride):
                line[i] = (line[i] + above[i]) & 0xFF
        elif kind == 3:
            for i in range(stride):
                left = line[i - 3] if i >= 3 else 0
                line[i] = (line[i] + ((left + above[i]) >> 1)) & 0xFF
        elif kind == 4:
            for i in range(stride):
                left = line[i - 3] if i >= 3 else 0
                up = above[i]
                corner = above[i - 3] if i >= 3 else 0
                estimate = left + up - corner
                near_left = abs(estimate - left)
                near_up = abs(estimate - up)
                near_corner = abs(estimate - corner)
                if near_left <= near_up and near_left <= near_corner:
                    chosen = left
                elif near_up <= near_corner:
                    chosen = up
                else:
                    chosen = corner
                line[i] = (line[i] + chosen) & 0xFF
        elif kind != 0:
            raise brain_match.ScriptFailure(f"{path.name}: row {row} has filter {kind}")
        pixels += line
        above = bytes(line)
    return width, height, bytes(pixels)


def png_size(path):
    """Reads the width and height a PNG's header gives, without its pixels."""
    data = path.read_bytes()
    at = len(PNG_SIGNATURE)
    if not data.startswith(PNG_SIGNATURE) or data[at + 4:at + 8] != b"IHDR":
        raise brain_match.ScriptFailure(f"{path.name} is not a PNG")
    return struct.unpack(">II", data[at + 8:at + 16])


def changed_near(first, second, width, height, scale, x, z):
    """How many pixels differ between two pictures where a unit at world x, z is drawn."""
    left = max(0, (x - UNIT_REACH_ACROSS) // scale)
    right = min(width - 1, (x + UNIT_REACH_ACROSS) // scale)
    top = max(0, (z - UNIT_REACH_ABOVE) // scale)
    bottom = min(height - 1, (z + UNIT_REACH_BELOW) // scale)
    changed = 0
    for row in range(top, bottom + 1):
        for column in range(left, right + 1):
            at = (row * width + column) * 3
            changed += first[at:at + 3] != second[at:at + 3]
    return changed


def built_by(export, slot):
    """The units a player's slot made after the first tick that the export does not end."""
    made = {}
    for line in export.read_text(encoding="utf-8").splitlines():
        record = json.loads(line)
        if record.get("kind") == "created" and record["slot"] == slot and record["tick"] > 1:
            made[record["id"]] = record
        elif record.get("kind") == "killed":
            made.pop(record["id"], None)
    return list(made.values())


def shot_command(extra, ticks=TICKS):
    """The match every play of this check runs, plus the world shot options."""
    return brain_match.match_command(SEATS, LEVELS, str(ticks)) + extra


def checked_index(folder, output, ticks, scale):
    """Checks the index and its pictures. Returns the index's records."""
    require = brain_match.require
    index = folder / INDEX_NAME
    require(index.is_file(), output, f"{index} was not written")
    text = index.read_text(encoding="utf-8")
    require(text.endswith("\n"), output, "the index does not end with a whole line")
    records = [json.loads(line) for line in text.splitlines()]
    require(
        [record["tick"] for record in records] == ticks,
        output,
        f"the index lists ticks {[record['tick'] for record in records]}, not {ticks}",
    )
    names = sorted(path.name for path in folder.iterdir())
    expected = sorted([INDEX_NAME] + [f"world-{tick:09d}.png" for tick in ticks])
    require(names == expected, output, f"the folder holds {names}, not {expected}")
    for record in records:
        require(
            sorted(record) == ["file", "height", "scale", "tick", "width", "world"],
            output,
            f"an index line holds {sorted(record)}",
        )
        require(
            record["file"] == f"world-{record['tick']:09d}.png",
            output,
            f"tick {record['tick']} names {record['file']}",
        )
        world = record["world"]
        require(
            sorted(world) == ["height", "width", "x", "z"] and world["x"] == 0 and world["z"] == 0,
            output,
            f"the world rectangle is {world}",
        )
        require(record["scale"] == scale, output, f"the scale is {record['scale']}, not {scale}")
        require(
            world["width"] > 0 and world["height"] > 0
            and record["width"] == -(-world["width"] // scale)
            and record["height"] == -(-world["height"] // scale),
            output,
            f"{record['width']} by {record['height']} pixels do not cover {world} at scale {scale}",
        )
        width, height = png_size(folder / record["file"])
        require(
            (width, height) == (record["width"], record["height"]),
            output,
            f"{record['file']} is {width} by {height}, not {record['width']} by {record['height']}",
        )
    require(records[0]["world"] == records[-1]["world"], output, "the world rectangle changed")
    return records


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--scratch-root", type=Path)
    arguments = parser.parse_args()
    native = arguments.native.resolve()
    game_dir = arguments.game_dir.resolve()
    require = brain_match.require
    if arguments.scratch_root:
        arguments.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="world-shots-", dir=arguments.scratch_root) as scratch:
        work = Path(scratch)
        user = work / "user"
        user.mkdir()

        status, plain_out = brain_match.play(native, game_dir, work, user, "plain", shot_command([]))
        plain_lines = brain_match.report_lines(plain_out)
        require(status == 0, plain_out, f"the play without world shots exited with {status}")
        require(brain_match.digest_of(plain_lines) is not None, plain_out, "no digest was printed")
        require(
            f"brain match: end tick {TICKS} winner none reason time" in plain_lines,
            plain_out,
            f"the match did not play its {TICKS} ticks",
        )
        require(not (work / INDEX_NAME).exists(), plain_out, "a play without the option wrote an index")

        spaced = work / "spaced" / "shots"
        status, spaced_out = brain_match.play(
            native,
            game_dir,
            work,
            user,
            "spaced",
            shot_command(["--world-shots", str(spaced), "--world-shot-ticks", str(SPACING)]),
        )
        require(status == 0, spaced_out, f"the play with world shots exited with {status}")
        require(
            brain_match.report_lines(spaced_out) == plain_lines,
            spaced_out,
            "world shots changed the match's report",
        )
        half = checked_index(spaced, spaced_out, [400, 800, TICKS], 2)

        eighth_folder = work / "eighth"
        export = work / "eighth.jsonl"
        status, eighth_out = brain_match.play(
            native,
            game_dir,
            work,
            user,
            "eighth",
            shot_command(
                [
                    "--world-shots",
                    str(eighth_folder),
                    "--world-shot-scale",
                    "8",
                    "--match-export",
                    str(export),
                ]
            ),
        )
        require(status == 0, eighth_out, f"the play at scale 8 exited with {status}")
        require(
            brain_match.report_lines(eighth_out) == plain_lines,
            eighth_out,
            "world shots at scale 8 changed the match's report",
        )
        eighth = checked_index(eighth_folder, eighth_out, [TICKS], 8)
        require(
            eighth[0]["world"] == half[0]["world"],
            eighth_out,
            "the two scales cover different world rectangles",
        )
        width, height, pixels = read_png(eighth_folder / eighth[0]["file"])
        black = sum(pixels[at:at + 3] == b"\x00\x00\x00" for at in range(0, len(pixels), 3))
        require(
            black <= MOST_BLACK_SHARE * width * height,
            eighth_out,
            f"{black} of {width * height} pixels are black: the map is not shown whole",
        )
        require(
            len(set(pixels[at:at + 3] for at in range(0, len(pixels), 3))) > 16,
            eighth_out,
            "the picture holds too few colours to be the map",
        )

        # The same match after one tick: the map with the two commanders.
        start_folder = work / "start"
        status, start_out = brain_match.play(
            native,
            game_dir,
            work,
            user,
            "start",
            shot_command(["--world-shots", str(start_folder), "--world-shot-scale", "8"], 1),
        )
        require(status == 0, start_out, f"the play of one tick exited with {status}")
        start = checked_index(start_folder, start_out, [1], 8)
        start_width, start_height, start_pixels = read_png(start_folder / start[0]["file"])
        require(
            (start_width, start_height) == (width, height),
            start_out,
            "the picture after one tick has another size",
        )
        built = built_by(export, 1)
        require(built, eighth_out, f"the second player built nothing in {TICKS} ticks")
        for unit in built:
            changed = changed_near(
                start_pixels, pixels, width, height, 8, unit["x"], unit["z"]
            )
            require(
                changed >= UNIT_LEAST_PIXELS,
                eighth_out,
                f"the second player's {unit['type']} at {unit['x']}, {unit['z']} is not drawn: "
                f"{changed} pixels differ there from the picture after one tick",
            )

        # A match that fights, played without pictures and with one every
        # FIGHT_SPACING ticks: the same report and the same export.
        fight_plain_export = work / "fight-plain.jsonl"
        status, fight_plain_out = brain_match.play(
            native,
            game_dir,
            work,
            user,
            "fight-plain",
            shot_command(["--match-export", str(fight_plain_export)], FIGHT_TICKS),
        )
        require(status == 0, fight_plain_out, f"the fight without world shots exited with {status}")
        fight_lines = brain_match.report_lines(fight_plain_out)
        export_kinds = [
            json.loads(line).get("kind")
            for line in fight_plain_export.read_text(encoding="utf-8").splitlines()
        ]
        require(
            "killed" in export_kinds and "shot" in export_kinds,
            fight_plain_out,
            f"no unit was shot and killed in {FIGHT_TICKS} ticks: the match did not fight",
        )
        fight_folder = work / "fight"
        fight_export = work / "fight-shots.jsonl"
        status, fight_out = brain_match.play(
            native,
            game_dir,
            work,
            user,
            "fight-shots",
            shot_command(
                [
                    "--world-shots",
                    str(fight_folder),
                    "--world-shot-ticks",
                    str(FIGHT_SPACING),
                    "--world-shot-scale",
                    "8",
                    "--match-export",
                    str(fight_export),
                ],
                FIGHT_TICKS,
            ),
        )
        require(status == 0, fight_out, f"the fight with world shots exited with {status}")
        require(
            brain_match.report_lines(fight_out) == fight_lines,
            fight_out,
            "world shots changed the report of a match that fights",
        )
        require(
            fight_export.read_bytes() == fight_plain_export.read_bytes(),
            fight_out,
            "world shots changed the match export of a match that fights",
        )
        checked_index(
            fight_folder,
            fight_out,
            list(range(FIGHT_SPACING, FIGHT_TICKS + 1, FIGHT_SPACING)),
            8,
        )

        blocked = work / "blocked"
        blocked.write_text("a file where the folder would go\n", encoding="utf-8")
        status, blocked_out = brain_match.play(
            native,
            game_dir,
            work,
            user,
            "blocked",
            shot_command(["--world-shots", str(blocked / "shots")]),
        )
        require(status != 0, blocked_out, "a folder that cannot be made did not stop the run")
        require(
            "--world-shots: cannot make the folder" in blocked_out,
            blocked_out,
            "the run did not say the folder could not be made",
        )
    print(
        f"world shots check: pictures at 400, 800 and {TICKS} at half size and one at an eighth, "
        f"{half[0]['world']['width']} by {half[0]['world']['height']} map pixels, "
        f"the second player's {', '.join(unit['type'] for unit in built)} drawn, "
        f"and the same report with and without them, and in a fight of {FIGHT_TICKS} ticks "
        "the same export too"
    )


if __name__ == "__main__":
    main()
