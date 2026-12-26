#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A headless Kingdoms match plays the mutator --mutator names.

The package sits in an isolated user folder. The match report must show the
changed weapon range and build-menu priority, and the written save must hold
that run's canonical loadout.
"""

import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline

SCRIPT = """function mutate(ctx)
  return {
    units = function(units, ctx)
      ctx.kingdoms:weapon("ARAKING", 1).range = 40
      ctx.kingdoms:menu("ARAKING", "ARAWALL", 4)
    end
  }
end
"""

MANIFEST = """oamut: 1
id: keep-range
name: "Keep Range"
version: "1.0"
author:
  name: "Keep"
tags: ["gameplay"]
works-with: ["*"]
layers: ["units", "menus"]
"""

LINE = re.compile(
    r"^Mutators: ARAKING weapon 1 range 40, first ARANGATE, ARAKING/ARAWALL priority 4(?:\.0)?, "
    r"loadout (\{.*\}), save (.+)$",
    re.MULTILINE,
)


def watch_skirmish(game, root, package):
    """The recorded rules follow the skirmish through the Library's Watch button."""
    from battle_steps import check
    from check_native_playback import WATCH_LISTED
    from check_native_skirmish import fixed_start

    command = [game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute",
               "--user-folder", str(root)]
    replay = root / "Recordings" / "default" / "range.tkd"
    changed = "Mutators: ARAKING weapon 1 range 40, first ARANGATE, ARAKING/ARAWALL priority 4"
    check(command, "changed range", fixed_start() + [None] * 20, None, changed,
          extra=["--seed", "7", "--mutator", "keep-range", "--net-record", str(replay)],
          profile_home=root)
    if not replay.is_file():
        sys.exit("Missing skirmish recording")
    watch = [None] * 30
    for frame, events in WATCH_LISTED:
        watch[frame - 1] = events
    check(command, "recorded range", watch, None, changed, "Recorded battle at tick 1,",
          profile_home=root)
    package.rename(root / "removed")
    check(command, "missing recorded mutator", watch, None, "keep-range", "is not an installed mutator",
          without=["Recorded battle at tick"], profile_home=root)


def main():
    """Run the named game and require the mutator line and the save."""
    if len(sys.argv) != 2:
        sys.exit("usage: check_native_mutators.py GAME")
    game = sys.argv[1]
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-mutators-") as folder:
        root = Path(folder)
        package = root / "Mutators" / "keep-range"
        package.mkdir(parents=True)
        (package / "oamut.yaml").write_text(MANIFEST, encoding="utf-8")
        (package / "mutator.lua").write_text(SCRIPT, encoding="utf-8")
        env = os.environ.copy()
        env["SDL_VIDEO_DRIVER"] = "dummy"
        env["SDL_AUDIO_DRIVER"] = "dummy"
        env["SDL_RENDER_DRIVER"] = "software"
        command = [
            game,
            "--game",
            "kingdoms",
            "--mutator",
            "keep-range",
            "--terrain",
            "Alkhest Quadrille",
            "--match-ticks",
            "0",
            "--headless-check",
            "--skip-intro",
            "--mute",
            "--user-folder",
            str(root),
        ]
        result = subprocess.run(
            command, env=env, capture_output=True, text=True, timeout=600, check=False
        )
        if result.returncode != 0:
            sys.exit(
                f"status {result.returncode}\n{result.stdout}\n{result.stderr}"
            )
        found = LINE.search(result.stdout)
        if not found:
            sys.exit(f"no mutator line\n{result.stdout}\n{result.stderr}")
        loadout = found.group(1)
        if "keep-range" not in loadout:
            sys.exit(f"loadout missing keep-range\n{loadout}")
        save = root / "SavedGames" / "mutators.tak"
        if not save.is_file():
            sys.exit(f"no save {save}\n{result.stdout}")
        if loadout.encode("utf-8") not in save.read_bytes():
            sys.exit("save does not hold the loadout")
        watch_skirmish(game, root, package)
        print("kingdoms mutator", "keep-range")


if __name__ == "__main__":
    main()
