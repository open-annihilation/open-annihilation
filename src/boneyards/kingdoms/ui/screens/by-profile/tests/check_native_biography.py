#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Open a six-row biography and a seven-row one through News and Edit Profile."""

import argparse
import os
from pathlib import Path
import shutil
import sys
import tempfile

NEWS_TESTS = Path(__file__).resolve().parents[2] / "by-nni" / "tests"
sys.path.insert(0, str(NEWS_TESTS))
import check_native_news as news  # noqa: E402
from battle_steps import check, click, key  # noqa: E402

NAME = "native-kingdoms-warroom-biography"
SIX = ("day and by night, in the rain and in the snow, with a lamp and a horn and an "
       "old dog that sleeps by the door while the riders come and go.")
SEVEN = "A long life at the gate, by " + SIX
# The bounds of the white letters on the six visible lines, first and last
# pixels included. The seventh line brings the first one out of view.
VISIBLE = [(138, 208, 284, 219), (137, 225, 294, 235), (138, 242, 291, 253),
           (138, 259, 290, 270), (138, 276, 289, 284), (138, 293, 179, 304)]


def biography(picture, max_grey):
    """Find the white text bounds and the top left of each two-by-twelve grey caret."""
    pixels = picture.split(b"\n", 3)[3]
    rows = []
    grey = set()
    for y in range(205, 316):
        line = pixels[y * 640 * 3:(y + 1) * 640 * 3]
        ink = [x for x in range(130, 322) if min(line[x * 3:x * 3 + 3]) > 190]
        grey.update((x, y) for x in range(130, 322)
                    if all(180 <= c <= max_grey for c in line[x * 3:x * 3 + 3]))
        if ink:
            left, top, right = ink[0], y, ink[-1]
            if rows and rows[-1][3] == y - 1:
                x1, top, x2, _ = rows.pop()
                left, right = min(x1, left), max(x2, right)
            rows.append((left, top, right, y))
    carets = [(x, y) for x, y in grey
              if all((x + dx, y + dy) in grey for dx in range(2) for dy in range(12))]
    return rows, carets


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", required=True)
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]
    edit = [*news.OPEN, news.NEWS, *news.WAIT, news.PROFILE, *news.WAIT, news.ACTION, *news.WAIT]
    with tempfile.TemporaryDirectory() as folder:
        shutil.copytree(NEWS_TESTS / "data", folder, dirs_exist_ok=True)
        replay = Path(folder) / "kingdoms_news.replay"
        replies = replay.read_text(encoding="utf-8")
        failures = []
        typing = [click(158, 239), [{"kind": "text", "text": " Yes"}]]
        left = [click(158, 239)] + [key(0x40000050, 80)] * 12
        for text, steps, expected in (
            (SIX, [], VISIBLE),
            (SEVEN, [], VISIBLE),
            (SEVEN, typing, [*VISIBLE[:-1], (138, 293, 203, 304)]),
            (SEVEN, left, VISIBLE),
        ):
            replay.write_text(replies + f"\nprofile 1 BIOBOX string {text}\n", encoding="utf-8")
            pictures = []
            check(command, NAME, [*edit, *steps, news.AWAY, None], None, snapshot=True, pictures=pictures,
                  extra=["--boneyards-replay", str(replay)], ordered=[news.screen("byprofileeditdialogue")])
            # Inside the text the caret is a shade lighter where it crosses a letter.
            rows, carets = biography(pictures[0], 200 if steps == left else 190)
            if rows != expected:
                failures.append(f"{text[:12]}... expected {expected}, got {rows}")
            if steps == typing and carets != [(205, 292)]:
                failures.append(f"expected the caret at (205, 292) after typing, got {carets}")
            if steps == left and (len(carets) != 1 or carets[0][1] != 275):
                failures.append(f"expected the caret on the fifth visible line after Left, got {carets}")
        if failures:
            sys.exit(f"{NAME}:\n" + "\n".join(failures))
    print(f"{NAME}: six rows open at the first, seven at the second and Left keeps the view")


if __name__ == "__main__":
    main()
