#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Press the War Room control on Kingdoms' connection screen under a Rover replay.

Opens Multiplayer (selectgame) and presses the War Room control (Boneyards).
The session opens with the Kingdoms profile (port 9120, HousesManager), the
first console (byupdateconsole) shows, and the replay logs in and gives the
dossier, with which the War Room console opens. Its Back leaves, and the session
closes once the replay has received the logout.
Another run opens the console's battles over a recorded list, tries the wrong
password of a locked battle, looks at one in progress and hosts one. This
machine needs a network interface that is up: without one the game asks first,
as it does for a player. A last run names a replay that does not exist and
must end at the start with the reason.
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
ESCAPE = key(27, 41)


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


def check_entry(command, replay):
    """The War Room console opens with the dossier, and Back leaves."""
    # The replay answers the login and the dossier over the four frames the
    # console is open, and the logout over the frames after Escape, its Back.
    steps = [None, click(518, 300), click(450, 43), *[None] * 6, ESCAPE, *[None] * 5]
    check(
        command, NAME, steps, None,
        extra=["--boneyards-replay", replay],
        ordered=[
            "Multiplayer screen selectgame",
            "War Room: session opened (port 9120, service HousesManager).",
            "Multiplayer screen byupdateconsole",
            "War Room: logged in (user 1).",
            "War Room: dossier loaded for oa_check (user 1).",
            "Multiplayer screen bywarconsole",
            "Multiplayer screen selectgame",
            "War Room: session closed (logout received for user 1).",
        ],
        without=["The War Room is not in this build."],
        timeout=90,
    )


def check_battles(command, replay):
    """Mouse and keys take a player through each of the battle dialogues."""
    def row(index):
        """Two clicks on a row of the battles window, in one frame."""
        return click(460, 149 + index * 17) * 2

    def typed(text):
        return [key(ord(letter), ord(letter) - ord("a") + 4) for letter in text]

    battles = click(530, 110)
    okay = click(503, 376)
    steps = [
        None, click(518, 300), click(450, 43), *[None] * 10, battles, *[None] * 36,
        # The locked battle, its password and the service's answer.
        row(2), *[None] * 4, okay, None, *typed("oak"), click(400, 291), *[None] * 6,
        key(13, 40), None,
        # The one in progress.
        row(5), *[None] * 8, okay, None,
        # A battle of the player's own.
        click(510, 368), None, *typed("dawn"), None, okay, *[None] * 6,
    ]
    check(
        command, NAME, steps, None,
        extra=["--boneyards-replay", replay],
        ordered=[
            "Multiplayer screen bywarconsole",
            "Multiplayer screen bybattleformingdialogue",
            "Multiplayer screen oa_by_battle_password",
            "Multiplayer screen bywarconsole",
            "Wrong password for game",
            "Multiplayer screen bywarconsole",
            "Multiplayer screen bybattleinprogressdialogue",
            "Multiplayer screen bywarconsole",
            "Multiplayer screen bybattlehostdialogue",
            "Multiplayer screen bywarconsole",
        ],
        timeout=90,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file of a login")
    parser.add_argument("--battles", required=True, help="Rover replay file with battles")
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]

    check_entry(command, args.replay)
    check_battles(command, args.battles)
    with tempfile.TemporaryDirectory() as folder:
        refuse_missing_replay(command, folder)
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
