#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that a mod's unit pages fit the side column by its profile.

--mod-install names a copied install of a mod; its profile is the one among
--profiles whose revision archive the install holds (as check_native_mod_layout
picks it). The game runs its unit pages check (--check-unit-pages scaled) on
dummy SDL devices on that install and profile for a commander, a lab, a unit
that builds nothing and one that stockpiles: on windows of 640x480, 1280x720,
1920x1080 and 2560x1440 the whole side column must be drawn at the one scale
at which the profile's tallest unit page ends on the window's last row, as
wide as its 128 columns at that scale, with the bars and the battlefield from
its edge on; each of their pages is opened and must be drawn whole as its file
places it, at the column's scale, and each control the side column draws, the
radar and the battlefield's edge must take a click where they are drawn.

Without a matching profile the check prints one line and exits with 77,
which ctest reports as skipped.
"""
import argparse
from pathlib import Path
import subprocess
import sys

import check_native_mod_layout as layout
from native_offline import quiet_environment

# The unit types checked: a commander, a lab, a unit that builds nothing and
# one that stockpiles.
UNIT_TYPES = ("ARMCOM", "ARMLAB", "ARMMARK", "ARMAMD")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--mod-install", type=Path, required=True)
    parser.add_argument("--profiles", type=Path, required=True)
    parser.add_argument("--scratch-root", type=Path, required=True)
    arguments = parser.parse_args()
    for name in ("native", "mod_install", "profiles", "scratch_root"):
        setattr(arguments, name, getattr(arguments, name).absolute())
    for folder in (arguments.mod_install, arguments.profiles):
        if not folder.is_dir():
            print(f"mod unit pages check: {folder} is not a folder; skipped")
            return layout.SKIP
    profile, _ = layout.matching_profile(arguments.native, arguments.profiles,
                                         arguments.mod_install)
    if profile is None:
        print(f"mod unit pages check: no profile in {arguments.profiles} names a revision "
              f"archive {arguments.mod_install} holds; skipped")
        return layout.SKIP
    workdir = arguments.scratch_root / "mod-unit-pages"
    workdir.mkdir(parents=True, exist_ok=True)
    result = subprocess.run(
        [*layout.RUNNER, str(arguments.native), "--game-dir", str(arguments.mod_install),
         "--mod", str(profile), "--accept-unimplemented-hacks", "--skip-intro", "--mute",
         "--check-unit-pages", "scaled:" + ",".join(UNIT_TYPES), "--preferences-file", str(workdir / "unit-pages.conf")],
        cwd=workdir, env=quiet_environment(), timeout=layout.RUN_TIMEOUT, check=False,
        capture_output=True, text=True, errors="replace")
    log = workdir / "unit-pages.txt"
    log.write_text(result.stdout + result.stderr)
    summary = [line for line in result.stdout.splitlines()
               if line.startswith("unit pages check:")]
    if result.returncode != 0 or not summary:
        print(f"mod unit pages check: the run ended with status {result.returncode}; see {log}",
              file=sys.stderr)
        for line in result.stderr.splitlines():
            if line.startswith("unit pages check:"):
                print(line, file=sys.stderr)
        return 1
    print(f"mod {summary[-1]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
