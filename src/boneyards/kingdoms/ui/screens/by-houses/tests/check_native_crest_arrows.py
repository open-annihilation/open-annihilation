#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check both ends of the icon colour slider while creating a house."""

import argparse
import os
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "warroom/tests"))
from check_native_houses import (  # noqa: E402
    CREATE, ENTER_HOUSE, PICTURE_WIDTH, SUBMIT, WAIT, drag, house_request,
)
from battle_steps import check, click  # noqa: E402
from check_native_start import region_digest  # noqa: E402

NAME = "native-kingdoms-crest-arrows"
CREST = "Multiplayer screen byhcrestdialogue"
OPEN = [*ENTER_HOUSE, CREATE, None]
COLOUR = (206, 243, 212, 13)
DECREMENT = click(212, 249)
INCREMENT = click(412, 249)
LOCK = click(426, 249)
TO_LAST = drag((224, 249), (405, 249))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", required=True)
    parser.add_argument("--replay", required=True)
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute", "--boneyards-replay", args.replay]

    def submit(steps, code):
        """Read the chosen colour in the request for the closest crest."""
        request = house_request(f"<S:command=find_house><U:crest_code={code}><S:type=default_crest>")
        check(command, NAME, [*OPEN, *steps, None, SUBMIT, *WAIT], None,
              ordered=[CREST, request], timeout=90)

    def face(steps):
        """Look at the slider before Submit clears the lock box."""
        pictures = []
        away = [{"kind": "pointer_move", "x": 400, "y": 400}]
        check(command, NAME, [*OPEN, *steps, away, None], None, CREST,
              snapshot=True, pictures=pictures, timeout=90)
        return region_digest(pictures[0], PICTURE_WIDTH, *COLOUR)

    submit(TO_LAST, "e00")
    submit([*TO_LAST, INCREMENT], "0")
    submit([DECREMENT], "e00")

    locked = [LOCK, None, DECREMENT]
    grey = face([LOCK])
    if grey == face([]):
        sys.exit(f"{NAME}: locking the icon colour did not change the slider face")
    if grey != face(locked):
        sys.exit(f"{NAME}: the locked colour slider did not stay grey")
    submit(locked, "0")
    print(f"{NAME}: icon colour 14 to 0 and 0 to 14, locked at 0")


if __name__ == "__main__":
    main()
