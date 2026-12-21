#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Enter the Darien Crusades in the running game and use the territory map.

A Rover replay logs in and answers the Crusades' requests. The check enters
the Crusades, moves the map's window with the small map, chooses a territory,
opens the Crusades' war room and comes back, and leaves by the leave box. The
drawn console must change its map and its small map's frame when the window
moves, and nothing beside them.
"""

import argparse
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[7] / "src/kingdoms/app/tests"))
from battle_steps import check, click, key  # noqa: E402
from check_native_start import region_digest  # noqa: E402

NAME = "native-kingdoms-warroom-crusades"

WAIT = [None] * 8
# The update console's pass, then a name and a password typed on the login console.
LOG_IN = [*[None] * 67, click(199, 140), [{"kind": "text", "text": "oacheck"}], click(199, 203),
          [{"kind": "text", "text": "secret"}], click(503, 376)]
OPEN = [None, click(518, 300), click(450, 43), *LOG_IN, *WAIT, *WAIT]
PAGE_OK = click(460, 235)
METAGAME = click(141, 432)
SMALL_MAP = click(530, 163)
ELSEWHERE = click(490, 190)
TERRITORY = click(234, 245)
NOTICE_OK = key(13, 40)
WAR_CONSOLE = click(251, 417)
# The Crusades button of the Crusades' war room.
CRUSADES = click(74, 432)
WAR_ROOM = click(139, 431)
LEAVE_OK = click(460, 235)

PICTURE_WIDTH = 640
MAP = (28, 114, 412, 262)
SMALL = (452, 114, 158, 101)
# The labels beside the map, and the buttons under it.
LABELS = (452, 226, 160, 134)
BUTTONS = (28, 400, 570, 60)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file")
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]
    extra = ["--boneyards-replay", args.replay]
    enter = [*OPEN, PAGE_OK, METAGAME, *WAIT, *WAIT]

    check(
        command, NAME,
        [*enter, SMALL_MAP, TERRITORY, None, NOTICE_OK, *WAIT, WAR_CONSOLE, *WAIT, PAGE_OK,
         CRUSADES, *WAIT, WAR_ROOM, None, LEAVE_OK, *WAIT],
        None,
        extra=extra,
        ordered=[
            "War Room: dossier loaded for oa_check (user 1).",
            "Multiplayer screen bywarconsole",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen ok",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen bymetawarconsole",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen bymetaleave",
            "Multiplayer screen bywarconsole",
        ],
        timeout=90,
    )

    shown = []
    # The pointer stays on the small map both times.
    for place in (ELSEWHERE, SMALL_MAP):
        pictures = []
        check(command, NAME, [*enter, place, None, None], None, extra=extra, snapshot=True,
              pictures=pictures, timeout=90)
        shown.append([region_digest(pictures[0], PICTURE_WIDTH, *box)
                      for box in (MAP, SMALL, LABELS, BUTTONS)])
    if shown[0][0] == shown[1][0] or shown[0][1] == shown[1][1]:
        sys.exit(f"{NAME}: the small map does not move the map's window: {shown}")
    if shown[0][2:] != shown[1][2:]:
        sys.exit(f"{NAME}: the map is drawn over the console beside it: {shown}")
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
