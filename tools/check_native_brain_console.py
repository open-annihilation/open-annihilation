#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""PrintWeights and ReloadAIProfiles for a seated brain and for the built-in player.

The brain's start counts its calls and its report returns "start count {n}".
A stage file opens the developer commands, prints the report, reloads the
profile and prints it again. With steady-commander seated on place 1, the
first file holds start count 1 and the second start count 2. With no brain
key, both files are today's report, whose first line is the match clock.
The script exits 77 when no game data is installed.
"""

from pathlib import Path
import tempfile

import native_check
from native_check import require


RUN_TIMEOUT_SECONDS = 900

STEADY_MANIFEST = """oabrain: 1
id: steady-commander
name: "Steady Commander"
version: "1.2"
author:
  name: "Ridge Testers"
description: "Holds the line."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: firm
    name: "Firm"
    difficulty: hard
"""

BRAIN_SCRIPT = """local starts = 0
local hooks = {}
function hooks.start(game, me, saved)
  starts = starts + 1
end
function hooks.report()
  return "start count " .. tostring(starts)
end
return hooks
"""

# PrintWeights and ReloadAIProfiles are developer commands. The passphrase
# opens that class, and a chat command begins with '+'.
STAGE = """console +Now Film Chris Include Reload Assert
console +PrintWeights 1 before.txt
console +ReloadAIProfiles
console +PrintWeights 1 after.txt
"""


def install_steady(user):
    """Writes steady-commander, whose start counts and whose report names the count."""
    folder = user / "Brains" / "steady-commander"
    folder.mkdir(parents=True)
    (folder / "oabrain.yaml").write_text(STEADY_MANIFEST, encoding="utf-8")
    (folder / "brain.lua").write_text(BRAIN_SCRIPT, encoding="utf-8")


def seat_line():
    """Steady Commander at firm on place 1, as a preferences row."""
    text = '{"seats":[{"brain":"steady-commander","level":"firm","place":1}]}'
    return "open-annihilation.brains.skirmish", text


def launch(native, game_dir, work, user, rows, stage):
    """Runs one headless skirmish at hard in a folder. Returns the status and the combined log."""
    work.mkdir()
    return native_check.launch(
        native, game_dir, work, "skirmish", "--headless-check", "--match-ticks", 30, "--stage", stage,
        rows=[("Total Annihilation|SkirmishDifficulty", "2"), *rows], user_folder=user,
        timeout=RUN_TIMEOUT_SECONDS)


def read_report(path):
    """The report file's text, or empty when the run wrote none."""
    if not path.is_file():
        return ""
    return path.read_text(encoding="utf-8", errors="replace")


def main():
    args = native_check.arguments(__doc__)
    game_dir = args.game_dir
    if not game_dir.is_dir():
        print("brain console: skipped, no installed game")
        return 77
    native = args.native
    scratch_root = args.scratch_root
    with tempfile.TemporaryDirectory(prefix="native-brain-console-", dir=scratch_root) as temporary:
        work = Path(temporary)
        user = work / "user"
        install_steady(user)
        stage = work / "weights.stage"
        stage.write_text(STAGE, encoding="utf-8")

        seated = work / "seated"
        status, output = launch(native, game_dir, seated, user, [seat_line()], stage)
        require(status == 0, output, f"the seated run exited with {status}")
        before = read_report(seated / "before.txt")
        after = read_report(seated / "after.txt")
        require(before.strip() == "start count 1", output, f"before.txt was {before!r}")
        require(after.strip() == "start count 2", output, f"after.txt was {after!r}")
        print("seated: before.txt start count 1, after.txt start count 2")

        builtin = work / "builtin"
        status, output = launch(native, game_dir, builtin, user, [], stage)
        require(status == 0, output, f"the built-in run exited with {status}")
        for name in ("before.txt", "after.txt"):
            text = read_report(builtin / name)
            first = text.splitlines()[0] if text.splitlines() else ""
            require(first.startswith("Match clock:"), output, f"{name} began {first!r}")
        print("built-in: both reports begin with the match clock")
    print("brain console: a seated report counted starts, and the built-in report was today's")
    return 0


if __name__ == "__main__":
    native_check.run(main, "brain console")
