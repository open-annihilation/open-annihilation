#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check the installed Kingdoms demo and the opponent notice in the menu frame."""

import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline


def menu(command, home, click):
    """Draw the opponent button with the pointer in the same place for both runs."""
    point = {"x": 518, "y": 300}
    steps = [{"frame": 1, "events": [{"kind": "pointer_move", **point}]}]
    if click:
        steps.append({"frame": 2, "events": [{"kind": "button_down"}, {"kind": "button_up"}]})
    script = home / "pointer.json"
    script.write_text(json.dumps({"steps": steps}), encoding="utf-8")
    picture = home / ("clicked.ppm" if click else "hover.ppm")
    preferences = native_offline.ensure(home / "preferences.conf")
    result = subprocess.run(
        [*command, "--preferences-file", preferences, "--frames", "2", "--input-events", script, "--snapshot", picture],
        env=dict(os.environ, HOME=str(home)), capture_output=True, text=True, timeout=50, check=False,
    )
    errors = re.sub(r"^open-annihilation: device budget: [^\n]*\n", "", result.stderr,
                    count=1, flags=re.M)
    if result.returncode or errors:
        sys.exit(f"demo exited {result.returncode}: {result.stderr}")
    if not result.stdout.startswith("Total Annihilation: Kingdoms demo\nArchives mounted: 1\nmain menu\n"):
        sys.exit(result.stdout)
    notice = "The full game adds LAN and Internet play, more maps and longer campaigns."
    if (notice in result.stdout) != click or 'text "v2.0 Demo": its text is drawn.' not in result.stdout:
        sys.exit(result.stdout)
    header, width, height, maximum, rgb = picture.read_bytes().split(maxsplit=4)
    if (header, width, height, maximum) != (b"P6", b"640", b"480", b"255") or len(rgb) != 640 * 480 * 3:
        sys.exit("Missing the menu picture")
    return rgb


def main(command):
    """Verify the bundle, the menu and the change inside HelpText."""
    archive = Path(command[command.index("--game-dir") + 1]) / "demo.hpi"
    if archive.stat().st_size != 30058928 or hashlib.sha256(archive.read_bytes()).hexdigest() != (
        "8359b445eaa32bc4565a5885be7f458bbee7c3b6ead3a425d72b91d9d2bf2766"
    ):
        sys.exit("Unexpected Kingdoms demo archive")
    with tempfile.TemporaryDirectory() as root:
        hover = menu(command, Path(root), False)
        clicked = menu(command, Path(root), True)
    changes = [divmod(i // 3, 640) for i, (a, b) in enumerate(zip(hover, clicked)) if a != b]
    if not changes or not all(441 <= y < 472 and 172 <= x < 468 for y, x in changes):
        sys.exit("Clicking PlayPlayer must change the help line alone")
    print("Kingdoms demo: one archive, main menu and opponent notice")


if __name__ == "__main__":
    main(sys.argv[1:])
