#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Replay brains watch a recording played back and change nothing.

The fixture recording is played headless for 3,000 ticks three times:
plain, with replay-grid seated beside both recorded players from its folder,
and with the same brain packed as a .oabrain. Every 30 ticks replay-grid records
an 8-by-8 grid of its own units, the enemy units it sees and its sight, and
tries to move a unit and to say a line. The three plays print the same
`demo tick`, `demo player:` and `demo summary:` lines and exit alike. Each
record holds a header with the two replay seats and no player's name, 100
samples a seat from tick 30 to tick 3,000, and a result line a seat whose
units match the `demo player:` line. The two players' own grids differ, and
no enemy shows in a cell that neither the player's sight nor a neighbouring
cell's reaches: a unit is seen by a corner of its footprint, which can lie
in the next cell. Without the recording the check is skipped.
"""

import argparse
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import native_offline

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through; empty runs the executable directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))

TICKS = 3000
PERIOD = 30
GRID = 8
LAYERS = ("own", "enemies", "sight")
RUN_TIMEOUT_SECONDS = 600
BRAIN = "replay-grid"
VERSION = "1.0"
LEVEL = "watch"
# The flags the brain sets in each decision: it is a replay seat, the game is a
# replay, its move was taken, its line was sent.
REPLAY_SEAT_FLAG = 1
REPLAY_FLAG = 2
EXPECTED_DECISION = REPLAY_SEAT_FLAG | REPLAY_FLAG

DEMO_LINE = re.compile(r"^(demo tick \d+: .*|demo player: .*|demo summary: .*)$")
PLAYER_LINE = re.compile(r"^demo player: slot (\d+) units (\d+) ")
WATCHES = re.compile(r"^replay brain: slot (\d+) watches (\S+) (\S+) at (\S+)$")

MANIFEST = f"""oabrain: 1
id: {BRAIN}
name: "Replay Grid"
version: "{VERSION}"
author:
  name: "Ridge Testers"
description: "Watches a recorded player and records what it sees."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: {LEVEL}
    name: "Watch"
    difficulty: medium
"""

SCRIPT = """local hooks = {}
function hooks.fits()
  return true
end
function hooks.onTick(tick)
  if tick == 0 or tick % 30 ~= 0 then
    return
  end
  local flags = 0
  if me.replay then flags = flags + 1 end
  if game.mode == "replay" then flags = flags + 2 end
  local unit = me:units()[1]
  if unit ~= nil and unit:move({x = 100, z = 100}) then flags = flags + 4 end
  if brain.say("watching") then flags = flags + 8 end
  brain.record{features = {grid = brain.grid({"own", "enemies", "sight"}, 8)}, decision = flags}
end
return hooks
"""


class ScriptFailure(Exception):
    """A play that did not do what the check asked."""


def require(condition, output, message):
    """Stops the check when a play did not do what it should."""
    if condition:
        return
    print(output, end="" if output.endswith("\n") or output == "" else "\n")
    raise ScriptFailure(message)


def plant(folder):
    """Writes replay-grid: a manifest and brain.lua."""
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "oabrain.yaml").write_text(MANIFEST, encoding="utf-8")
    (folder / "brain.lua").write_text(SCRIPT, encoding="utf-8")


def pack(tool, folder, out):
    """Packs the folder into a .oabrain with oa-tool brain pack."""
    result = subprocess.run(
        [*RUNNER, str(tool), "brain", "pack", str(folder), "--out", str(out), "--force"],
        timeout=RUN_TIMEOUT_SECONDS,
        check=False,
        capture_output=True,
        text=True,
        errors="replace",
    )
    output = result.stdout + result.stderr
    require(result.returncode == 0 and out.is_file(), output, f"brain pack exited {result.returncode}")


def play(native, game_dir, recording, work, name, extra):
    """Plays the recording headless with fresh preferences. Returns status and output."""
    user = work / f"{name}-user"
    user.mkdir(parents=True, exist_ok=True)
    preferences = work / f"{name}.conf"
    preferences.write_text(
        "open-annihilation-preferences 1\n"
        '"open-annihilation.update-check" "never"\n'
        '"open-annihilation.content-updates" "never"\n',
        encoding="utf-8",
    )
    command = [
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
        "--headless-check",
        "--play-demo",
        str(recording),
        "--match-ticks",
        str(TICKS),
        *extra,
    ]
    environment = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    result = subprocess.run(
        command,
        cwd=work,
        env=environment,
        timeout=RUN_TIMEOUT_SECONDS,
        check=False,
        capture_output=True,
        text=True,
        errors="replace",
    )
    return result.returncode, result.stdout, result.stdout + result.stderr


def demo_lines(stdout):
    """The lines that say what the playback computed."""
    return [line for line in stdout.splitlines() if DEMO_LINE.match(line)]


def player_units(stdout):
    """Live units by recorded slot from 1, from the `demo player:` lines."""
    units = {}
    for line in stdout.splitlines():
        found = PLAYER_LINE.match(line)
        if found:
            units[int(found.group(1)) + 1] = int(found.group(2))
    return units


def recorded_names(recording):
    """The players' names as the fixture's file names them, after its last ` - `."""
    stem = recording.stem
    if " - " not in stem:
        return []
    return [name.strip() for name in stem.rsplit(" - ", 1)[1].split(",") if len(name.strip()) >= 3]


def layer(values, index):
    """One layer of a sample's grid, as rows of GRID counts of 65536ths."""
    start = index * GRID * GRID
    return [values[start + row * GRID : start + (row + 1) * GRID] for row in range(GRID)]


def sight_near(sight, row, column):
    """Whether the player sees any of the cell or the cells around it."""
    for near_row in range(max(0, row - 1), min(GRID, row + 2)):
        for near_column in range(max(0, column - 1), min(GRID, column + 2)):
            if sight[near_row][near_column] > 0:
                return True
    return False


def check_record(path, stdout, output, names):
    """Checks one record file. Returns the own grids and the enemy cells seen."""
    text = path.read_text(encoding="utf-8")
    for name in names:
        require(name not in text, output, "the record names a recorded player")
    lines = [json.loads(line) for line in text.splitlines()]
    require(lines and lines[0].get("kind") == "header", output, "the record has no header")
    header = lines[0]
    require(header.get("format") == 1, output, f"the header was {header!r}")
    seats = header.get("seats", [])
    require([seat.get("seat") for seat in seats] == [1, 2], output, f"the header seats were {seats!r}")
    for seat in seats:
        require(
            seat.get("brain") == BRAIN
            and seat.get("version") == VERSION
            and seat.get("level") == LEVEL
            and seat.get("replay") is True
            and isinstance(seat.get("side"), str)
            and seat.get("side") != ""
            and "name" not in seat,
            output,
            f"a header seat was {seat!r}",
        )
    samples = [line for line in lines if line.get("kind") == "sample"]
    results = [line for line in lines if line.get("kind") == "result"]
    require(len(lines) == 1 + len(samples) + len(results), output, "the record holds other lines")
    expected_ticks = list(range(PERIOD, TICKS + 1, PERIOD))
    own = {}
    enemy_cells = 0
    for seat in (1, 2):
        mine = [sample for sample in samples if sample.get("seat") == seat]
        require(
            [sample.get("tick") for sample in mine] == expected_ticks,
            output,
            f"seat {seat} sampled {len(mine)} ticks, not 30 to {TICKS}",
        )
        own[seat] = []
        for sample in mine:
            require(sample.get("decision") == EXPECTED_DECISION, output, f"seat {seat} decided {sample!r}")
            grid = sample["features"]["grid"]
            require(grid["shape"] == [len(LAYERS), GRID, GRID], output, f"the grid shape was {grid['shape']!r}")
            values = grid["values"]
            require(len(values) == len(LAYERS) * GRID * GRID, output, "a grid has the wrong size")
            own[seat].append(layer(values, 0))
            enemies = layer(values, 1)
            sight = layer(values, 2)
            for row in range(GRID):
                for column in range(GRID):
                    if enemies[row][column] == 0:
                        continue
                    enemy_cells += 1
                    require(
                        sight_near(sight, row, column),
                        output,
                        f"seat {seat} at tick {sample['tick']} shows an enemy out of sight "
                        f"in row {row}, column {column}",
                    )
    units = player_units(stdout)
    require([result.get("seat") for result in results] == [1, 2], output, f"the results were {results!r}")
    for result in results:
        require(
            list(result) == ["kind", "seat", "winner", "tick", "units", "outcome", "reason"]
            and result.get("outcome") in ("won", "lost", "unknown")
            and result.get("winner") is (result.get("outcome") == "won")
            and result.get("reason") == "replay"
            and result.get("tick") == TICKS
            and result.get("units") == units.get(result["seat"]),
            output,
            f"a result was {result!r}; the playback printed {units!r}",
        )
    return own, enemy_cells


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--oa-tool", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--recording", default="")
    parser.add_argument("--scratch-root", type=Path)
    arguments = parser.parse_args()
    recording = Path(arguments.recording) if arguments.recording else None
    if recording is None or not recording.is_file():
        print("replay brain playback check: skipped: the fixture recording is not here")
        raise SystemExit(77)
    native = arguments.native.resolve()
    tool = arguments.oa_tool.resolve()
    game_dir = arguments.game_dir.resolve()
    if arguments.scratch_root:
        arguments.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="F01-replay-playback-", dir=arguments.scratch_root) as scratch:
        work = Path(scratch)
        folder = work / "brains" / BRAIN
        plant(folder)
        packed = work / f"{BRAIN}.oabrain"
        pack(tool, folder, packed)

        status, plain_stdout, plain_out = play(native, game_dir, recording, work, "plain", [])
        plain = demo_lines(plain_stdout)
        require(any(line.startswith("demo summary:") for line in plain), plain_out, "no demo summary")
        require(any(line.startswith("demo tick ") for line in plain), plain_out, "no demo tick line")

        names = recorded_names(recording)
        owns = []
        enemy_cells = 0
        for name, brain in (("folder", folder), ("packed", packed)):
            record = work / f"{name}.jsonl"
            seated_status, stdout, output = play(
                native,
                game_dir,
                recording,
                work,
                name,
                ["--replay-brain", str(brain), "--brain-record", str(record)],
            )
            require(seated_status == status, output, f"the {name} play exited {seated_status}, not {status}")
            require(demo_lines(stdout) == plain, output, f"the {name} play's demo lines differ")
            watching = sorted(
                (int(found.group(1)), found.group(2), found.group(3), found.group(4))
                for found in map(WATCHES.match, stdout.splitlines())
                if found
            )
            require(
                watching == [(1, BRAIN, VERSION, LEVEL), (2, BRAIN, VERSION, LEVEL)],
                output,
                f"the {name} play seated {watching!r}",
            )
            require("removed:" not in stdout, output, f"the {name} play removed a replay seat")
            require(record.is_file(), output, f"the {name} play wrote no record")
            own, seen = check_record(record, stdout, output, names)
            require(own[1] != own[2], output, f"the {name} play's two own grids are the same")
            require(
                any(any(value > 0 for row in grid for value in row) for grid in own[1] + own[2]),
                output,
                f"the {name} play's own grids are empty",
            )
            owns.append(own)
            enemy_cells += seen
        require(owns[0] == owns[1], "", "the folder and the packed brain recorded different grids")

    print(
        f"replay brain playback check: ok: {TICKS} ticks, 100 samples a seat, "
        f"{enemy_cells} enemy cells all in sight, folder and package alike"
    )


if __name__ == "__main__":
    try:
        main()
    except ScriptFailure as failure:
        print(f"replay brain playback check failed: {failure}")
        raise SystemExit(1) from None
