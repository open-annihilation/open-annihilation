#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Run the Castle budget match and show what the game prints.

The registered command is this script, not the game, so the test wrapper does
not add --data-dir. Kingdoms refuses that flag. The game and its arguments
follow --.

The first run uploads every ground section and stops at tick 400. The second
run is the registered match: every tick draws, the camera scrolls, and the
ground keeps to the budget of a machine of 256 MiB, 4,096 units. The drawn pictures at the two ticks the
game names must match. Both runs' output is shown.
"""

import os
import re
import subprocess
import sys

PICTURE = re.compile(rb"Castle picture (\d+) ([0-9a-f]{64})")


def command_after_separator():
    if "--" not in sys.argv:
        return None
    command = sys.argv[sys.argv.index("--") + 1 :]
    return command or None


def with_match_ticks(command, ticks):
    """Replace the value that follows --match-ticks."""
    rewritten = []
    replace = False
    for arg in command:
        if replace:
            rewritten.append(str(ticks))
            replace = False
            continue
        rewritten.append(arg)
        if arg == "--match-ticks":
            replace = True
    return rewritten


def pictures(blob):
    found = {}
    for match in PICTURE.finditer(blob):
        found[int(match.group(1))] = match.group(2)
    return found


def run(command, extra):
    env = os.environ.copy()
    env.update(extra)
    proc = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    sys.stdout.buffer.write(proc.stdout)
    return proc.returncode, proc.stdout


def main():
    command = command_after_separator()
    if not command:
        print("castle_budget: the game follows --", file=sys.stderr)
        return 2
    whole_code, whole_out = run(with_match_ticks(command, 400), {"OA_CASTLE_WHOLE": "1"})
    if whole_code != 0:
        return whole_code
    full_code, full_out = run(command, {})
    whole_pictures = pictures(whole_out)
    full_pictures = pictures(full_out)
    if not whole_pictures or whole_pictures != {tick: full_pictures.get(tick) for tick in whole_pictures}:
        print("Castle picture mismatch")
        return 1
    return full_code


if __name__ == "__main__":
    sys.exit(main())
