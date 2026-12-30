#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A headless Kingdoms match plays one unit value from a made-up mod folder.

The folder holds the installed ARAKING unit file with its maxdamage set to
17001 and no profile. The match report must show that health.
"""

import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline

HEALTH = re.compile(rb"(?im)^(\s*maxdamage\s*=)[^;\r\n]*;")
LINE = "definition ARAKING #14, max health 17001"


def archives(game_dir):
    """Root archives, HPI names first, then UFO, skipping the demo."""
    names = [path.name for path in game_dir.iterdir() if path.is_file()]

    def kind(name):
        lower = name.lower()
        if lower == "demo.hpi":
            return None
        if lower.endswith(".hpi"):
            return 0
        if lower.endswith(".ufo"):
            return 1
        return None

    chosen = [name for name in names if kind(name) is not None]
    chosen.sort(key=lambda name: (kind(name), name.lower()))
    return [str(game_dir / name) for name in chosen]


def extract(tool, game_dir, asset, output):
    """Writes one file of the installation into output."""
    root = output.parent / "empty-root"
    root.mkdir(exist_ok=True)
    result = subprocess.run(
        [tool, "asset-extract", str(root), asset, str(output), *archives(game_dir)],
        capture_output=True,
        text=True,
        timeout=120,
        check=False,
    )
    if result.returncode != 0 or not output.is_file() or output.stat().st_size == 0:
        sys.exit(f"{asset} was not extracted\n{result.stdout}\n{result.stderr}")


def changed_unit_mod(tool, install, root):
    """Makes a mod folder in root whose ARAKING has another maxdamage, and returns it."""
    stock = root / "ARAKING.fbi"
    extract(tool, install, "units/ARAKING.fbi", stock)
    changed, count = HEALTH.subn(rb"\g<1>17001;", stock.read_bytes(), count=1)
    if count != 1:
        sys.exit(f"ARAKING.fbi has {count} maxdamage lines, not one")
    units = root / "mod" / "units"
    units.mkdir(parents=True)
    (units / "ARAKING.fbi").write_bytes(changed)
    return root / "mod"


def main():
    """Layer the changed unit file and require its health in the match."""
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_mod_unit.py OA-TOOL GAME")
    tool = sys.argv[1]
    game = sys.argv[2]
    game_dir = os.environ.get("OA_KINGDOMS_GAME_DIR")
    if not game_dir:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    install = Path(game_dir)
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-mod-unit-") as folder:
        root = Path(folder)
        mod = changed_unit_mod(tool, install, root)
        result = subprocess.run(
            [
                game,
                "--game",
                "kingdoms",
                "--mod-dir",
                str(mod),
                "--terrain",
                "Abnar's Terrace",
                "--match-ticks",
                "0",
                "--seed",
                "7",
                "--headless-check",
                "--skip-intro",
                "--mute",
                "--user-folder",
                str(root / "user"),
            ],
            env=native_offline.quiet_environment(),
            capture_output=True,
            text=True,
            timeout=600,
            check=False,
        )
        if result.returncode != 0 or LINE not in result.stdout:
            sys.exit(
                f"status {result.returncode}, wanted {LINE!r}\n{result.stdout}\n{result.stderr}"
            )
        print("kingdoms mod unit", "17001")


if __name__ == "__main__":
    main()
