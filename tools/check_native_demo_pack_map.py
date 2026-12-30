#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play Show Down from the game, then from an installed map pack.

The first play uses the game folder as it is. The second uses a scratch
copy of that folder whose archive no longer holds the map's OTA and TNT,
and a scratch user folder whose Maps pack holds those same bytes under
another file name. The recording still names the mission name, so only
the pack matches. The two plays must print the same digest and the same
summary. The pack play prints one demo map line. The first play does not.

Every file is under a scratch folder named for this check. The folder is
removed at the start and after a pass. A failure leaves the logs in place.
"""

from pathlib import Path
import re
import shutil
import sys

import native_check
from native_offline import Failure, RUNNER
from native_recording import run, show_down_recording

RUN_TIMEOUT = 900
TICKS = 50000
SKIP = 77
TICK_LINE = re.compile(
    r"^demo tick (\d+): digest ([0-9a-f]{16}), (\d+) live units, frames (\d+)/(\d+)(, finished)?$",
    re.MULTILINE,
)
SUMMARY_LINE = re.compile(r"^demo summary:.*$", re.MULTILINE)
EXTRACTED = re.compile(r"^(archive|loose): (.+) \((\d+) bytes\)$")
MAP_LINE = "demo map: d04-show, 1 matched"
WANTED = ("maps/show down.ota", "maps/show down.tnt")
ARCHIVE_SUFFIXES = {".hpi", ".ccx", ".gp3", ".ufo", ".gpf"}
MANIFEST = """oamap: 1
id: "d04-show"
name: "D04 Show"
version: "1"
description: "One map under another file name."
author:
  name: "Ridge"
packaging:
  revision: 1
  date: "2026-12-12"
  packager: "Open Annihilation"
requires:
  base: "ta-3.1c"
  engine: ">= 0.8.0"
maps:
  - stem: "d04 shore"
    name: "Packed Shore"
    players: 3
    size: "11x5"
    files:
      - "maps/d04 shore.ota"
      - "maps/d04 shore.tnt"
"""


def fold_path(path):
    """An archive path compared without ASCII case."""
    return path.replace("\\", "/").lower()


def run_tool(oa_tool, work, arguments):
    """Runs oa-tool. Returns the finished process."""
    return native_check.finished([*RUNNER, oa_tool, *arguments], cwd=work, timeout=RUN_TIMEOUT)


def archives_of(game_dir):
    """Archive files sitting in the game folder."""
    found = []
    for entry in game_dir.iterdir():
        if entry.is_file() and entry.suffix.lower() in ARCHIVE_SUFFIXES:
            found.append(entry)
    return sorted(found, key=lambda path: path.name.lower())


def extract_map(oa_tool, game_dir, work):
    """The OTA and TNT bytes, and the archive entry paths they came from.

    The archive paths are grouped by the archive file that holds them.
    """
    archives = archives_of(game_dir)
    if not archives:
        raise Failure("the game folder has no archives")
    archive_args = [str(path) for path in archives]
    pulled = {}
    sources = {}
    for suffix, entry in (("ota", "maps/Show Down.ota"), ("tnt", "maps/Show Down.tnt")):
        output = work / f"show.{suffix}"
        result = run_tool(
            oa_tool,
            work,
            ["asset-extract", str(game_dir), entry, str(output), *archive_args],
        )
        if result.returncode != 0:
            raise Failure(
                f"asset-extract {entry} failed ({result.returncode}): {result.stderr.strip()}"
            )
        line = result.stdout.strip().splitlines()
        if len(line) != 1 or EXTRACTED.match(line[0]) is None:
            raise Failure(f"asset-extract {entry} printed {result.stdout!r}")
        kind, source, _size = EXTRACTED.match(line[0]).groups()
        if kind != "archive":
            raise Failure(f"{entry} is a loose file at {source}")
        pulled[suffix] = output
        sources[suffix] = Path(source)
    if sources["ota"].resolve() != sources["tnt"].resolve():
        raise Failure(
            f"the OTA is in {sources['ota']} and the TNT is in {sources['tnt']}"
        )
    listed = run_tool(oa_tool, work, ["list", str(sources["ota"])])
    if listed.returncode != 0:
        raise Failure(f"list failed: {listed.stderr.strip()}")
    exact = {}
    for line in listed.stdout.splitlines():
        path = line.split("\t", 1)[0]
        folded = fold_path(path)
        if folded in WANTED:
            exact[folded] = path
    missing = [name for name in WANTED if name not in exact]
    if missing:
        raise Failure(f"{sources['ota'].name} has no {', '.join(missing)}")
    return pulled["ota"], pulled["tnt"], sources["ota"], [exact[name] for name in WANTED]


def filtered_game(game_dir, work, archive, omitted):
    """A game folder whose one archive is the rewritten file."""
    filtered = work / "filtered-game"
    filtered.mkdir()
    archive_name = None
    try:
        for entry in game_dir.iterdir():
            if entry.resolve() == archive.resolve():
                archive_name = entry.name
                continue
            (filtered / entry.name).symlink_to(entry, target_is_directory=entry.is_dir())
    except OSError as error:
        print(f"native-demo-pack-map: cannot link the game folder ({error})", file=sys.stderr)
        return None
    if archive_name is None:
        raise Failure(f"{archive} is not a file in the game folder")
    shutil.copyfile(omitted, filtered / archive_name)
    return filtered


def install_pack(user, ota, tnt):
    """Installs the extracted bytes under a stem that is not the mission name."""
    pack = user / "Maps" / "d04-show"
    (pack / "maps").mkdir(parents=True)
    shutil.copyfile(ota, pack / "maps" / "d04 shore.ota")
    shutil.copyfile(tnt, pack / "maps" / "d04 shore.tnt")
    (pack / "oamap.yaml").write_text(MANIFEST, encoding="utf-8")


def play(native, game_dir, work, name, recording):
    """Plays the recording with a data folder of its own. Returns the finished process."""
    data = (work / f"{name}-data").resolve()
    data.mkdir()
    return run(native, game_dir, work, name, "--headless-check", "--play-demo", recording,
               "--match-ticks", TICKS, "--data-dir", data, timeout=RUN_TIMEOUT)


def report(result, name):
    """The digest line and the summary line."""
    text = result.stdout + "\n" + result.stderr
    ticks = TICK_LINE.findall(text)
    summaries = SUMMARY_LINE.findall(text)
    if len(ticks) != 1 or len(summaries) != 1:
        raise Failure(
            f"{name} printed {len(ticks)} demo tick lines and {len(summaries)} summary lines "
            f"(status {result.returncode}); see {name}.txt"
        )
    return ticks[0], summaries[0]


def map_lines(result):
    """Lines that name a pack chosen for the recording."""
    text = result.stdout + "\n" + result.stderr
    return [line for line in text.splitlines() if line.startswith("demo map:")]


def main():
    args = native_check.arguments(__doc__, fixtures={"default": ""}, oa_tool={"required": True, "type": Path})

    if not args.game_dir.is_dir():
        print("native-demo-pack-map: no game data", file=sys.stderr)
        return SKIP
    recording = show_down_recording(args.fixtures)
    if recording is None:
        print(
            "native-demo-pack-map: the Show Down recording is not in the fixtures folder",
            file=sys.stderr,
        )
        return SKIP
    if not args.oa_tool.is_file():
        print("native-demo-pack-map: oa-tool was not built", file=sys.stderr)
        return SKIP

    work = args.scratch_root / "demo-pack-map"
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)
    ota, tnt, archive, entries = extract_map(args.oa_tool, args.game_dir, work)
    omitted = work / "omitted.ccx"
    rewritten = run_tool(
        args.oa_tool,
        work,
        ["hpi-omit", str(archive), str(omitted), *entries],
    )
    if rewritten.returncode != 0:
        raise Failure(
            f"hpi-omit failed ({rewritten.returncode}): {rewritten.stderr.strip()}"
        )
    if rewritten.stdout.strip() != "omitted 2":
        raise Failure(f"hpi-omit printed {rewritten.stdout!r}")
    filtered = filtered_game(args.game_dir, work, archive, omitted)
    if filtered is None:
        return SKIP
    game = play(args.native, args.game_dir, work, "game", recording)
    install_pack(work / "pack-user", ota, tnt)
    pack = play(args.native, filtered, work, "pack", recording)
    if game.returncode != 0 or pack.returncode != 0:
        raise Failure(f"exit status {game.returncode} and {pack.returncode}")
    if map_lines(game):
        raise Failure(f"the game's own map printed {map_lines(game)}")
    if map_lines(pack) != [MAP_LINE]:
        raise Failure(f"the pack play printed {map_lines(pack)}")
    game_report = report(game, "game")
    pack_report = report(pack, "pack")
    if game_report[0] != pack_report[0]:
        raise Failure(f"demo tick line {game_report[0]} and {pack_report[0]}")
    if game_report[1] != pack_report[1]:
        raise Failure("the summary line differs")
    shutil.rmtree(work)
    print("native-demo-pack-map: the pack play matches the game's own map")
    return 0


if __name__ == "__main__":
    native_check.run(main, "native-demo-pack-map")
