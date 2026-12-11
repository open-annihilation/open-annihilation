#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check --demo-export on a headless playback of one archive recording.

Plays that recording twice with --demo-export and once without it. The two
export files are the same bytes. The digest, the summary line, the player
lines and the exit status match the play that writes no file.

The file has one header, one tracks line every 30 ticks, at least one
created, builder, finished and shot line, and one end line. Every created
id appears in a later tracks line before that unit is killed. A tracks line
does not list an id after its killed line unless a created line in between
has given that id to a new unit: the game reuses an id after a unit dies.

This recording's first weapon-fire record is in a frame due at tick 6511,
so a 3,000-tick prefix has no shot. The play runs to 6,600, the next round
thirty past that frame: 220 tracks lines, and the first shots.

Every file is under a scratch folder named for this check. The folder is
removed at the start and after a pass, so a second run starts clean. A
failure leaves the logs in place; the next run removes them first.
"""

import argparse
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys

import native_offline

# A command that starts the executable under test. Empty runs it directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))
# Seconds one playback may take. Three of them stay inside the ctest budget.
RUN_TIMEOUT = 500
TICKS = 6600
TICK_LINE = re.compile(
    r"^demo tick (\d+): digest ([0-9a-f]{16}), (\d+) live units, frames (\d+)/(\d+)(, finished)?$",
    re.MULTILINE,
)
SUMMARY_LINE = re.compile(r"^demo summary:.*$", re.MULTILINE)
PLAYER_LINE = re.compile(r"^demo player:.*$", re.MULTILINE)


class ExportFailure(Exception):
    """The export or the playback did not do what this check requires."""


def fixture_folder(argument):
    """The folder that holds the archive recordings.

    A --fixtures argument or OA_REPLAY_FIXTURES wins. Otherwise OA_SUITE's
    recordings folder, when that variable is set.
    """
    candidates = []
    if argument:
        candidates.append(Path(argument))
    if os.environ.get("OA_REPLAY_FIXTURES"):
        candidates.append(Path(os.environ["OA_REPLAY_FIXTURES"]))
    if os.environ.get("OA_SUITE"):
        candidates.append(Path(os.environ["OA_SUITE"]) / "fixtures" / "recordings")
    for folder in candidates:
        if folder.is_dir() and any(folder.glob("720 - Show Down*.tad")):
            return folder
    return None


def find_recording(fixtures):
    """The one Show Down recording in the fixtures folder, or None."""
    folder = fixture_folder(fixtures)
    if folder is None:
        return None
    found = sorted(path for path in folder.glob("720 - Show Down*.tad") if path.is_file())
    if len(found) != 1:
        return None
    return found[0]


def play(native, game_dir, work, name, recording, export):
    """Plays the recording. Returns the finished process."""
    prefs = (work / f"{name}.conf").resolve()
    user = (work / f"{name}-user").resolve()
    data = (work / f"{name}-data").resolve()
    user.mkdir(parents=True, exist_ok=True)
    native_offline.ensure(prefs)
    arguments = [
        "--game-dir",
        str(game_dir),
        "--skip-intro",
        "--mute",
        "--headless-check",
        "--preferences-file",
        str(prefs),
        "--user-folder",
        str(user),
        "--data-dir",
        str(data),
        "--play-demo",
        str(recording),
        "--match-ticks",
        str(TICKS),
    ]
    if export is not None:
        arguments.extend(["--demo-export", str(Path(export).resolve())])
    try:
        result = subprocess.run(
            [*RUNNER, str(native), *arguments],
            cwd=work,
            timeout=RUN_TIMEOUT,
            check=False,
            capture_output=True,
            text=True,
            errors="replace",
        )
    except subprocess.TimeoutExpired as error:
        raise ExportFailure(f"{name} timed out after {RUN_TIMEOUT}s") from error
    (work / f"{name}.txt").write_text(result.stdout + result.stderr, encoding="utf-8")
    return result


def playback_report(result, name):
    """The demo tick line, the summary line and the player lines."""
    ticks = TICK_LINE.findall(result.stdout)
    summaries = SUMMARY_LINE.findall(result.stdout)
    if len(ticks) != 1 or len(summaries) != 1:
        raise ExportFailure(
            f"{name} printed {len(ticks)} demo tick lines and {len(summaries)} summary lines "
            f"(status {result.returncode}); see {name}.txt"
        )
    return ticks[0], summaries[0], PLAYER_LINE.findall(result.stdout)


def load_export(path):
    """The JSON objects in an export file, one a line."""
    raw = path.read_bytes()
    if not raw.endswith(b"\n"):
        raise ExportFailure(f"{path.name} does not end with a newline")
    text = raw.decode("utf-8")
    rows = []
    for number, line in enumerate(text.splitlines(), start=1):
        if not line:
            raise ExportFailure(f"{path.name}:{number} is blank")
        try:
            row = json.loads(line)
        except json.JSONDecodeError as error:
            raise ExportFailure(f"{path.name}:{number} is not JSON ({error})") from error
        if not isinstance(row, dict) or "kind" not in row:
            raise ExportFailure(f"{path.name}:{number} has no kind")
        rows.append(row)
    return rows


def check_shape(rows):
    """The line counts, the track ticks and the created and killed ids."""
    if not rows:
        raise ExportFailure("the export file is empty")
    kinds = [row["kind"] for row in rows]
    if kinds[0] != "header" or kinds.count("header") != 1:
        raise ExportFailure("the file does not have one header, first")
    if kinds[-1] != "end" or kinds.count("end") != 1:
        raise ExportFailure("the file does not have one end line, last")
    if rows[0].get("format") != 1:
        raise ExportFailure("the header format is not 1")
    if rows[0].get("mod") is not None:
        raise ExportFailure("the base game was written as a mod")
    ticks = [row.get("tick") for row in rows if row["kind"] == "tracks"]
    expected = list(range(30, TICKS + 1, 30))
    if ticks != expected:
        raise ExportFailure(
            f"expected {len(expected)} tracks lines at ticks 30..{TICKS}, found {len(ticks)}"
        )
    if rows[-1].get("tick") != TICKS:
        raise ExportFailure(f"the end line is tick {rows[-1].get('tick')}, not {TICKS}")
    counts = {kind: kinds.count(kind) for kind in ("created", "builder", "finished", "shot")}
    missing = [kind for kind, count in counts.items() if count < 1]
    if missing:
        raise ExportFailure(f"missing event lines: {', '.join(missing)}")

    pending = set()
    blocked = set()
    for row in rows:
        kind = row["kind"]
        if kind == "created":
            unit = row["id"]
            blocked.discard(unit)
            pending.add(unit)
        elif kind == "killed":
            unit = row["id"]
            if unit in pending:
                raise ExportFailure(f"created id {unit} died before a tracks line")
            blocked.add(unit)
        elif kind == "tracks":
            listed = set()
            for unit_row in row["units"]:
                if not isinstance(unit_row, list) or len(unit_row) != 9:
                    raise ExportFailure("a tracks unit is not nine fields")
                unit = unit_row[0]
                if unit in blocked:
                    raise ExportFailure(f"a tracks line lists id {unit} after it was killed")
                listed.add(unit)
            pending.difference_update(listed)
    if pending:
        raise ExportFailure(f"{len(pending)} created ids never appear in a later tracks line")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", required=True, type=Path)
    parser.add_argument("--game-dir", required=True, type=Path)
    parser.add_argument("--scratch-root", required=True, type=Path)
    parser.add_argument("--fixtures", default="")
    args = parser.parse_args()

    if not args.game_dir.is_dir():
        print("native-demo-export: no game data", file=sys.stderr)
        return 77
    recording = find_recording(args.fixtures)
    if recording is None:
        print(
            "native-demo-export: the Show Down recording is not in the fixtures folder",
            file=sys.stderr,
        )
        return 77

    work = args.scratch_root / "F02-demo-export"
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)
    try:
        first_path = work / "first.jsonl"
        second_path = work / "second.jsonl"
        first = play(args.native, args.game_dir, work, "first", recording, first_path)
        second = play(args.native, args.game_dir, work, "second", recording, second_path)
        plain = play(args.native, args.game_dir, work, "plain", recording, None)
        if not first_path.is_file() or not second_path.is_file():
            raise ExportFailure("a playback did not write its export file")
        if first_path.read_bytes() != second_path.read_bytes():
            raise ExportFailure("the two export files differ")
        if first.returncode != second.returncode or first.returncode != plain.returncode:
            raise ExportFailure(
                f"exit status {first.returncode}, {second.returncode} and {plain.returncode}"
            )
        first_report = playback_report(first, "first")
        second_report = playback_report(second, "second")
        plain_report = playback_report(plain, "plain")
        if first_report != second_report or first_report != plain_report:
            if first_report[0] != plain_report[0]:
                raise ExportFailure(
                    f"demo tick line with the export {first_report[0]}, without {plain_report[0]}"
                )
            if first_report[1] != plain_report[1]:
                raise ExportFailure("the summary line differs from a playback that writes no file")
            raise ExportFailure("the player lines differ from a playback that writes no file")
        check_shape(load_export(first_path))
    except ExportFailure as error:
        print(f"native-demo-export: {error}", file=sys.stderr)
        return 1
    shutil.rmtree(work)
    print("native-demo-export: the two exports match")
    return 0


if __name__ == "__main__":
    sys.exit(main())
