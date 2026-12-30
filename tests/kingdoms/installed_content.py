# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Run the file sweep and the readers that work across installed files."""

import itertools
import subprocess
import sys


def main():
    """Only the initial install check can skip the entire sweep."""
    failures = 0
    for separator, group in itertools.groupby(sys.argv[1:], lambda arg: arg == "--"):
        if separator:
            continue
        command = list(group)
        print("Running", *command, flush=True)
        result = subprocess.run(command, check=False)
        if result.returncode == 77 and command[0] == sys.argv[1]:
            return 77
        if result.returncode:
            print(command[0], "exited with", result.returncode, file=sys.stderr)
            failures += 1
    print(f"Kingdoms installed content: {failures} failures")
    return int(failures != 0)


if __name__ == "__main__":
    sys.exit(main())
