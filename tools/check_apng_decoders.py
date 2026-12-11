#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The APNG writer's movies play in the decoders this machine has.

Runs the writer's test (oa-formats-apng-test) with --write, which leaves its
movies in a scratch folder, and plays each one: through apng_reader (zlib and
the APNG rules), through Pillow when it can be imported, frame by frame,
comparing every pixel with apng_reader's, and through ffprobe when it is on
the path, counting the frames it decodes. It skips (77) when neither Pillow
nor ffprobe is there; apng_reader has then still played every movie.
"""

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import apng_reader  # noqa: E402

RUN_TIMEOUT_SECONDS = 120


class CheckFailure(Exception):
    """A movie a decoder did not play as written."""


def pillow_frames(path):
    """Each frame as Pillow composes it, as RGBA bytes, or None without Pillow."""
    try:
        from PIL import Image
    except ImportError:
        return None
    frames = []
    with Image.open(path) as image:
        if image.format != "PNG" or not getattr(image, "is_animated", False):
            raise CheckFailure(f"{path.name}: Pillow does not read it as an animated PNG")
        for index in range(image.n_frames):
            image.seek(index)
            frames.append(image.convert("RGBA").tobytes())
    return frames


def ffprobe_frames(path):
    """The frames ffprobe decodes, or None without ffprobe."""
    ffprobe = shutil.which("ffprobe")
    if ffprobe is None:
        return None
    result = subprocess.run(
        [
            ffprobe,
            "-v",
            "error",
            "-count_frames",
            "-select_streams",
            "v:0",
            "-show_entries",
            "stream=codec_name,width,height,nb_read_frames",
            "-of",
            "json",
            str(path),
        ],
        capture_output=True,
        text=True,
        timeout=RUN_TIMEOUT_SECONDS,
        check=False,
    )
    if result.returncode != 0:
        raise CheckFailure(f"{path.name}: ffprobe failed: {result.stderr.strip()}")
    streams = json.loads(result.stdout).get("streams", [])
    if len(streams) != 1:
        raise CheckFailure(f"{path.name}: ffprobe found {len(streams)} video streams")
    return streams[0]


def expected_rgba(movie, frame):
    """A frame of apng_reader's as RGBA bytes."""
    table = {index: bytes(colour) + b"\xff" for index, colour in enumerate(movie.palette)}
    table[None] = b"\x00\x00\x00\x00"
    return b"".join(table[index] for index in movie.frames[frame].canvas)


def check_movie(path):
    """Plays one movie through every decoder there is. Returns the decoders used."""
    movie = apng_reader.read_apng(path.read_bytes())
    used = ["apng_reader"]
    frames = pillow_frames(path)
    if frames is not None:
        used.append("Pillow")
        if len(frames) != len(movie.frames):
            raise CheckFailure(f"{path.name}: Pillow read {len(frames)} frames, the file holds {len(movie.frames)}")
        for index, frame in enumerate(frames):
            if frame != expected_rgba(movie, index):
                raise CheckFailure(f"{path.name}: Pillow's frame {index} differs from the file's")
    stream = ffprobe_frames(path)
    if stream is not None:
        used.append("ffprobe")
        if stream.get("codec_name") != "apng":
            raise CheckFailure(f"{path.name}: ffprobe reads codec {stream.get('codec_name')!r}")
        if (stream.get("width"), stream.get("height")) != (movie.width, movie.height):
            raise CheckFailure(f"{path.name}: ffprobe reads {stream.get('width')}x{stream.get('height')}")
        if int(stream.get("nb_read_frames", -1)) != len(movie.frames):
            raise CheckFailure(
                f"{path.name}: ffprobe decoded {stream.get('nb_read_frames')} frames of {len(movie.frames)}"
            )
    return used


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--writer", type=Path, required=True, help="oa-formats-apng-test")
    parser.add_argument("--scratch-root", type=Path)
    arguments = parser.parse_args()
    if arguments.scratch_root:
        arguments.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="apng-decoders-", dir=arguments.scratch_root) as scratch:
        folder = Path(scratch)
        result = subprocess.run(
            [str(arguments.writer), "--write", str(folder)],
            capture_output=True,
            text=True,
            timeout=RUN_TIMEOUT_SECONDS,
            check=False,
        )
        if result.returncode != 0:
            print(result.stdout + result.stderr, end="")
            raise CheckFailure(f"the writer's test exited {result.returncode}")
        movies = sorted(folder.glob("*.png"))
        if len(movies) < 4:
            raise CheckFailure(f"the writer's test left {len(movies)} movies")
        decoders = set()
        for path in movies:
            used = check_movie(path)
            decoders.update(used)
            print(f"apng decoders: {path.name}: played by {', '.join(used)}")
    if decoders == {"apng_reader"}:
        print("apng decoders: skipped: neither Pillow nor ffprobe is installed")
        return 77
    print(f"apng decoders: {len(movies)} movies play in {', '.join(sorted(decoders))}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (CheckFailure, apng_reader.ApngError) as failure:
        print(f"apng decoders: {failure}")
        sys.exit(1)
