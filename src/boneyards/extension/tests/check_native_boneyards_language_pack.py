#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Enters the Boneyards in a language a pack brings, and reads its pages' letters.

The pack is made up. It names itself in Bengali, whose letters none of the
faces the pages have of their own hold, and carries a face that does. The game
runs --enter-boneyards, which fails when the pages draw no picture for a
letter of the shown language's name, and says so when they draw them all.
Nothing is dialled and no server is asked for updates.
"""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys

_OA_TOOLS = Path(__file__).resolve().parents[4] / "tools"
if str(_OA_TOOLS) not in sys.path:
    sys.path.insert(0, str(_OA_TOOLS))
import native_offline  # noqa: E402

TAG = "qps-made"
NAME = "\u09ac\u09be\u0982\u09b2\u09be"
MANIFEST = f"""oalang: 1
tag: {TAG}
name: {NAME}
english-name: Made up
word: Madeup
text: {{needs: modern-fonts}}
fonts:
  - {{file: Letters.ttf, role: letters}}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    for name in ("native", "game-dir", "mod-dir", "font", "scratch-root"):
        parser.add_argument(f"--{name}", required=True, type=Path)
    args = parser.parse_args()
    home = args.scratch_root / "language-pack"
    shutil.rmtree(home, ignore_errors=True)
    pack = home / "user" / "Languages" / TAG
    (pack / "fonts").mkdir(parents=True)
    (pack / "language.yaml").write_text(MANIFEST, encoding="utf-8")
    shutil.copyfile(args.font, pack / "fonts" / "Letters.ttf")
    preferences = home / "preferences.conf"
    preferences.write_text(
        native_offline.preferences_text() + f'"open-annihilation.language" "{TAG}"\n',
        encoding="utf-8",
    )
    run = subprocess.run(
        [str(args.native), "--game-dir", str(args.game_dir), "--mod-dir", str(args.mod_dir),
         "--user-folder", str(home / "user"), "--preferences-file", str(preferences),
         "--data-dir", str(home / "data"), "--mute", "--enter-boneyards", "5"],
        cwd=home, capture_output=True, text=True, encoding="utf-8", errors="replace",
        env=native_offline.private_home(),
    )
    if run.returncode != 0 or f"the pages draw {NAME}" not in run.stdout:
        sys.exit(f"the game ended with {run.returncode}\n{run.stdout}\n{run.stderr}")
    print("the Boneyards pages draw a language pack's letters")


if __name__ == "__main__":
    main()
