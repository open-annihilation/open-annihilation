#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check --match-export on live headless matches.

1. A fight, --give-orders --combat 60 --seed 9 for 3000 ticks, played four
   times: with nothing more, with --match-export and --record-game, with
   --match-export --export-tracks 150, and with --record-game alone. The four
   write the same --trace-digest, so the export changes nothing the match
   computes.
2. While the second play runs, a reader follows its export the way a
   tracker does: it reads what the file holds every few milliseconds and
   takes a line only once its newline is there. Every line it takes is one
   JSON object, and the lines it took are the file's lines, in order.
3. The export holds one header first and one end line last, the header's
   players, a created line for each unit on the field at tick 0, an alliance
   line for each player, created, killed and shot lines, a tracks line every
   30 ticks with an economy line right after it, and the end line's
   summary. The play at 150 ticks has the same lines apart from its tracks
   and economy lines, which come every 150 ticks.
4. The two recordings play back to the same digest, player lines and
   summary, so the export leaves the recording as it was. The playback
   export of the recording made beside the live export holds the same lines
   as the live export, apart from what docs/replays.md, "A live match's
   export", lists: the units on the field at the start (created at tick 0
   live, at tick 1 in the playback, which finishes them as their first full
   records arrive), event lines one tick apart, places, velocities, health
   and build in the tracks lines, the economy figures and the end line's
   summary. Every event line pairs with one of the other export, and every
   unit of a tracks line is in the other's at that tick with the same slot
   and type, unless it was made or lost within a tick of it.
5. A brain match of two built-in players with --brain-record, with and
   without --match-export, prints the same brain match lines, digest
   included, and writes the same record file.
6. --match-export without --headless-check, without --match-ticks, and
   beside --battle-benchmark is refused with status 1 and its message.

Every file is under a scratch folder named for this check. The folder is
removed at the start and after a pass, so a second run starts as the first
did. A failure leaves the files in place for a look; the next run removes
them first. The script exits 77 when no game data is installed.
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
import threading
import time

import native_offline

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through; empty runs the executable directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))
RUN_TIMEOUT_SECONDS = 600
FIGHT_TICKS = 3000
FIGHT_SEED = "9"
BRAIN_TICKS = 1200
BRAIN_MAP = "Ashap Plateau"
# How often the reader looks at the file while the game writes it.
READ_EVERY_SECONDS = 0.002
EVENT_KINDS = ("created", "builder", "finished", "killed", "shot", "give")
KNOWN_KINDS = ("header", "alliance", "tracks", "economy", "end") + EVENT_KINDS
DEMO_TICK = re.compile(r"^demo tick \d+: digest [0-9a-f]{16}, .*$", re.MULTILINE)
DEMO_PLAYER = re.compile(r"^demo player: .*$", re.MULTILINE)
DEMO_SUMMARY = re.compile(r"^demo summary: .*$", re.MULTILINE)
BRAIN_LINE = re.compile(r"^brain match: .*$", re.MULTILINE)
SUMMARY = re.compile(r"^match summary: tick (\d+), digest [0-9a-f]{16}$")


class CheckFailure(Exception):
    """The game or an export did not do what this check requires."""


def game_command(native, game_dir, work, name, arguments):
    """The game's command line for one run in its own user folder."""
    preferences = (work / f"{name}.conf").resolve()
    native_offline.ensure(preferences)
    user = (work / f"{name}-user").resolve()
    user.mkdir(parents=True, exist_ok=True)
    return [
        *RUNNER,
        str(native),
        "--game-dir",
        str(game_dir),
        "--skip-intro",
        "--mute",
        "--preferences-file",
        str(preferences),
        "--user-folder",
        str(user),
        "--data-dir",
        str((work / f"{name}-data").resolve()),
        *arguments,
    ]


def run_game(native, game_dir, work, name, arguments):
    """Runs the game to its end. Returns its status and combined output, also kept in NAME.txt."""
    try:
        result = subprocess.run(
            game_command(native, game_dir, work, name, arguments),
            cwd=work,
            timeout=RUN_TIMEOUT_SECONDS,
            check=False,
            capture_output=True,
            text=True,
            errors="replace",
        )
    except subprocess.TimeoutExpired as error:
        raise CheckFailure(f"{name} took longer than {RUN_TIMEOUT_SECONDS} s") from error
    output = result.stdout + result.stderr
    (work / f"{name}.txt").write_text(output, encoding="utf-8")
    return result.returncode, output


class Follower:
    """Reads a file while another program writes it, taking only whole lines."""

    def __init__(self, path):
        self.path = path
        self.offset = 0
        self.held = b""
        self.lines = []
        self.reads = 0
        self.reads_inside_a_line = 0
        self.bad = []

    def read_once(self):
        """Takes every whole line the file holds past what was read."""
        try:
            with open(self.path, "rb") as stream:
                stream.seek(self.offset)
                added = stream.read()
        except FileNotFoundError:
            return
        if not added:
            return
        self.offset += len(added)
        self.reads += 1
        if not added.endswith(b"\n"):
            self.reads_inside_a_line += 1
        self.held += added
        *whole, self.held = self.held.split(b"\n")
        for line in whole:
            try:
                row = json.loads(line.decode("utf-8"))
            except (UnicodeDecodeError, json.JSONDecodeError):
                row = None
            if not isinstance(row, dict):
                self.bad.append(line[:80])
            self.lines.append(line)


def run_followed(native, game_dir, work, name, arguments, export):
    """Runs the game while a Follower reads its export. Returns status, output and the follower."""
    follower = Follower(export)
    done = threading.Event()

    def follow():
        while not done.is_set():
            follower.read_once()
            time.sleep(READ_EVERY_SECONDS)

    reader = threading.Thread(target=follow, daemon=True)
    reader.start()
    try:
        status, output = run_game(native, game_dir, work, name, arguments)
    finally:
        done.set()
        reader.join()
    follower.read_once()
    return status, output, follower


def read_rows(path):
    """The export's lines as objects, each checked to be one JSON object of a known kind."""
    rows = []
    with open(path, "rb") as stream:
        raw = stream.read()
    if not raw.endswith(b"\n"):
        raise CheckFailure(f"{path.name} does not end with a whole line")
    for number, line in enumerate(raw.split(b"\n")[:-1], start=1):
        try:
            row = json.loads(line.decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError) as error:
            raise CheckFailure(f"{path.name}:{number} is not JSON: {error}") from error
        if not isinstance(row, dict) or row.get("kind") not in KNOWN_KINDS:
            raise CheckFailure(f"{path.name}:{number} is not a line of a known kind")
        rows.append(row)
    return rows


def check_live_shape(rows, spacing, ticks, name, required=("created", "killed", "shot")):
    """Header first, end last, opening lines, events, and tracks with their economy lines."""
    kinds = [row["kind"] for row in rows]
    if kinds[0] != "header" or kinds.count("header") != 1:
        raise CheckFailure(f"{name} does not start with its one header")
    if kinds[-1] != "end" or kinds.count("end") != 1:
        raise CheckFailure(f"{name} does not end with its one end line")
    header = rows[0]
    slots = [player["slot"] for player in header["players"]]
    if len(slots) < 2 or header["format"] != 1 or not header["recorder"].startswith("Open Annihilation"):
        raise CheckFailure(f"{name}'s header is {header}")
    opening = [row for row in rows if row["kind"] == "created" and row["tick"] == 0]
    if not opening or kinds.index("created") != 1:
        raise CheckFailure(f"{name} does not create the units on the field at tick 0 after its header")
    alliances = [row for row in rows if row["kind"] == "alliance" and row["tick"] == 0]
    if [row["slot"] for row in alliances] != list(range(max(slots) + 1)):
        raise CheckFailure(f"{name} has alliance lines for slots {[row['slot'] for row in alliances]}")
    for kind in required:
        if kind not in kinds[2:]:
            raise CheckFailure(f"{name} has no {kind} line")
    previous = -1
    for row in rows[1:-1]:
        if row["tick"] < previous:
            raise CheckFailure(f"{name} goes back from tick {previous} to {row['tick']}")
        previous = row["tick"]
    tracks = [index for index, kind in enumerate(kinds) if kind == "tracks"]
    expected = list(range(spacing, ticks + 1, spacing))
    if [rows[index]["tick"] for index in tracks] != expected:
        raise CheckFailure(f"{name}'s tracks lines are not every {spacing} ticks to {ticks}")
    for index in tracks:
        economy = rows[index + 1]
        if economy["kind"] != "economy" or economy["tick"] != rows[index]["tick"]:
            raise CheckFailure(f"{name}'s tracks line at {rows[index]['tick']} has no economy line after it")
        if [player[0] for player in economy["players"]] != slots or any(
            len(player) != 9 for player in economy["players"]
        ):
            raise CheckFailure(f"{name}'s economy line at {economy['tick']} is {economy}")
    if kinds.count("economy") != len(tracks):
        raise CheckFailure(f"{name} has economy lines away from its tracks lines")
    end = rows[-1]
    matched = SUMMARY.match(end["summary"])
    if end["tick"] != ticks or matched is None or int(matched.group(1)) != ticks:
        raise CheckFailure(f"{name}'s end line is {end}")
    if [seat["slot"] for seat in end["players"]] != slots:
        raise CheckFailure(f"{name}'s end line names the slots {[seat['slot'] for seat in end['players']]}")


def without_tick(row):
    """A line's content apart from its tick, for pairing lines of two exports."""
    content = dict(row)
    content.pop("tick", None)
    return json.dumps(content, sort_keys=True)


def compare_with_playback(live, played):
    """Pairs a live export's lines with a playback export's of the same match.

    Returns a short account of what was compared. Raises CheckFailure for a
    difference that docs/replays.md does not list.
    """
    if live[0] != played[0]:
        raise CheckFailure(f"the headers differ:\n{live[0]}\n{played[0]}")
    if [r for r in live if r["kind"] == "alliance"] != [r for r in played if r["kind"] == "alliance"]:
        raise CheckFailure("the alliance lines differ")
    opening = {row["id"] for row in live if row["kind"] == "created" and row["tick"] == 0}
    paired = 0
    one_apart = 0
    for kind in EVENT_KINDS:
        waiting = {}
        for row in played:
            if row["kind"] == kind:
                waiting.setdefault(without_tick(row), []).append(row["tick"])
        for row in live:
            if row["kind"] != kind:
                continue
            ticks = waiting.get(without_tick(row), [])
            # A unit's id can come back after the unit is gone, so lines with the
            # same content are told apart by their tick. A unit on the field when
            # the export opens is created at tick 0 live, at tick 1 in a playback.
            # Any other line is at the same tick or one earlier in the playback.
            if kind == "created" and row["tick"] == 0:
                near = [tick for tick in ticks if tick == 1]
            else:
                near = [tick for tick in ticks if row["tick"] - tick in (0, 1)]
            if not near:
                raise CheckFailure(f"the playback has no line near the tick of {row}; it has {ticks}")
            other = near[0]
            ticks.remove(other)
            if row["tick"] != other and not (kind == "created" and row["tick"] == 0):
                one_apart += 1
            paired += 1
        # A playback finishes each unit on the field at the start as its first
        # full record arrives, which the live export, where it is finished, does not.
        opening_finishes = set()
        for content, ticks in waiting.items():
            for tick in ticks:
                row = json.loads(content)
                if kind == "finished" and row["id"] in opening and row["id"] not in opening_finishes:
                    opening_finishes.add(row["id"])
                    continue
                raise CheckFailure(f"the live export has no {kind} line for {content} at tick {tick}")
    live_tracks = {row["tick"]: row for row in live if row["kind"] == "tracks"}
    played_tracks = {row["tick"]: row for row in played if row["kind"] == "tracks"}
    if sorted(live_tracks) != sorted(played_tracks):
        raise CheckFailure("the tracks lines are at different ticks")
    # A unit made or lost one tick off a tracks tick may be in one line only.
    near = {}
    for row in live + played:
        if row["kind"] in ("created", "killed"):
            near.setdefault(row["id"], set()).update((row["tick"] - 1, row["tick"], row["tick"] + 1))
    rows_compared = 0
    rows_placed_alike = 0
    for tick, line in live_tracks.items():
        mine = {unit[0]: unit for unit in line["units"]}
        theirs = {unit[0]: unit for unit in played_tracks[tick]["units"]}
        for unit in set(mine) | set(theirs):
            if unit not in mine or unit not in theirs:
                if tick not in near.get(unit, set()):
                    raise CheckFailure(f"unit {unit} is in one tracks line at {tick} only")
                continue
            # The id, slot and type agree. A playback moves a unit as the
            # recording's unit states and full records say, so its place and
            # velocity can drift until the next full record; health and build
            # follow the full records too.
            a = mine[unit]
            b = theirs[unit]
            if a[:3] != b[:3]:
                raise CheckFailure(f"at tick {tick} the live export has {a}, the playback {b}")
            rows_compared += 1
            if a[3:5] == b[3:5] and a[7:] == b[7:]:
                rows_placed_alike += 1
    live_economy = [(row["tick"], [p[0] for p in row["players"]]) for row in live if row["kind"] == "economy"]
    played_economy = [(row["tick"], [p[0] for p in row["players"]]) for row in played if row["kind"] == "economy"]
    if live_economy != played_economy:
        raise CheckFailure("the economy lines are at different ticks or name other players")
    if live[-1]["tick"] != played[-1]["tick"] or live[-1]["players"] != played[-1]["players"]:
        raise CheckFailure(f"the end lines differ:\n{live[-1]}\n{played[-1]}")
    return (
        f"{paired} event lines paired, {one_apart} of them one tick apart; "
        f"{len(live_tracks)} tracks lines with {rows_compared} units in both, "
        f"{rows_placed_alike} of them at the same place and velocity"
    )


def playback_report(output, name):
    """A playback's demo tick, player and summary lines."""
    ticks = DEMO_TICK.findall(output)
    summaries = DEMO_SUMMARY.findall(output)
    if len(ticks) != 1 or len(summaries) != 1:
        raise CheckFailure(f"{name} printed {len(ticks)} demo tick and {len(summaries)} summary lines")
    return [ticks[0], *DEMO_PLAYER.findall(output), summaries[0]]


def check_fight(native, game_dir, work):
    """Steps 1 to 4."""
    fight = ["--headless-check", "--give-orders", "--combat", "60", "--seed", FIGHT_SEED,
             "--match-ticks", str(FIGHT_TICKS)]
    live = work / "live.jsonl"
    spaced = work / "spaced.jsonl"
    recorded = work / "with-export.oademo"
    plain_recording = work / "without-export.oademo"
    plays = {
        "plain": [],
        "export": ["--match-export", str(live.resolve()), "--record-game", str(recorded.resolve())],
        "spaced": ["--match-export", str(spaced.resolve()), "--export-tracks", "150"],
        "recorded": ["--record-game", str(plain_recording.resolve())],
    }
    traces = {}
    follower = None
    for name, extra in plays.items():
        trace = work / f"{name}.trace"
        arguments = [*fight, "--trace-digest", str(trace.resolve()), *extra]
        if name == "export":
            status, output, follower = run_followed(native, game_dir, work, name, arguments, live)
        else:
            status, output = run_game(native, game_dir, work, name, arguments)
        if status != 0 or not trace.is_file():
            raise CheckFailure(f"the {name} fight exited with {status}; see {name}.txt")
        if "match export:" in output:
            raise CheckFailure(f"the {name} fight said: {output}")
        traces[name] = trace.read_bytes()
    for name, trace in traces.items():
        if trace != traces["plain"]:
            raise CheckFailure(f"the {name} fight's trace digest differs from the plain fight's")
    print(f"match export: the fight writes the same trace with and without --match-export, "
          f"with --export-tracks 150 and with --record-game")

    rows = read_rows(live)
    if follower.bad:
        raise CheckFailure(f"the reader took lines that are not JSON: {follower.bad}")
    if follower.lines != [line for line in live.read_bytes().split(b"\n")[:-1]] or follower.held:
        raise CheckFailure("the lines the reader took are not the file's lines")
    print(f"match export: a reader following the file took {len(follower.lines)} whole lines in "
          f"{follower.reads} reads; {follower.reads_inside_a_line} reads ended inside a line, "
          f"which it kept for the next")
    check_live_shape(rows, 30, FIGHT_TICKS, live.name)
    spaced_rows = read_rows(spaced)
    check_live_shape(spaced_rows, 150, FIGHT_TICKS, spaced.name)
    def events(lines):
        return [row for row in lines if row["kind"] not in ("tracks", "economy", "end")]
    if events(rows) != events(spaced_rows):
        raise CheckFailure("the export at 150 ticks has other event lines than the export at 30")
    print("match export: the live export has its header, opening lines, events, tracks and economy "
          "lines every 30 ticks and its end line; at 150 ticks the same events")

    reports = {}
    for name, recording in (("with-export", recorded), ("without-export", plain_recording)):
        play = work / f"{name}-play.jsonl"
        status, output = run_game(native, game_dir, work, f"{name}-play", [
            "--headless-check", "--play-demo", str(recording.resolve()), "--demo-export",
            str(play.resolve()), "--match-ticks", str(FIGHT_TICKS)])
        if status != 0:
            raise CheckFailure(f"the {name} recording played back with status {status}")
        reports[name] = playback_report(output, f"{name}-play")
    if reports["with-export"] != reports["without-export"]:
        raise CheckFailure("the recordings made with and without --match-export play back differently")
    print("match export: the recordings made with and without --match-export play back alike")
    account = compare_with_playback(rows, read_rows(work / "with-export-play.jsonl"))
    print(f"match export: the playback export of the recording matches the live export: {account}")


def check_brain_match(native, game_dir, work):
    """Step 5."""
    match = ["--headless-check", "--brain-match", "builtin,builtin", "--brain-levels", "hard,hard",
             "--brain-map", BRAIN_MAP, "--seed", "1", "--match-ticks", str(BRAIN_TICKS)]
    printed = {}
    records = {}
    for name in ("brain-plain", "brain-export"):
        record = work / f"{name}.record.jsonl"
        extra = ["--brain-record", str(record.resolve())]
        if name == "brain-export":
            extra += ["--match-export", str((work / "brain.jsonl").resolve())]
        status, output = run_game(native, game_dir, work, name, [*match, *extra])
        if status != 0 or not record.is_file():
            raise CheckFailure(f"{name} exited with {status}; see {name}.txt")
        printed[name] = BRAIN_LINE.findall(output)
        records[name] = record.read_bytes()
    if not any(line.startswith("brain match: digest ") for line in printed["brain-plain"]):
        raise CheckFailure("the brain match printed no digest")
    if printed["brain-plain"] != printed["brain-export"]:
        raise CheckFailure("the brain match prints other lines with --match-export")
    if records["brain-plain"] != records["brain-export"]:
        raise CheckFailure("the brain match writes another --brain-record file with --match-export")
    # Two computer players have not fought in so short a match: units are made.
    check_live_shape(read_rows(work / "brain.jsonl"), 30, BRAIN_TICKS, "brain.jsonl", ("created",))
    print("match export: a brain match with --brain-record prints the same lines and record with "
          "--match-export")


def check_refusals(native, game_dir, work):
    """Step 6."""
    export = str((work / "refused.jsonl").resolve())
    cases = (
        (["--match-export", export], "--match-export needs --headless-check"),
        (["--headless-check", "--match-export", export], "--match-export needs --match-ticks"),
        (["--battle-benchmark", str((work / "report.json").resolve()), "--match-export", export],
         "--battle-benchmark cannot be used with --match-export"),
    )
    for number, (arguments, message) in enumerate(cases, start=1):
        status, output = run_game(native, game_dir, work, f"refused-{number}", arguments)
        if status != 1 or message not in output:
            raise CheckFailure(f"{arguments} gave status {status} and not {message!r}")
    if (work / "refused.jsonl").exists():
        raise CheckFailure("a refused run wrote its export")
    print("match export: --match-export is refused without --headless-check or --match-ticks, "
          "and beside --battle-benchmark")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--native", required=True, type=Path)
    parser.add_argument("--game-dir", required=True, type=Path)
    parser.add_argument("--scratch-root", required=True, type=Path)
    args = parser.parse_args()
    if not args.game_dir.is_dir() or not any(args.game_dir.iterdir()):
        print("native-match-export: no game data", file=sys.stderr)
        return 77
    work = args.scratch_root / "R27-match-export"
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    try:
        check_fight(args.native, args.game_dir, work)
        check_brain_match(args.native, args.game_dir, work)
        check_refusals(args.native, args.game_dir, work)
    except CheckFailure as error:
        print(f"native-match-export: {error}", file=sys.stderr)
        print(f"native-match-export: the files are in {work}", file=sys.stderr)
        return 1
    shutil.rmtree(work, ignore_errors=True)
    print("native-match-export: passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
