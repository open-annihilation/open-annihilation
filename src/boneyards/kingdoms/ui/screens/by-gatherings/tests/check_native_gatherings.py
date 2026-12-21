#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Use the War Room's gatherings, locator and Quick Play in the running game.

A Rover replay logs in a Beta Tester and answers each request. The check is
refused by a wrong password, finds a player, misses a battle, starts and stops
a Quick Play search, and makes and views a gathering. It then draws
the password dialogue with different words typed: words of one length must
give the same picture, so what was typed is hidden, and a shorter word
another. A description's first words must stand at the top of their box.
"""

import argparse
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[7] / "src/kingdoms/app/tests"))
from battle_steps import check, click, key, secondary  # noqa: E402
from check_native_start import region_digest  # noqa: E402

NAME = "native-kingdoms-warroom-gatherings"

WAIT = [None] * 8
ENTER = key(13, 40)
ESCAPE = key(27, 41)
TAB = key(9, 43)

# Middles of the war console's controls.
GATHERINGS = click(447, 113)
LOCATOR = click(585, 113)
ACTION = click(513, 369)
QUICK_PLAY = click(565, 432)
SECOND_GATHERING = click(440, 166)
# The menu of the first gathering, and its first line.
VIEW = [secondary(440, 150), click(500, 162)]
OKAY = click(503, 376)
CANCEL = click(142, 376)
GAME = click(289, 255)

# The update console's pass, then a name and a password typed on the login console.
LOG_IN = [*[None] * 67, click(199, 140), [{"kind": "text", "text": "oacheck"}], click(199, 203),
          [{"kind": "text", "text": "secret"}], OKAY]

# The first Escape closes the box that tells a new player of the Crusades.
OPEN = [None, click(518, 300), click(450, 43), *LOG_IN, *WAIT, *WAIT, ESCAPE, None,
        GATHERINGS, None]

# The password dialogue's edit, and the picture's width.
PASSWORD_EDIT = (242, 226, 158, 18)
PICTURE_WIDTH = 640
# The creation dialogue's description: its first line, and the rows under it.
DESCRIPTION_TOP = (314, 139, 200, 20)
DESCRIPTION_REST = (314, 162, 200, 100)


def typed(word):
    """Press each letter of a lower-case word."""
    return [key(ord(letter), 4 + ord(letter) - ord("a")) for letter in word]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file")
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]
    extra = ["--boneyards-replay", args.replay]

    ask = [*OPEN, SECOND_GATHERING, None]
    refused = [*ask, *typed("nope"), ENTER, *WAIT, ENTER, None]
    create = [ACTION, None, *typed("hall"), OKAY, *WAIT, *WAIT, *VIEW, None, CANCEL, None]
    find = [LOCATOR, ACTION, None, *typed("vera"), ENTER, *WAIT,
            ACTION, None, GAME, *typed("swamp"), ENTER, *WAIT, GATHERINGS, None]
    quick = [QUICK_PLAY, None, OKAY, *WAIT, CANCEL, None, ESCAPE, None]
    console = "Multiplayer screen bywarconsole"
    check(
        command, NAME, [*refused, *find, *quick, *create, ESCAPE, *WAIT], None,
        extra=extra,
        ordered=[
            "War Room: dossier loaded for oa_check (user 1).",
            console,
            "Multiplayer screen bypagemessagedialogue",
            console,
            "Multiplayer screen oa_by_gathering_password",
            "Multiplayer screen bypagemessagedialogue",
            console,
            "Multiplayer screen bylocatordialogue",
            console,
            "Multiplayer screen bylocatordialogue",
            console,
            "Multiplayer screen oa_by_quickplay",
            "Multiplayer screen oa_by_quickplay_searching",
            "Multiplayer screen oa_by_quickplay",
            console,
            "Multiplayer screen bygatheringcreatedialogue",
            console,
            "Multiplayer screen rc3line",
            "Multiplayer screen byviewgatheringdialogue",
            console,
            "Multiplayer screen selectgame",
            "War Room: session closed (logout received for user 1).",
        ],
        timeout=90,
    )

    seen = {}
    for word in ("", "nop", "nope", "wxyz"):
        pictures = []
        check(command, NAME, [*ask, *typed(word), None], None, extra=extra, snapshot=True,
              pictures=pictures, timeout=90)
        seen[word] = region_digest(pictures[0], PICTURE_WIDTH, *PASSWORD_EDIT)
    if seen["nope"] != seen["wxyz"]:
        sys.exit(f"{NAME}: the password dialogue shows what was typed")
    if len({seen[""], seen["nop"], seen["nope"]}) != 3:
        sys.exit(f"{NAME}: the password dialogue does not show an asterisk for each letter: {seen}")

    boxes = []
    for word in ("", "well"):
        pictures = []
        describe = [*OPEN, ACTION, None, TAB, TAB, *typed(word), None]
        check(command, NAME, describe, None, extra=extra, snapshot=True, pictures=pictures,
              timeout=90)
        boxes.append([region_digest(pictures[0], PICTURE_WIDTH, *box)
                      for box in (DESCRIPTION_TOP, DESCRIPTION_REST)])
    if boxes[0][0] == boxes[1][0] or boxes[0][1] != boxes[1][1]:
        sys.exit(f"{NAME}: a description does not start at the top of its box")
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
