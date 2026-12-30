# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play back a video the game made, for the native checks of both games."""

import subprocess
import sys


def decoded(video, *arguments):
    """What the installed ffmpeg makes of a video, on its standard output."""
    run = subprocess.run(["ffmpeg", "-v", "error", "-i", str(video), *arguments, "-"],
                         capture_output=True, timeout=120, check=False)
    if run.returncode or run.stderr:
        sys.exit(f"{video.name} does not play: {run.stderr.decode(errors='replace')}")
    return run.stdout
