#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Run the game once and hold it to what a Kingdoms start must do.

The game runs with the arguments after --, in a HOME of its own (on macOS
CFFIXED_USER_HOME, which names the folders there) that is emptied first, so it reads and writes nothing of the user's, without the
environment variables --unset names and with those --set gives. The check
fails unless the exit status is --status, standard output is the whole of
one of the --stdout files, but for the line naming the window's size, and
standard error the whole of the --stderr file (no file: nothing at all), and
the file --absent names was not written. With
--picture, the game must write that file (it is removed first): a binary
PPM picture of --size, whose SHA-256 is --sha256. --cover paints one rectangle
one colour before that digest, so the Version control's caption is not part of
it. --preference saves one of the player's options before the start.

What a battle drew on the card and how many model pixels differ from
Software's depend on more than the scene, so those counts are read as N. A
battle with no ground, and a pixel outside the rule, are not.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path


def read_expected(path):
    """Returns the text a stream must hold: the file's, or nothing without one."""
    return Path(path).read_text(encoding="utf-8") if path else ""


def printed(stream):
    """The text of a captured stream, whose lines end in a carriage return too on Windows."""
    return stream.decode("utf-8", "replace").replace("\r\n", "\n")


def ppm_size(data):
    """Returns the width and height a binary PPM's header gives, or None."""
    fields = data.split(maxsplit=4)
    if len(fields) < 4 or fields[0] != b"P6" or fields[3] != b"255":
        return None
    try:
        return int(fields[1]), int(fields[2])
    except ValueError:
        return None


# The Version control on the 640x480 main menu, plus the two rows its caption
# draws below the control (left, top, width, height).
VERSION_BAND = (174, 408, 295, 16)


def cover_band(data, x, y, width, height):
    """Paint a rectangle one colour and return the picture used for its digest."""
    size = ppm_size(data)
    if size is None:
        raise ValueError("is not a binary PPM picture")
    columns, rows = size
    if x < 0 or y < 0 or width <= 0 or height <= 0 or x + width > columns or y + height > rows:
        raise ValueError(f"cover {x},{y} {width}x{height} is outside {size}")
    parts = data.split(b"\n", 3)
    pixels = bytearray(parts[-1])
    stride = columns * 3
    span = b"\x00\x00\x00" * width
    for row in range(y, y + height):
        start = row * stride + x * 3
        pixels[start:start + width * 3] = span
    return b"\n".join(parts[:-1] + [bytes(pixels)])


def covered_picture(data, cover):
    """The picture whose digest is taken, with --cover painted when it is set."""
    if not cover:
        return data
    return cover_band(data, *(int(part) for part in cover))


def region_digest(data, columns, x, y, width, height):
    """Hash a rectangle in row order after checking the picture dimensions."""
    # The game writes a three-line P6 header. Whitespace can be a colour sample.
    pixels = data.split(b"\n", 3)[-1]
    stride = columns * 3
    tile = hashlib.sha256()
    for row in range(y, y + height):
        start = row * stride + x * 3
        tile.update(pixels[start:start + width * 3])
    return tile.hexdigest()


def picture_failures(args):
    """Lists how the picture the game wrote differs from what it must be."""
    path = Path(args.picture)
    if not path.exists():
        return [f"the game did not write {args.picture}"]
    data = path.read_bytes()
    failures = []
    size = ppm_size(data)
    if args.size:
        width, _, height = args.size.partition("x")
        if size != (int(width), int(height)):
            failures.append(f"{args.picture} is not a {args.size} picture: {size}")
    elif size is None:
        failures.append(f"{args.picture} is not a binary PPM picture")
    if args.cover and size is not None:
        try:
            data = covered_picture(data, args.cover)
        except ValueError as error:
            failures.append(f"{args.picture} {error}")
    if args.region:
        x, y, width, height = map(int, args.region[:4])
        if not size or x < 0 or y < 0 or width <= 0 or height <= 0 or x + width > size[0] or y + height > size[1]:
            failures.append(f"region {args.region[:4]} outside picture {size}")
        else:
            digest = region_digest(data, size[0], x, y, width, height)
            if digest != args.region[4]:
                failures.append(f"picture region {args.region[:4]} has SHA-256 {digest}, expected {args.region[4]}")
    digest = hashlib.sha256(data).hexdigest()
    if args.sha256 and digest != args.sha256:
        failures.append(f"{args.picture} has SHA-256 {digest}, not {args.sha256}")
    return failures


def without_counts(out):
    """The report with the card's counts of drawn things, ground and model pixels as N."""
    out = re.sub(r"^(Card scene: \d+x\d+), [1-9]\d* terrain quads, \d+ sprites, \d+ meshes, "
                 r"\d+ shadows, \d+ shroud tiles\.$",
                 r"\1, N terrain quads, N sprites, N meshes, N shadows, N shroud tiles.", out, flags=re.M)
    out = re.sub(r"^(Turned view: \d+x\d+ at zoom [\d.]+, )[1-9]\d*( ground triangles, )", r"\1N\2", out,
                 flags=re.M)
    return re.sub(r"^(Blend rule: outside it 0 opaque, 0 blended and )\d+( mesh pixels of )\d+(, 0 on a seam\.)$",
                  r"\1N\2N\3", out, flags=re.M)


def saved_preferences(home, preferences):
    """Writes the player's options and returns the words that name their file."""
    if not preferences:
        return []
    sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
    import native_offline

    profile = native_offline.ensure(home / "preferences.conf")
    with profile.open("a", encoding="utf-8") as file:
        for option, value in preferences:
            print(json.dumps(option), json.dumps(value), file=file)
    return ["--preferences-file", str(profile)]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--status", type=int, required=True, help="the exit status the game must end with")
    parser.add_argument("--stdout", action="append", help="an accepted full standard output file")
    parser.add_argument("--stderr", help="the file standard error must equal")
    parser.add_argument("--campaign-route", action="store_true", help="check menu and ordered chapter events")
    parser.add_argument("--trace", nargs=2, metavar=("PATH", "SHA256"), help="expected match trace")
    parser.add_argument("--absent", help="a file the game must not write")
    parser.add_argument("--home", required=True, help="the game's HOME, emptied first")
    parser.add_argument("--unset", action="append", default=[], help="an environment variable the game runs without")
    parser.add_argument("--set", action="append", default=[], help="NAME=VALUE the game runs with")
    parser.add_argument("--preference", nargs=2, action="append", default=[], metavar=("OPTION", "VALUE"),
                        help="an option of the player's the game starts with")
    parser.add_argument("--picture", help="a picture the game must write")
    parser.add_argument("--size", help="the picture's WIDTHxHEIGHT")
    parser.add_argument("--region", nargs=5, metavar=("X", "Y", "WIDTH", "HEIGHT", "SHA256"),
                        help="check a rectangle of the snapshot in row order")
    parser.add_argument("--cover", nargs=4, metavar=("X", "Y", "WIDTH", "HEIGHT"),
                        help="paint this rectangle one colour before the picture's digest")
    parser.add_argument("--sha256", help="the picture's SHA-256, in hexadecimal")
    parser.add_argument("command", nargs=argparse.REMAINDER, help="-- then the game and its arguments")
    args = parser.parse_args(argv)
    command = args.command[1:] if args.command[:1] == ["--"] else args.command
    if not command:
        parser.error("the game and its arguments follow --")

    home = Path(args.home)
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    if args.trace:
        Path(args.trace[0]).unlink(missing_ok=True)
    if args.absent:
        Path(args.absent).unlink(missing_ok=True)
    if args.picture:
        Path(args.picture).unlink(missing_ok=True)
    environment = dict(os.environ, HOME=str(home), CFFIXED_USER_HOME=str(home))
    for name in args.unset:
        environment.pop(name, None)
    for pair in args.set:
        name, _, value = pair.partition("=")
        environment[name] = value
    command = [*command, *saved_preferences(home, args.preference)]
    run = subprocess.run(command, capture_output=True, env=environment, timeout=110, check=False)
    out = printed(run.stdout)
    # A window's size comes first on standard output, wherever it opens.
    # check_native_display.py holds the line to the size asked for.
    out = re.sub(r"^open-annihilation: window: \d+x\d+ on a \d+x\d+ desktop, "
                 r"outside Steam's Game Mode\n", "", out, count=1)
    out = without_counts(out)
    # The line naming the machine's budgets comes on every start.
    err = re.sub(r"^open-annihilation: device budget: [^\n]*\n", "",
                 printed(run.stderr), count=1, flags=re.M)

    failures = []
    if run.returncode != args.status:
        failures.append(f"the game ended with {run.returncode}, not {args.status}")
    checked = out
    if args.campaign_route:
        menu, catalogue, campaign = out.partition("Book of Darien: 48 chapters\n")
        if not catalogue or "Mission started. Live units: 62." not in campaign or "Ready for play." not in campaign:
            failures.append("The opening chapter did not load")
        events = {"Opened campaign choice.", "LoadScreen", "Aims at 1,46 opened at tick 0.",
                  "Aims closed at tick 0.", "Game information page gameinfobriefing of takmission01_mt",
                  "Game information closed", "OA screen mainmenu1"}
        checked = menu + "".join(line + "\n" for line in campaign.splitlines()
                                 if line in events or line.startswith(("Chapter ", "Campaign movie ")))
    if checked not in [read_expected(path) for path in (args.stdout or [None])]:
        failures.append(f"standard output differs from {args.stdout or 'nothing'}")
    if err != read_expected(args.stderr):
        failures.append(f"standard error differs from {args.stderr or 'nothing'}")
    if args.trace:
        trace, expected = args.trace
        if not Path(trace).is_file():
            failures.append(f"missing match trace {trace}")
        else:
            digest = hashlib.sha256(Path(trace).read_bytes()).hexdigest()
            if digest != expected:
                failures.append(f"{trace} has SHA-256 {digest}, expected {expected}")
    if args.absent and Path(args.absent).exists():
        failures.append(f"the game wrote {args.absent}")
    picture_line = ""
    if args.picture:
        failures.extend(picture_failures(args))
        if Path(args.picture).exists():
            try:
                data = covered_picture(Path(args.picture).read_bytes(), args.cover)
            except ValueError:
                data = Path(args.picture).read_bytes()
            picture_line = f", picture {hashlib.sha256(data).hexdigest()} ({len(data)} bytes)"
    if failures:
        for failure in failures:
            print(f"check_native_start: {failure}")
        print(f"standard output:\n{out}standard error:\n{err}", end="")
        return 1
    print(
        f"check_native_start: status {run.returncode}, standard output and standard error as expected"
        f"{picture_line}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
