#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check opening a replay: --check-replay-import.

The game copies a made-up .oademo and a made-up .tad into Recordings/Imported,
selects each in the Library, and says so. Opening either again copies nothing.
The imported .tad holds no sector 6. A file that is not a TA Demo recording,
and one in a version this game does not play, are each refused with that
sentence.

The check clears Recordings as it starts and again as it ends, and the script
gives it a user folder of its own, so a second run starts from the same state.
Two recordings given together are each announced, and the last one is selected.
"""
from pathlib import Path
import shutil
import tempfile

import native_check
from native_offline import Failure

# Seconds a run may take.
RUN_TIMEOUT = 600

COPIED = "replay import: copied "
SELECTED = "replay import: selected "
KEPT = "replay import: kept "
SECTOR = "replay import: tad-sector-6 0"
REFUSED_DAMAGED = "replay import: refused This file is not a TA Demo recording"
REFUSED_VERSION = (
    "replay import: refused This recording is in version 3 of the format, "
    "which Open Annihilation does not play"
)
BOTH_COAST = "replay import: both Added Coast to Replays"
BOTH_PLAIN = "replay import: both Added Plain to Replays"
BOTH_SELECTED = "replay import: both-selected Imported/plain.tad"


def run(native, game_dir, workdir):
    """Runs the import check once; returns the finished process."""
    return native_check.play(native, game_dir, workdir, "import", "--check-replay-import",
                             user_folder=workdir / "user", status=None, timeout=RUN_TIMEOUT)


def require_lines(text, workdir):
    """The lines the check prints, in the order it prints them."""
    wanted = [
        COPIED, SELECTED, COPIED, SELECTED, SECTOR, KEPT, KEPT, REFUSED_DAMAGED, REFUSED_VERSION,
        BOTH_COAST, BOTH_PLAIN, BOTH_SELECTED,
    ]
    at = 0
    counts = {COPIED: 0, SELECTED: 0, KEPT: 0}
    for line in text.splitlines():
        if at < len(wanted) and line.startswith(wanted[at]):
            if wanted[at] in counts:
                counts[wanted[at]] += 1
            at += 1
    if at != len(wanted):
        raise Failure(
            f"the run printed {at} of the {len(wanted)} expected lines; see {workdir / 'import.txt'}"
        )
    for kind, count in counts.items():
        if count != 2:
            raise Failure(f"{kind!r} was printed {count} times; see {workdir / 'import.txt'}")


def main(argv=None):
    args = native_check.arguments(__doc__)
    if not args.game_dir.is_dir():
        print(f"native-replays-import: no installed game at {args.game_dir}; skipped")
        return 77
    workdir = Path(tempfile.mkdtemp(prefix="replay-import-", dir=args.scratch_root))
    result = run(args.native, args.game_dir, workdir)
    if result.returncode != 0:
        raise Failure(f"the game ended with status {result.returncode}")
    require_lines(result.stdout, workdir)
    shutil.rmtree(workdir, ignore_errors=True)
    print("native-replays-import: a .oademo and a .tad were copied and selected, opening either "
          "again copied nothing, the .tad held no sector 6, and a damaged file was refused")
    return 0


if __name__ == "__main__":
    native_check.run(main, "native-replays-import")
