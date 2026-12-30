#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Cycle the Darien map's markers and watch the selected territory flash.

The view opens on Torcairn, the first contested territory. The recorded war
gives it to Honor, so the check takes it away again. Geola's Inlet is contested,
active and needed by both sides. The two maps show the fires again after the
third press, with no trace of the strategic points.
"""

import argparse
import os
from pathlib import Path
import sys
import tempfile

TESTS = Path(__file__).resolve().parent
META = TESTS.parents[1] / "ui/screens/by-meta/tests"
sys.path.insert(0, str(META))
from check_native_crusades import FLASH_ENDS, METAGAME, NOTICE_OK, OPEN, PAGE_OK, WAIT, rest  # noqa: E402
from battle_steps import check, key, ppm_pixel  # noqa: E402

NAME = "native-kingdoms-warroom-crusades-markers"
ENTER = [*OPEN, NOTICE_OK, None, PAGE_OK, METAGAME, *WAIT, *WAIT, rest(300, 100)]
TILDE = key(ord("~"), 53)


def war_replay():
    """Keep the console's login and entry. Supply the war's owners, activity and overview."""
    console = (META / "data/kingdoms_meta_console.replay").read_bytes()
    # The activity pairs include bytes outside the text encoding.
    war = (TESTS / "data/territory_answers.replay").read_bytes().split(b"\n")
    rows = console.split(b"\n")
    first = next(i for i, row in enumerate(rows) if b"command=terr_allegiance>" in row)
    owners, activity, overview = (
        next(row for row in war if command in row)
        for command in (b"command=terr_allegiance>", b"command=terr_activity>",
                        b"command=metagame_overview>")
    )
    # Torcairn is the first territory. It is contested, and no battle was fought there.
    owners = owners.replace(b"<S:allegiances=H", b"<S:allegiances=C")
    activity = activity.replace(b"<S:info=", b"<S:info=\x01A")
    rows[first:first + 2] = [owners, activity, overview]
    return b"\n".join(rows)


def sample(picture, x, y):
    """Read the three five-bit channels of an opaque map pixel."""
    r, g, b = ppm_pixel(picture, x, y)
    return 0x8000 | (r >> 3) << 10 | (g >> 3) << 5 | (b >> 3)


def expect(picture, label, x, y, *wanted):
    """Check a horizontal strip of installed picture colours."""
    seen = tuple(sample(picture, x + i, y) for i in range(len(wanted)))
    if seen != wanted:
        sys.exit(f"{NAME}: {label} at {x},{y} shows {list(map(hex, seen))}, "
                 f"expected {list(map(hex, wanted))}")


def check_selection(picture):
    """CursorAttack's centre and its two neighbours in all ten frames."""
    centre = tuple(sample(picture, x, 281) for x in (258, 259, 260))
    if centre not in ((0x8000, 0xFFFF, 0x8000), (0xCE73, 0x8000, 0x8000),
                      (0x8000, 0x8000, 0xCA53)):
        sys.exit(f"{NAME}: no selection at Torcairn, centre {list(map(hex, centre))}")


def check_small_fires(picture, count):
    """Seven territories tie at fourteen battles. Five get MiniFire on the small map."""
    places = ((463, 147), (511, 202), (605, 197), (580, 134), (596, 122), (526, 141), (586, 192))
    # Pixels just above and at the origin of each of MiniFire's five frames.
    frames = {(0xFF00, 0xFEA3), (0xFEC0, 0xF6E4), (0xFE22, 0xF220),
              (0xFE80, 0xF625), (0xFA82, 0xF684)}
    seen = [(sample(picture, x, y - 1), sample(picture, x, y)) for x, y in places]
    if sum(pair in frames for pair in seen) != count:
        sys.exit(f"{NAME}: expected {count} small fires, saw "
                 f"{[(place, hex(a), hex(b)) for place, (a, b) in zip(places, seen)]}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--game", required=True)
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--skip-intro", "--mute"]

    def look(presses, paced=False):
        """Run the same visit to the requested key press, then capture the whole frame."""
        pictures = []
        steps = [*ENTER, *([TILDE, None] * presses), None]
        if paced:
            steps.extend([None] * FLASH_ENDS)
        check(command if paced else [*command, "--headless-check"], NAME, steps, None,
              "Multiplayer screen bymetaconsole", extra=["--boneyards-replay", replay],
              snapshot=True, pictures=pictures, timeout=90)
        check_selection(pictures[0])
        return pictures[0]

    with tempfile.TemporaryDirectory() as folder:
        replay = Path(folder) / "war.replay"
        replay.write_bytes(war_replay())
        # Darien.def places Torcairn at 232,387 and Geola's Inlet at 330,359.
        # The opening window starts on map row 220, at 28,114 in the console.
        opened = look(0)
        bars, names, returned = look(1), look(2), look(3)
        for fires in (opened, returned):
            # These pixels stay the same throughout each flame's animation.
            expect(fires, "Geola's Inlet, Activity Mod", 357, 253, 0xEF11, 0xF355)
            expect(fires, "Ensor Copse, Activity Maximum", 169, 282, 0xDEF7, 0xDAF9)
            # ContestedMap.png shows through where the strategic point was.
            expect(fires, "clear of the strategic point", 363, 262, 0xC861, 0xC461)
            check_small_fires(fires, 5)

        # The scale's two rims and the colours recorded at strength one.
        expect(bars, "Geola's Inlet, Honor", 348, 253, 0xB148, 0x8000, 0xA567)
        expect(bars, "Geola's Inlet, Terror", 370, 253, 0xACE5, 0x8000, 0xB148)
        check_small_fires(bars, 0)

        expect(names, "Geola's Inlet, StrategicPoint", 363, 262, 0xE421, 0xEC20)
        expect(names, "Whisper Hills, StrategicPoint_h", 267, 364, 0xC667, 0xBE47)
        expect(names, "Geola's Inlet, StrategicPointJr", 480, 145, 0xF800)
        expect(names, "Whisper Hills, StrategicPointJr_h", 471, 156, 0xC667)
        # The top of the E in Ensor Copse, in the metamap font.
        expect(names, "Ensor Copse caption", 148, 264, 0x8842, 0xFFF6, 0xFFF6)
        check_small_fires(names, 0)

        # ContestedMap.png at 252,387 is four columns beyond the selection box.
        expect(opened, "lit Torcairn", 280, 281, 0xC4A7, 0xC4A7)
        expect(look(0, paced=True), "unlit Torcairn", 280, 281, 0xC461, 0xC461)
    print(f"{NAME}: fires, scales, strategic points and names, fires again, selection and flash")


if __name__ == "__main__":
    main()
