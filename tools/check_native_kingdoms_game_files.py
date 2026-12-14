#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive Game files in a new home and reopen its Kingdoms copy without the source."""

import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import native_offline


def main():
    with tempfile.TemporaryDirectory() as scratch:
        home = Path(scratch).resolve()
        env = dict(os.environ, HOME=str(home), SDL_VIDEO_DRIVER="dummy",
                   SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software",
                   XDG_DATA_HOME=str(home / "offline-data"), XDG_CONFIG_HOME=str(home / "config"))
        source = env.pop("OA_KINGDOMS_GAME_DIR")
        preferences = native_offline.ensure(home / "preferences.conf")
        common = [*sys.argv[1:], "--preferences-file", str(preferences),
                  "--skip-intro", "--mute"]
        result = subprocess.run(
            [*common, "--check-game-files", "--game-files-route", "folder",
             "--game-files-source", source, "--frames", "3"],
            cwd=home, env=env, stdout=subprocess.PIPE, text=True)
        print(result.stdout, end="", flush=True)
        result.check_returncode()
        if "game-files check: kingdoms: passed" not in result.stdout:
            sys.exit("Game files did not finish")
        if not (home / "Open Annihilation" / "Kingdoms" / "data.hpi").is_file():
            sys.exit("The checked copy is missing")
        picture = home / "menu.ppm"
        subprocess.run([*common, "--headless-check", "--snapshot", str(picture)],
                       cwd=home, env=env, check=True)
        digest = hashlib.sha256(picture.read_bytes()).hexdigest()
        if digest != "ed656c3e0db7b28fd58d3c3a176128620eb98f70266c06425e5f8df073f82a54":
            sys.exit(f"Unexpected Kingdoms main menu: {digest}")
        print(f"Kingdoms main menu from copy: {digest}")


if __name__ == "__main__":
    main()
