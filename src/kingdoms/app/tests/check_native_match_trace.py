#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A match ticks exactly as the original game recorded it.

Each match starts from the recorded seed and takes the recorded orders at the
recorded tick. The trace digests, for every tick, the units, players and shots and
the state of both random streams. The expected values digest the original
game's own trace of the same match, a span of ticks at a time.

- huntress: Zhon on Black Heart Jungle. Her idle moves draw from the second
  random stream, so an idle move at another tick changes the digest.
- construction: Aramon on Inner Circle. The monarch is ordered, after tick
  400, to build a Watch Tower. Every spark draws twice from the first random
  stream, so a spark made or ended at another tick changes the digest.
- early-tower: Aramon on Inner Circle. The monarch is ordered to build the
  same tower after tick 1. The tower is begun at tick 43,
  while the picture count of the load screen still holds the detail down, and
  its sparks are then limited to 12 instead of 25.
- march: Aramon on Abnar's Terrace. The monarch is ordered to walk after tick
  1, the first tick of a frame of two. The order leaves the frame whole: sight
  is copied once a frame, so a split frame changes the unit digest at tick 2.
- defeat: Aramon on Inner Circle. The monarch crosses to the enemy and dies at
  tick 4560. The recorded game plays on, and so does the match.
"""

import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline  # noqa: E402,F401  adds the offline flags to the game's command

SPANS = {"defeat": 475}
SECTIONS = (0, 1, 4, 5, 6)


def click(x, y):
    return [{"kind": "pointer_move", "x": x, "y": y}, {"kind": "button_down"}, {"kind": "button_up"}]


MATCHES = {
    "huntress": ("Black Heart Jungle", "Zhon", 1, {"steps": [], "moves": []}, [
        "8b948646ce8e9f72", "82d8070788a89e5b", "df92f37747d21214", "e6d3dd63c6b9a2af",
        "c22a8e2435755272",
    ]),
    "construction": ("Inner Circle", "Aramon", 1, {"moves": [], "steps": [
        # The monarch, the Watch Tower's picture and its site, all after tick 400.
        {"frame": 401, "events": click(256, 185) + click(224, 405) + click(352, 185)},
        {"frame": 403, "events": click(120, 300)[:1]},
    ]}, [
        "eccb7745dfdadbfb", "d25a933739f95611", "14379931844d0fce", "48fbfc4f4a4c8d3d",
        "945c352ac87d1041", "61437da1c1f75776", "2be4ed5f1df56103", "011f6c89710f277a",
        "abbec061d6daba90", "3a491ec8e0470585", "1b91ed450e595d79", "bc94ec44eebf743e",
        "a7c89798e24ba54a", "56b5b6c897e5abb8", "7a6c0a73e17b1331",
    ]),
    "early-tower": ("Inner Circle", "Aramon", 7, {
        "steps": [], "moves": [{"tick": 1, "slot": 127, "x": 34, "z": 164, "build": "ARAAT"}],
    }, [
        "aed2ca6679d5a49f", "dc4058a051027792", "9a1d32780c566fe3", "fe0113a8f02d5aba",
        "d44ded4a2c1efe43",
    ]),
    "march": ("Abnar's Terrace", "Aramon", 7, {
        "steps": [], "moves": [{"tick": 1, "slot": 127, "x": 41, "z": 190}],
    }, [
        "f52c1db8a74d33e6",
    ]),
    "defeat": ("Inner Circle", "Aramon", 7, {
        "steps": [], "play_past_end": True, "moves": [
            {"tick": 1, "slot": 127, "x": 154, "z": 164},
            {"tick": 1280, "slot": 127, "x": 154, "z": 135},
            {"tick": 1610, "slot": 127, "x": 162, "z": 131},
            {"tick": 1770, "slot": 127, "x": 162, "z": 36},
            {"tick": 2810, "slot": 127, "x": 151, "z": 36},
            {"tick": 2960, "slot": 127, "x": 141, "z": 36, "build": "ARANGATE"},
        ],
    }, [
        "10e9ba8c0581b7ba", "e22853ab11dcdc6c", "b28e850dd3bfd0ac", "676713bca8929968",
        "cae1ce522027432f", "c731711bcfd00b74", "f4db9cec68837eb7", "da6c46853d71b5f1",
        "3ff1d2fbf9923f6b", "56bcd254acdcfff3",
    ]),
}


def digests(trace, ticks, span):
    """One digest for each span of ticks, over the records the original's trace has."""
    records = {}
    for at in range(16, len(trace) - 23, 24):
        kind, tick, section = struct.unpack_from("<3I", trace, at)
        records[tick, kind, section if kind == 16 else 0] = trace[at:at + 24]
    found = []
    for first in range(1, ticks + 1, span):
        digest = hashlib.sha256()
        for tick in range(first, min(first + span, ticks + 1)):
            for key in ((tick, 1, 0), *((tick, 16, section) for section in SECTIONS)):
                digest.update(records.get(key, b"missing"))
        found.append(digest.hexdigest()[:16])
    return found


def main():
    name, game = sys.argv[1:3]
    terrain, side, seed, script, expected = MATCHES[name]
    span = SPANS.get(name, 60)
    ticks = len(expected) * span
    with tempfile.TemporaryDirectory(prefix="oa-match-trace-") as folder:
        folder = Path(folder)
        events = folder / "events.json"
        events.write_text(json.dumps(
            {**script, "sides": {"player": side, "computer": "Taros"}}))
        trace = folder / "match.oat"
        result = subprocess.run(
            [game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check", "--frames", "1",
             "--renderer=software", "--resolution", "640x480", "--terrain", terrain, "--seed", str(seed),
             "--match-ticks", str(ticks), "--snapshot", str(folder / "match.k16"),
             "--input-events", str(events), "--trace-digest", str(trace)],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace",
            env=dict(os.environ, HOME=str(folder), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            timeout=240, check=False)
        if result.returncode or not trace.is_file():
            print(result.stdout)
            sys.exit(f"the match did not run: exit {result.returncode}")
        found = digests(trace.read_bytes(), ticks, span)
    for index, (got, want) in enumerate(zip(found, expected)):
        if got != want:
            sys.exit(f"ticks {index * span + 1} to {(index + 1) * span}: digest {got}, the original's is {want}")
    print(f"{name}: {ticks} ticks as recorded")


if __name__ == "__main__":
    main()
