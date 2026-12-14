#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive the chooser before the first runtime, then start again with the same profile."""

import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import native_offline


def check(game, device, choice, presses):
    """Choose a game, then check the remembered game and an explicit override."""
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        profile = root / "preferences.conf"
        events = root / "choose.json"
        events.write_text(json.dumps({"choose": presses, "steps": []}), encoding="utf-8")
        env = dict(os.environ, HOME=directory, XDG_DATA_HOME=str(root / "offline-data"),
                   XDG_CONFIG_HOME=str(root / "config"), SDL_VIDEO_DRIVER="dummy",
                   SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software")
        command = [game, "--skip-intro", "--mute", "--frames", "2",
                   "--game-dir", env["OA_GAME_DIR"], "--preferences-file", str(profile)]

        def play(expected, *extra):
            args = command.copy()
            if "--game" in extra and expected == "kingdoms":
                args[args.index("--game-dir") + 1] = env["OA_KINGDOMS_GAME_DIR"]
            run = subprocess.run([*args, *extra], env=env, cwd=root, stdin=subprocess.DEVNULL,
                                 capture_output=True, text=True, timeout=60)
            if run.returncode or ("Archives mounted: 16" in run.stdout) != (expected == "kingdoms"):
                sys.exit(f"{device} failed to start {expected} ({run.returncode})\n"
                         f"{run.stdout}\n{run.stderr}")
            return run.stdout

        first = play(choice, "--input-events", str(events))
        if "oa_choose_game neutral totala-play 160x44 kingdoms-play 160x44" not in first:
            sys.exit(f"Missing neutral game chooser for {device}: {first}")
        saved = f'"open-annihilation.last-game" "{choice}"'
        if saved not in profile.read_text(encoding="utf-8"):
            sys.exit(f"Choice was not remembered for {device}")
        if "oa_choose_game" in play(choice):
            sys.exit("The chooser appeared again")
        other = "totala" if choice == "kingdoms" else "kingdoms"
        if "oa_choose_game" in play(other, "--game", other):
            sys.exit("The command line did not bypass the chooser")
        if saved not in profile.read_text(encoding="utf-8"):
            sys.exit("An explicit game overwrote the player's choice")
        print(f"{device} chose {choice}, remembered it and honoured --game {other}")


def locate(game):
    """Choose the missing Kingdoms folder and drive the normal Game files check."""
    with tempfile.TemporaryDirectory() as home:
        root = Path(home)
        events = root / "locate.json"
        events.write_text(json.dumps({"choose": [
            {"kind": "key_down", "scancode": 79},
            {"kind": "key_down", "scancode": 40}
        ], "steps": []}), encoding="utf-8")
        env = dict(os.environ, HOME=home, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                   SDL_RENDER_DRIVER="software", XDG_DATA_HOME=str(root / "offline-data"),
                   XDG_CONFIG_HOME=str(root / "config"))
        source = env.pop("OA_KINGDOMS_GAME_DIR")
        command = [game, "--skip-intro", "--mute", "--preferences-file", str(root / "prefs"),
                   "--check-game-files", "--game-files-source", source, "--game-files-route",
                   "folder", "--input-events", str(events), "--frames", "3"]
        run = subprocess.run(command, cwd=root, env=env, capture_output=True, text=True, timeout=240)
        copy = root / "Open Annihilation" / "Kingdoms" / "data.hpi"
        if (run.returncode or "kingdoms-play 160x44 Locate…" not in run.stdout or
                "game-files check: kingdoms: passed" not in run.stdout or not copy.is_file()):
            sys.exit(f"Locate did not import Kingdoms ({run.returncode})\n{run.stdout}\n{run.stderr}")
        print("Locate opened Game files and installed Kingdoms")


if __name__ == "__main__":
    locate(sys.argv[1])
    check(sys.argv[1], "key", "kingdoms", [{"kind": "key_down", "scancode": code}
                                           for code in (79, 40)])
    check(sys.argv[1], "pad", "totala", [{"kind": "pad_down", "button": name}
                                         for name in ("right", "left", "a")])
    check(sys.argv[1], "touch", "kingdoms", [{"kind": kind, "x": 537, "y": 303}
                                             for kind in ("finger_down", "finger_up")])
