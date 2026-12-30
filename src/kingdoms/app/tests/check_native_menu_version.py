#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The main menu names this build beside the game's version, at both window sizes and in every language."""

import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline  # noqa: E402

# The languages the Kingdoms menus ship.
LANGUAGES = ("english", "french", "german", "italian", "spanish")
VERSION_LINE = 'text "v4.0BB  Open Annihilation v'


def run(command, home, extra):
    """Start the menu and return its report."""
    home.mkdir(parents=True, exist_ok=True)
    preferences = native_offline.ensure(home / "preferences.conf")
    result = subprocess.run(
        [*command, "--preferences-file", str(preferences), *extra],
        env=dict(
            os.environ,
            HOME=str(home),
            CFFIXED_USER_HOME=str(home),
            SDL_VIDEO_DRIVER="dummy",
            SDL_AUDIO_DRIVER="dummy",
            SDL_RENDER_DRIVER="software",
        ),
        capture_output=True,
        text=True,
        timeout=90,
        check=False,
    )
    errors = re.sub(
        r"^open-annihilation: device budget: [^\n]*\n", "", result.stderr, count=1, flags=re.M
    )
    if result.returncode or errors.strip():
        sys.exit(f"exited {result.returncode}\n{result.stdout}\n{errors}")
    return result.stdout


def ppm_size(path):
    """Width and height of a binary PPM."""
    data = path.read_bytes()
    fields = data.split(maxsplit=4)
    if len(fields) < 4 or fields[0] != b"P6" or fields[3] != b"255":
        sys.exit(f"{path} is not a binary PPM")
    return int(fields[1]), int(fields[2])


def main(argv):
    """Check the version line on the menu the player sees."""
    if "--" not in argv:
        sys.exit("the game and its arguments follow --")
    command = argv[argv.index("--") + 1 :]
    root = Path(argv[1])
    for language in LANGUAGES:
        report = run(
            command,
            root / language,
            ["--headless-check", "--language", language],
        )
        if VERSION_LINE not in report:
            sys.exit(f"{language} menu has no Open Annihilation version:\n{report}")
    wide = root / "wide.ppm"
    report = run(
        command,
        root / "wide",
        ["--resolution", "1920x1080", "--frames", "3", "--snapshot", str(wide), "--language", "french"],
    )
    if VERSION_LINE not in report:
        sys.exit(f"wide menu has no Open Annihilation version:\n{report}")
    if ppm_size(wide) != (1920, 1080):
        sys.exit(f"wide snapshot is {ppm_size(wide)}, not 1920x1080")
    small = root / "small.ppm"
    report = run(
        command,
        root / "small",
        ["--resolution", "640x480", "--frames", "3", "--snapshot", str(small)],
    )
    if VERSION_LINE not in report:
        sys.exit(f"640 menu has no Open Annihilation version:\n{report}")
    if ppm_size(small) != (640, 480):
        sys.exit(f"640 snapshot is {ppm_size(small)}, not 640x480")


if __name__ == "__main__":
    main(sys.argv)
