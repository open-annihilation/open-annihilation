#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check replay builds against --demo-export for two fixture recordings.

Plays 720 Show Down and 884 once each with --demo-export, then reads the
same files with `oa-tool replay builds`. Every build line matches a created
line on tick, id, player, type and position. A build's builder is the first
builder event of that instance, and its finish tick is that instance's
finished event; the two are absent together. An export instance that has a
builder is a build line.

The builds are read again with HOME pointing at an empty folder, so the
user folder holds no copy of the map. The two readings are the same bytes.
"""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

import native_check
from native_offline import Failure, RUNNER
from native_recording import fixture_folder, run, SHOW_DOWN

RUN_TIMEOUT = 900
SHOWDOWN_TICKS = 50000
RIM_TICKS = 100000


def find_named(folder, pattern):
    """The one file matching pattern, or None."""
    found = sorted(path for path in folder.glob(pattern) if path.is_file())
    if len(found) != 1:
        return None
    return found[0]


def play(native, game_dir, work, name, recording, ticks):
    """Plays the recording to an export file and returns that path."""
    export = work / f"{name}.jsonl"
    result = run(native, game_dir, work, name, "--headless-check", "--play-demo", recording,
                 "--match-ticks", ticks, "--demo-export", export, timeout=RUN_TIMEOUT)
    if result.returncode != 0 or not export.is_file():
        raise Failure(f"{name} playback exited {result.returncode}; see {name}.txt")
    return export


def read_builds(tool, game_dir, recording, work, name, home):
    """The JSON Lines `replay builds --json` prints, as one report, from the game playback used.

    The game folder goes in OA_GAME_DIR, not --game-dir: native_offline adds the
    game's offline flags to any command that names --game-dir, and the tool takes none.
    """
    env = os.environ.copy()
    env["HOME"] = str(home)
    env["OA_GAME_DIR"] = str(game_dir)
    try:
        result = subprocess.run(
            [*RUNNER, str(tool), "replay", "builds", str(recording), "--json"],
            cwd=work,
            env=env,
            timeout=RUN_TIMEOUT,
            check=False,
            capture_output=True,
            text=True,
            errors="replace",
        )
    except subprocess.TimeoutExpired as error:
        raise Failure(f"{name} builds timed out after {RUN_TIMEOUT}s") from error
    (work / f"{name}-builds.txt").write_text(result.stdout + result.stderr, encoding="utf-8")
    if result.returncode != 0:
        raise Failure(f"{name} builds exited {result.returncode}; see {name}-builds.txt")
    objects = []
    for number, line in enumerate(result.stdout.splitlines(), start=1):
        if line.strip() == "":
            continue
        try:
            row = json.loads(line)
        except json.JSONDecodeError as error:
            raise Failure(f"{name} builds line {number} is not JSON ({error})") from error
        if not isinstance(row, dict) or "kind" not in row:
            raise Failure(f"{name} builds line {number} has no kind")
        objects.append(row)
    headers = [row for row in objects if row.get("kind") == "header"]
    builds = [row for row in objects if row.get("kind") == "build"]
    if len(headers) != 1:
        raise Failure(f"{name} builds have {len(headers)} header lines")
    if any(row.get("kind") == "truncated" for row in objects):
        raise Failure(f"{name} builds are truncated")
    report = dict(headers[0])
    report["builds"] = builds
    return result.stdout, report


def load_export(path):
    """The JSON objects of an export, one a line."""
    rows = []
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
        try:
            row = json.loads(line)
        except json.JSONDecodeError as error:
            raise Failure(f"{path.name}:{number} is not JSON ({error})") from error
        rows.append(row)
    return rows


def export_instances(rows):
    """Created units, with the builder and finished events of each instance."""
    current = {}
    instances = []
    for row in rows:
        kind = row.get("kind")
        if kind == "created":
            previous = current.get(row["id"])
            if previous is not None and previous["end"] is None:
                previous["end"] = row["tick"]
            instance = {
                "tick": row["tick"],
                "id": row["id"],
                "slot": row["slot"],
                "type": row["type"],
                "x": row["x"],
                "z": row["z"],
                "builders": [],
                "finished": None,
                "end": None,
            }
            current[row["id"]] = instance
            instances.append(instance)
        elif kind == "builder":
            instance = current.get(row["id"])
            if instance is not None and instance["end"] is None:
                instance["builders"].append(row["builder"])
        elif kind == "finished":
            instance = current.get(row["id"])
            if instance is not None and instance["end"] is None and instance["finished"] is None:
                instance["finished"] = row["tick"]
        elif kind == "killed":
            instance = current.get(row["id"])
            if instance is not None and instance["end"] is None:
                instance["end"] = row["tick"]
    return instances


def compare(name, report, rows):
    """Raises when a build line disagrees, or a built unit is missing."""
    instances = export_instances(rows)
    used = set()
    for build in report["builds"]:
        found = None
        for index, instance in enumerate(instances):
            if index in used:
                continue
            same = (
                instance["tick"] == build["start"]
                and instance["id"] == build["unit"]
                and instance["slot"] == build["player"]
                and instance["type"] == build["type"]
                and instance["x"] == build["x"]
                and instance["z"] == build["z"]
            )
            if same:
                found = index
                break
        if found is None:
            for index, instance in enumerate(instances):
                if index in used:
                    continue
                same_unit = (
                    instance["id"] == build["unit"]
                    and instance["slot"] == build["player"]
                    and instance["type"] == build["type"]
                    and instance["x"] == build["x"]
                    and instance["z"] == build["z"]
                )
                if same_unit and instance["tick"] != build["start"]:
                    raise Failure(
                        f"{name} unit {build['unit']} starts at {build['start']}, "
                        f"export {instance['tick']}"
                    )
            raise Failure(
                f"{name} build unit {build.get('unit')} at {build.get('start')} "
                f"({build.get('type')}) has no created line"
            )
        used.add(found)
        instance = instances[found]
        builder = instance["builders"][0] if instance["builders"] else None
        if build["builder"] != builder:
            raise Failure(
                f"{name} unit {build['unit']} builder {build['builder']}, export {builder}"
            )
        if build["finish"] != instance["finished"]:
            raise Failure(
                f"{name} unit {build['unit']} finish {build['finish']}, "
                f"export {instance['finished']}"
            )
    missing = [
        instance
        for index, instance in enumerate(instances)
        if instance["builders"] and index not in used
    ]
    if missing:
        first = missing[0]
        raise Failure(
            f"{name} has no build for unit {first['id']} {first['type']} at {first['tick']}"
        )
    return len(report["builds"])


def check_recording(native, tool, game_dir, work, name, recording, ticks):
    """One recording: the export, the builds, and the builds with no user map."""
    export = play(native, game_dir, work, name, recording, ticks)
    home = work / f"{name}-home"
    home.mkdir()
    hidden = work / f"{name}-hidden-home"
    hidden.mkdir()
    first_text, first = read_builds(tool, game_dir, recording, work, name, home)
    second_text, second = read_builds(tool, game_dir, recording, work, f"{name}-hidden", hidden)
    if first_text != second_text:
        raise Failure(f"{name} differs when the user folder has no map")
    if second["builds"] != first["builds"]:
        raise Failure(f"{name} build list differs when the user folder has no map")
    count = compare(name, first, load_export(export))
    print(f"native-replay-builds: {name} {count} builds")
    return count


def main():
    args = native_check.arguments(__doc__, tool={"required": True, "type": Path}, fixtures={"default": ""})

    if not args.game_dir.is_dir() or not args.native.is_file() or not args.tool.is_file():
        print("native-replay-builds: no game data", file=sys.stderr)
        return 77
    folder = fixture_folder(args.fixtures)
    showdown = find_named(folder, SHOW_DOWN) if folder else None
    rim = find_named(folder, "884*.tad") if folder else None
    if showdown is None or rim is None:
        print("native-replay-builds: fixture recordings 720 and 884 are not present", file=sys.stderr)
        return 77

    work = args.scratch_root / "replay-builds"
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)
    check_recording(args.native, args.tool, args.game_dir, work, "720", showdown, SHOWDOWN_TICKS)
    check_recording(args.native, args.tool, args.game_dir, work, "884", rim, RIM_TICKS)
    shutil.rmtree(work)
    print("native-replay-builds: the builds match the export")
    return 0


if __name__ == "__main__":
    native_check.run(main, "native-replay-builds")
