#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Require the whole round trip, including the three shutdown audits, in order."""

import re
import subprocess
import sys


def main():
    result = subprocess.run(sys.argv[1:], stdout=subprocess.PIPE, text=True, errors="replace")
    print(result.stdout, end="")
    result.check_returncode()
    expected = [
        r"game-switch-leaks 0 after first Total Annihilation match",
        r"Archives mounted: 16",
        r"game-switch-leaks 0 after Kingdoms",
        r"game-switch-leaks 0 after second Total Annihilation match",
        r"game-switch: digest [0-9a-f]{16} matches a fresh process",
        r"game-switch: same process",
    ]
    lines = iter(result.stdout.splitlines())
    for pattern in expected:
        if not any(re.fullmatch(pattern, line) for line in lines):
            sys.exit(f"Missing or out of order in the game switch: {pattern}")


if __name__ == "__main__":
    main()
