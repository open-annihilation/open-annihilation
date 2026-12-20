#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Press the War Room control on Kingdoms' connection screen under a Rover replay.

Opens Multiplayer (selectgame) and presses the War Room control (Boneyards).
The session opens with the Kingdoms profile (port 9120, HousesManager), the
first console (byupdateconsole) shows, and the replay logs in and gives the
dossier. Escape leaves, and the session closes once the replay has received
the logout. This machine needs a network interface that is up: without one
the game asks first, as it does for a player. A second run names a replay
that does not exist and must end at the start with the reason.
"""

import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "src/kingdoms/app/tests"))
from battle_steps import check, click, key, native_offline  # noqa: E402

NAME = "native-kingdoms-warroom-entry"


def refuse_missing_replay(command, folder):
    """A replay that cannot be read ends the start, not the War Room entry."""
    home = Path(folder)
    result = subprocess.run(
        [*command, "--boneyards-replay", home / "missing.replay",
         "--preferences-file", native_offline.ensure(home / "preferences.conf"), "--frames", "1"],
        env=dict(os.environ, HOME=folder, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
        capture_output=True, timeout=60, check=False,
    )
    if result.returncode != 1 or b"--boneyards-replay: " not in result.stderr:
        sys.exit(f"{NAME} missing replay exited {result.returncode}\n{result.stdout!r}\n{result.stderr!r}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file")
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]

    # The replay answers the login and the dossier over the four frames the
    # console is open, and the logout over the frames after Escape.
    steps = [None, click(518, 300), click(450, 43), None, None, None, None, key(27, 41),
             None, None, None, None]
    check(
        command, NAME, steps, None,
        extra=["--boneyards-replay", args.replay],
        ordered=[
            "Multiplayer screen selectgame",
            "War Room: session opened (port 9120, service HousesManager).",
            "Multiplayer screen byupdateconsole",
            "War Room: logged in (user 1).",
            "War Room: dossier loaded for oa_check (user 1).",
            "Multiplayer screen selectgame",
            "War Room: session closed (logout received for user 1).",
        ],
        without=["The War Room is not in this build."],
        timeout=90,
    )
    with tempfile.TemporaryDirectory() as folder:
        refuse_missing_replay(command, folder)
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
