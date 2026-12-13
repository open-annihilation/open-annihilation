#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Replay brains watch a recording played back, see each player's own view, and change nothing.

The fixture recording is played headless for 3,000 ticks three times:
plain, with replay-grid seated beside both recorded players from its folder,
and with the same brain packed as a .oabrain. Every 30 ticks replay-grid records
an 8-by-8 grid of its own units, the enemy units it sees, its sight and its
explored ground, and the enemy units its unit set holds, and tries to move a
unit and to say a line. The three plays print the same `demo tick`,
`demo player:` and `demo summary:` lines and exit alike.

Each record holds a header with the recording's visibility rules and the two
replay seats and no player's name, 100 samples a seat from tick 30 to tick
3,000, and a result line a seat whose units match the `demo player:` line.
The view is the player's under the recording's own rules, not the whole map
the viewer is shown: at tick 300 each seat's sight covers clearly less than
the map, and its enemies hold none of the other player's units at their
start. Its explored ground covers clearly less than the map and grows over
the game when the recorded game was played with mapping, and is the whole
terrain when it was played with the terrain mapped, as the fixture was. The two players' own grids differ, and
no enemy shows in a cell that neither the player's sight nor a neighbouring
cell's reaches: a unit is seen by a corner of its footprint, which can lie
in the next cell.

A copy of replay-grid that raises at tick 600 is removed from both seats
with one line each, the playback printing the same lines; its samples stop
at tick 570 and its results say `removed` at tick 600.

Building sites follow the seat's own view too. A brain beside slot 2 notes
the cells its finished buildings stand on at tick 15,000. A brain beside
slot 1 then asks `brain.site` at each of those cells, and `me:sees` at the
site's centre, at tick 300, before the buildings stood, and at tick 15,000.
Every site out of slot 1's sight at tick 15,000 gives the answer it gave at
tick 300, and every one in sight is refused.

A probe beside both players for 1,100 ticks reads each commander's handle and
unit-set build as finished at ticks 2, 500 and 1,100, the map's start list,
and each seat's own start as the start nearest that commander's position.
The other player's start stays empty. Its demo lines match a play with no brain.

When `--fixed-recording` names a recording whose host block has fixed
locations, and `--fixed-mod-dir` names the mod it plays under, every seat
reads every start at tick 0, each the start nearest that commander's
position at tick 2. The flag may be repeated. A recording whose commanders
are not in slot order is one of them. Without the mod the fixed part is
skipped. A commander that replaces a published start is a failure. The
live deal may differ, and that cross-check is not.

The whole recording is then played twice more, plain and with replay-grid
from its folder: the same lines again, enemies seen in sight, a seat's sight
gone once its units are, and results decided when the recorded game was,
slot 1 won and slot 2 lost, with the tick that decided it and the deciding
alliance named. Without the recording the check is skipped.
"""

import argparse
import json
import os
from pathlib import Path
import shutil
import re
import shlex
import subprocess
import tempfile
import native_offline

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through; empty runs the executable directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))

TICKS = 3000
# The tick the stopping brain raises at.
STOP_TICK = 600
# More ticks than the fixture holds: the play runs to the recording's end.
WHOLE_RECORDING = 1000000
PERIOD = 30
GRID = 8
LAYERS = ("own", "enemies", "sight", "explored")
# The rows the enemy unit set keeps, and the tick the view is checked at.
SET_LIMIT = 64
EARLY_TICK = 300
# At most this many of the grid's 64 cells may be in sight or explored at
# EARLY_TICK: clearly less than the whole map.
EARLY_CELLS = 40
RUN_TIMEOUT_SECONDS = 600
BRAIN = "replay-grid"
VERSION = "1.0"
LEVEL = "watch"
# The tick slot 2's buildings are looked at, the building brain.site is asked
# about, and the fewest of slot 2's buildings out of slot 1's sight then.
SITE_TICK = 15000
SITE_TYPE = "CORRAD"
SITE_HIDDEN = 5
# Ticks a probe reads the commander's build and the seat's own start.
OPENING_TICKS = 1100
OPENING_AT = (2, 500, 1100)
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
  local enemies = brain.unit_set{who = "enemies", fields = {"x", "z"}, limit = 64}
  brain.record{
    features = {
      grid = brain.grid({"own", "enemies", "sight", "explored"}, 8),
      enemy_set = enemies,
    },
    decision = flags,
  }
end
return hooks
"""


# replay-grid that raises at STOP_TICK, after recording what it can see.
STOPPING_SCRIPT = SCRIPT.replace(
    "  if tick == 0 or tick % 30 ~= 0 then",
    "  if tick >= %d then error('stopped here') end\n  if tick == 0 or tick %% 30 ~= 0 then" % STOP_TICK,
)


# Notes the cells under the seat's finished buildings at SITE_TICK: their
# count, then each building's cell across and down.
BUILDINGS_SCRIPT = """local hooks = {}
function hooks.fits()
  return true
end
function hooks.onTick(tick)
  if tick ~= %d then
    return
  end
  local cells = {0}
  for _, unit in ipairs(me:units()) do
    if unit.building and unit.finished then
      cells[#cells + 1] = unit.x:floor() // 16
      cells[#cells + 1] = unit.z:floor() // 16
    end
  end
  cells[1] = (#cells - 1) // 2
  brain.record{features = {cells = brain.tensor(cells)}, decision = 0}
end
return hooks
""" % SITE_TICK

# Both seats, for the first 1,100 ticks. The commander's handle and its unit-set
# build read finished, the start list is filled, and each seat's own start is
# the map start nearest where its commander was created. Fixture 720's host
# block leaves fixed locations clear, so the rule stays random and the other
# player's start stays empty.
OPENING_SCRIPT = """local hooks = {}
function hooks.fits()
  return true
end
function hooks.onTick(tick)
  if tick ~= 2 and tick ~= 500 and tick ~= 1100 then
    return
  end
  local tensor, handles = brain.unit_set{who = "own", fields = {"build"}, limit = 32}
  local by_slot = {}
  for i = 1, #handles do
    by_slot[handles[i].slot] = tensor:get(i):tonumber()
  end
  local fin, built, cx, cz = 0, 0, 0, 0
  for _, unit in ipairs(me:units()) do
    local name = unit.type_name
    if name == "ARMCOM" or name == "CORCOM" then
      fin = unit.finished and 1 or 0
      local share = by_slot[unit.slot] or 0
      built = share > 0.5 and 1 or 0
      cx = unit.x:floor()
      cz = unit.z:floor()
    end
  end
  local starts = game.map:starts() or {}
  local own_start, own_x, own_z, other_start = -1, -1, -1, -1
  for _, row in ipairs(me:players()) do
    if row.player == me.player then
      own_start = row.start or -1
      if row.start_x then own_x = row.start_x:floor() end
      if row.start_z then own_z = row.start_z:floor() end
    else
      other_start = row.start or -1
    end
  end
  local row = {
    #starts, own_start, other_start, own_x, own_z, cx, cz, fin, built,
    game.starts == "random" and 1 or 0, #starts,
  }
  for i = 1, #starts do
    row[#row + 1] = starts[i].index
    row[#row + 1] = starts[i].x:floor()
    row[#row + 1] = starts[i].z:floor()
  end
  brain.record{features = {opening = brain.tensor(row)}, decision = tick}
end
return hooks
"""


# Every seat of a fixed-start recording, at tick 0 and tick 2. Tick 0 is
# before the commanders exist, and each opening commander's start is filled.
FIXED_SCRIPT = """local hooks = {}
function hooks.fits()
  return true
end
function hooks.onTick(tick)
  if tick ~= 0 and tick ~= 2 then
    return
  end
  local starts = game.map:starts() or {}
  local players = me:players()
  local row = {
    #starts,
    game.starts == "fixed" and 1 or 0,
    #players,
  }
  for _, player in ipairs(players) do
    row[#row + 1] = player.player
    row[#row + 1] = player.start or -1
  end
  local fin, cx, cz = 0, 0, 0
  for _, unit in ipairs(me:units()) do
    local name = unit.type_name
    if name == "ARMCOM" or name == "CORCOM" then
      fin = unit.finished and 1 or 0
      cx = unit.x:floor()
      cz = unit.z:floor()
    end
  end
  row[#row + 1] = cx
  row[#row + 1] = cz
  row[#row + 1] = fin
  for i = 1, #starts do
    row[#row + 1] = starts[i].index
    row[#row + 1] = starts[i].x:floor()
    row[#row + 1] = starts[i].z:floor()
  end
  brain.record{features = {opening = brain.tensor(row)}, decision = tick}
end
return hooks
"""


def check_fixed(path, output):
    """Every opening start known at tick 0, and each commander's own start at tick 2."""
    samples = [line for line in record_lines(path) if line.get("kind") == "sample"]
    require(samples, output, "the fixed-start brain recorded nothing")
    parsed = []
    for sample in samples:
        values = [value // 65536 for value in sample["features"]["opening"]["values"]]
        require(len(values) >= 6, output, f"the fixed-start row was {values!r}")
        count = values[0]
        players = values[2]
        head = 3 + 2 * players
        require(
            count >= 2 and players >= 2 and len(values) == head + 3 + 3 * count,
            output,
            f"the fixed-start list was {values!r}",
        )
        require(values[1] == 1, output, f"game.starts was not fixed at tick {sample['tick']}")
        assigned = {
            values[3 + 2 * index]: values[4 + 2 * index] for index in range(players)
        }
        starts = [
            (values[head + 3 + 3 * index], values[head + 4 + 3 * index], values[head + 5 + 3 * index])
            for index in range(count)
        ]
        parsed.append(
            {
                "seat": sample["seat"],
                "tick": sample["tick"],
                "assigned": assigned,
                "commander": (values[head], values[head + 1], values[head + 2]),
                "starts": starts,
            }
        )
    seats = sorted({row["seat"] for row in parsed})
    require(len(seats) >= 2, output, f"the fixed-start brain seated {seats!r}")
    expected = [(seat, tick) for tick in (0, 2) for seat in seats]
    got = [(row["seat"], row["tick"]) for row in parsed]
    require(sorted(got) == sorted(expected), output, f"the fixed-start brain recorded {got!r}")
    by_tick = {}
    for row in parsed:
        by_tick.setdefault(row["tick"], []).append(row)
    opening = by_tick[0][0]["assigned"]
    for row in by_tick[0] + by_tick[2]:
        require(
            row["assigned"] == opening,
            output,
            f"seat {row['seat']} at tick {row['tick']} reads {row['assigned']}, not {opening}",
        )
    at_two = {}
    for row in by_tick[2]:
        finished, com_x, com_z = row["commander"][2], row["commander"][0], row["commander"][1]
        require(finished == 1, output, f"seat {row['seat']} at tick 2 reads its commander unfinished")
        nearest = min(
            row["starts"],
            key=lambda start: ((start[1] - com_x) ** 2 + (start[2] - com_z) ** 2, start[0]),
        )
        own = row["assigned"][row["seat"] - 1]
        require(
            own == nearest[0] and own > 0,
            output,
            f"seat {row['seat']} reads start {own}; its commander is at ({com_x}, {com_z}), nearest {nearest}",
        )
        at_two[row["seat"]] = own
    require(len(set(at_two.values())) == len(at_two), output, f"two seats share a start: {at_two}")


def check_opening(path, output):
    """Commander finished, unit-set build full, and each seat's own nearest start."""
    samples = [line for line in record_lines(path) if line.get("kind") == "sample"]
    expected = [(seat, tick) for tick in OPENING_AT for seat in (1, 2)]
    got = [(sample.get("seat"), sample.get("tick")) for sample in samples]
    require(sorted(got) == sorted(expected), output, f"the opening brain recorded {got!r}")
    by_seat = {}
    for sample in samples:
        values = [value // 65536 for value in sample["features"]["opening"]["values"]]
        require(len(values) >= 11, output, f"the opening row was {values!r}")
        count = values[0]
        require(
            count >= 2 and values[10] == count and len(values) == 11 + 3 * count,
            output,
            f"the start list was {values!r}",
        )
        starts = [
            (values[11 + 3 * index], values[12 + 3 * index], values[13 + 3 * index])
            for index in range(count)
        ]
        own_start, other_start = values[1], values[2]
        own_x, own_z = values[3], values[4]
        com_x, com_z = values[5], values[6]
        finished, built, random_rule = values[7], values[8], values[9]
        require(finished == 1 and built == 1, output, f"seat {sample['seat']} at tick {sample['tick']} reads build {built} finished {finished}")
        require(
            random_rule == 1,
            output,
            f"game.starts was not random at tick {sample['tick']}; "
            "fixture 720's host block leaves fixed locations clear",
        )
        require(other_start == -1, output, f"seat {sample['seat']} reads the other player's start {other_start}")
        nearest = min(starts, key=lambda start: ((start[1] - com_x) ** 2 + (start[2] - com_z) ** 2, start[0]))
        require(
            own_start == nearest[0] and own_x == nearest[1] and own_z == nearest[2],
            output,
            f"seat {sample['seat']} at tick {sample['tick']} reads start {own_start} at ({own_x}, {own_z}); "
            f"its commander is at ({com_x}, {com_z}), nearest {nearest}",
        )
        by_seat.setdefault(sample["seat"], own_start)
    require(
        len(set(by_seat.values())) == 2,
        output,
        f"the two seats share a start: {by_seat}",
    )


# Asks brain.site for a building whose footprint covers each cell, and
# me:sees at that site's centre, at EARLY_TICK and at SITE_TICK. The cells
# are filled in as `cx, cz` pairs.
SITES_SCRIPT = """local cells = {%s}
local hooks = {}
function hooks.fits()
  return true
end
function hooks.onTick(tick)
  if tick ~= %d and tick ~= %d then
    return
  end
  local clear, seen = {}, {}
  for i = 1, #cells, 2 do
    local cx, cz = cells[i] - 1, cells[i + 1] - 1
    clear[#clear + 1] = brain.site("%s", cx, cz) and 1 or 0
    local y = game.map:height(cx, cz) or 0
    seen[#seen + 1] = me:sees(cx * 16 + 16, cz * 16 + 16, y) and 1 or 0
  end
  brain.record{features = {clear = brain.tensor(clear), seen = brain.tensor(seen)}, decision = tick}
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


def plant(folder, script=SCRIPT):
    """Writes replay-grid: a manifest and brain.lua."""
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "oabrain.yaml").write_text(MANIFEST, encoding="utf-8")
    (folder / "brain.lua").write_text(script, encoding="utf-8")


def check_removed(path, stdout, output):
    """A seat removed partway: its samples stop and its result says when."""
    require(
        sorted(re.findall(r"^replay brain: slot (\d) removed: .*stopped here", stdout, re.MULTILINE))
        == ["1", "2"],
        output,
        "the stopping seats were not each removed once",
    )
    lines = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
    samples = [line for line in lines if line.get("kind") == "sample"]
    results = [line for line in lines if line.get("kind") == "result"]
    require(
        sorted({sample["tick"] for sample in samples}) == list(range(PERIOD, STOP_TICK, PERIOD)),
        output,
        "the removed seats sampled past their removal",
    )
    require(
        [result.get("seat") for result in results] == [1, 2]
        and all(
            result.get("reason") == "removed"
            and result.get("removed") == STOP_TICK
            and list(result)[-1] == "removed"
            for result in results
        ),
        output,
        f"the removed seats' results were {results!r}",
    )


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


def install_map_packs(user, packs):
    """Copies pack folders into the run's Maps directory."""
    if not packs:
        return
    maps = user / "Maps"
    maps.mkdir(parents=True, exist_ok=True)
    for pack in packs:
        dest = maps / pack.name
        if dest.exists():
            shutil.rmtree(dest)
        shutil.copytree(pack, dest)


def play(native, game_dir, recording, work, name, extra, ticks=TICKS, mod_dir=None, map_packs=()):
    """Plays the recording headless with fresh preferences. Returns status and output."""
    user = work / f"{name}-user"
    user.mkdir(parents=True, exist_ok=True)
    install_map_packs(user, map_packs)
    preferences = work / f"{name}.conf"
    preferences.write_text(
        "open-annihilation-preferences 1\n"
        '"open-annihilation.update-check" "never"\n'
        '"open-annihilation.content-updates" "never"\n',
        encoding="utf-8",
    )
    data = work / f"{name}-data"
    data.mkdir(parents=True, exist_ok=True)
    command = [
        *RUNNER,
        str(native),
        "--game-dir",
        str(game_dir),
        "--skip-intro",
        "--mute",
        "--preferences-file",
        str(preferences),
        "--data-dir",
        str(data),
        "--user-folder",
        str(user),
        "--headless-check",
        "--play-demo",
        str(recording),
        "--match-ticks",
        str(ticks),
        *extra,
    ]
    if mod_dir is not None:
        command[command.index("--play-demo"):command.index("--play-demo")] = [
            "--mod-dir",
            str(mod_dir),
            "--accept-unimplemented-hacks",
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


def cells_on(grid):
    """How many of a layer's cells are not zero."""
    return sum(1 for row in grid for value in row if value > 0)


def set_cells(values):
    """The grid cells, as (row, column), the units of an x, z unit set stand in."""
    cells = set()
    for row in range(SET_LIMIT):
        x = values[row]
        z = values[SET_LIMIT + row]
        if x == 0 and z == 0:
            continue
        cells.add((min(GRID - 1, z * GRID // 65536), min(GRID - 1, x * GRID // 65536)))
    return cells


def check_view(by_seat, mapping, output):
    """The view is each player's own under the recording's rules: checked at EARLY_TICK and at the end."""
    early = {seat: samples[EARLY_TICK // PERIOD - 1] for seat, samples in by_seat.items()}
    for seat, sample in early.items():
        values = sample["features"]["grid"]["values"]
        other = 2 if seat == 1 else 1
        other_own = layer(early[other]["features"]["grid"]["values"], 0)
        other_cells = {(r, c) for r in range(GRID) for c in range(GRID) if other_own[r][c] > 0}
        require(other_cells, output, f"seat {other} has no units at tick {EARLY_TICK}")
        sight = cells_on(layer(values, 2))
        explored = cells_on(layer(values, 3))
        require(
            0 < sight <= EARLY_CELLS,
            output,
            f"seat {seat} at tick {EARLY_TICK} sees {sight} of 64 cells",
        )
        last = cells_on(layer(by_seat[seat][-1]["features"]["grid"]["values"], 3))
        if mapping:
            require(
                0 < explored <= EARLY_CELLS and last > explored,
                output,
                f"seat {seat} explored {explored} cells at tick {EARLY_TICK} and {last} at the end",
            )
        else:
            require(
                explored == GRID * GRID and last == GRID * GRID,
                output,
                f"seat {seat} explored {explored} cells of a mapped terrain",
            )
        enemies = layer(values, 1)
        shown = {(r, c) for r in range(GRID) for c in range(GRID) if enemies[r][c] > 0}
        require(
            not (shown & other_cells),
            output,
            f"seat {seat} at tick {EARLY_TICK} shows enemies at seat {other}'s start: {sorted(shown & other_cells)}",
        )
        held = set_cells(sample["features"]["enemy_set"]["values"])
        require(
            not (held & other_cells),
            output,
            f"seat {seat}'s enemy set at tick {EARLY_TICK} holds seat {other}'s start units",
        )


def record_lines(path):
    """The JSON lines of a record file."""
    return [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]


def building_cells(path, output):
    """The cells under slot 2's finished buildings at SITE_TICK, from its record."""
    samples = [line for line in record_lines(path) if line.get("kind") == "sample"]
    require(
        [(sample.get("seat"), sample.get("tick")) for sample in samples] == [(2, SITE_TICK)],
        output,
        f"the building brain recorded {len(samples)} samples",
    )
    values = [value // 65536 for value in samples[0]["features"]["cells"]["values"]]
    count = values[0]
    require(count > 0 and len(values) == 1 + 2 * count, output, f"the building cells were {values!r}")
    return sorted({(values[1 + 2 * index], values[2 + 2 * index]) for index in range(count)})


def check_sites(path, cells, output):
    """A site out of sight answers as it did before the building; one in sight is refused.

    Returns how many of the buildings were out of sight, and how many of those
    sites were clear.
    """
    samples = [line for line in record_lines(path) if line.get("kind") == "sample"]
    require(
        [(sample.get("seat"), sample.get("tick")) for sample in samples]
        == [(1, EARLY_TICK), (1, SITE_TICK)],
        output,
        f"the site brain recorded {len(samples)} samples",
    )
    early, late = (
        (
            [value // 65536 for value in sample["features"]["clear"]["values"]],
            [value // 65536 for value in sample["features"]["seen"]["values"]],
        )
        for sample in samples
    )
    require(len(early[0]) == len(cells) == len(late[0]), output, "the site answers do not cover the cells")
    hidden = 0
    clear = 0
    for index, cell in enumerate(cells):
        if late[1][index]:
            require(
                late[0][index] == 0,
                output,
                f"slot 1 sees slot 2's building at cell {cell} at tick {SITE_TICK}, and its site is clear",
            )
            continue
        hidden += 1
        require(
            late[0][index] == early[0][index],
            output,
            f"slot 2's building at cell {cell} is out of slot 1's sight at tick {SITE_TICK}, and its "
            f"site says {late[0][index]}, not {early[0][index]} as at tick {EARLY_TICK}",
        )
        clear += late[0][index]
    require(hidden >= SITE_HIDDEN, output, f"only {hidden} of slot 2's buildings were out of sight")
    require(clear > 0, output, "no site out of sight was clear")
    return hidden, clear


def check_whole_record(path, stdout, output):
    """Checks the record of the whole recording. Returns the enemy cells seen."""
    lines = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
    samples = [line for line in lines if line.get("kind") == "sample"]
    results = [line for line in lines if line.get("kind") == "result"]
    require(samples, output, "the whole recording recorded no sample")
    enemy_cells = 0
    for sample in samples:
        values = sample["features"]["grid"]["values"]
        enemies = layer(values, 1)
        sight = layer(values, 2)
        if cells_on(layer(values, 0)) == 0:
            require(cells_on(sight) == 0, output, f"seat {sample['seat']} sees with no unit at tick {sample['tick']}")
        for row in range(GRID):
            for column in range(GRID):
                if enemies[row][column] == 0:
                    continue
                enemy_cells += 1
                require(
                    sight_near(sight, row, column),
                    output,
                    f"seat {sample['seat']} at tick {sample['tick']} shows an enemy out of sight",
                )
    require(enemy_cells > 0, output, "no seat saw an enemy in the whole recording")
    units = player_units(stdout)
    end = max(sample["tick"] for sample in samples)
    require([result.get("seat") for result in results] == [1, 2], output, f"the results were {results!r}")
    for result, outcome in zip(results, ("won", "lost")):
        decided = result.get("decided")
        require(
            list(result)
            == ["kind", "seat", "winner", "tick", "units", "outcome", "reason", "decided", "alliance"]
            and result.get("outcome") == outcome
            and result.get("winner") is (outcome == "won")
            and result.get("reason") == "replay"
            and result.get("alliance") == [1]
            and isinstance(decided, int)
            and 0 < decided <= result.get("tick")
            and result.get("tick") >= end
            and result.get("units") == units.get(result["seat"]),
            output,
            f"a whole recording's result was {result!r}; the playback printed {units!r}",
        )
    return enemy_cells


def check_record(path, stdout, output, names):
    """Checks one record file. Returns the own grids and the enemy cells seen."""
    text = path.read_text(encoding="utf-8")
    for name in names:
        require(name not in text, output, "the record names a recorded player")
    lines = [json.loads(line) for line in text.splitlines()]
    require(lines and lines[0].get("kind") == "header", output, "the record has no header")
    header = lines[0]
    require(header.get("format") == 1, output, f"the header was {header!r}")
    visibility = header.get("visibility")
    require(
        isinstance(visibility, dict)
        and list(visibility) == ["mapping", "line_of_sight", "altitude_sight"]
        and all(isinstance(value, bool) for value in visibility.values())
        and visibility["line_of_sight"] is True,
        output,
        f"the header's visibility was {visibility!r}",
    )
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
    by_seat = {}
    for seat in (1, 2):
        mine = [sample for sample in samples if sample.get("seat") == seat]
        require(
            [sample.get("tick") for sample in mine] == expected_ticks,
            output,
            f"seat {seat} sampled {len(mine)} ticks, not 30 to {TICKS}",
        )
        by_seat[seat] = mine
        own[seat] = []
        for sample in mine:
            require(sample.get("decision") == EXPECTED_DECISION, output, f"seat {seat} decided {sample!r}")
            grid = sample["features"]["grid"]
            require(grid["shape"] == [len(LAYERS), GRID, GRID], output, f"the grid shape was {grid['shape']!r}")
            values = grid["values"]
            require(len(values) == len(LAYERS) * GRID * GRID, output, "a grid has the wrong size")
            enemy_set = sample["features"]["enemy_set"]
            require(
                enemy_set["shape"] == [2, SET_LIMIT, 1] and len(enemy_set["values"]) == 2 * SET_LIMIT,
                output,
                f"the enemy set's shape was {enemy_set['shape']!r}",
            )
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
    check_view(by_seat, visibility["mapping"], output)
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
    parser.add_argument("--fixed-recording", action="append", default=[])
    parser.add_argument("--fixed-mod-dir", default="")
    parser.add_argument("--fixed-maps", action="append", default=[])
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

        opening = work / "opening" / BRAIN
        plant(opening, OPENING_SCRIPT)
        opening_status, opening_plain_stdout, opening_plain_out = play(
            native, game_dir, recording, work, "opening-plain", [], OPENING_TICKS
        )
        opening_plain = demo_lines(opening_plain_stdout)
        require(
            any(line.startswith("demo summary:") for line in opening_plain),
            opening_plain_out,
            "no demo summary for the opening play",
        )
        opening_record = work / "opening.jsonl"
        seated_opening, opening_stdout, opening_out = play(
            native,
            game_dir,
            recording,
            work,
            "opening",
            ["--replay-brain", str(opening), "--brain-record", str(opening_record)],
            OPENING_TICKS,
        )
        require(
            seated_opening == opening_status,
            opening_out,
            f"the opening play exited {seated_opening}",
        )
        require(demo_lines(opening_stdout) == opening_plain, opening_out, "the opening play's demo lines differ")
        check_opening(opening_record, opening_out)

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

        stopping = work / "stopping" / BRAIN
        plant(stopping, STOPPING_SCRIPT)
        record = work / "stopping.jsonl"
        stopped_status, stdout, output = play(
            native,
            game_dir,
            recording,
            work,
            "stopping",
            ["--replay-brain", str(stopping), "--brain-record", str(record)],
        )
        require(stopped_status == status, output, f"the stopping play exited {stopped_status}")
        require(demo_lines(stdout) == plain, output, "the stopping play's demo lines differ")
        check_removed(record, stdout, output)

        builder = work / "buildings" / BRAIN
        plant(builder, BUILDINGS_SCRIPT)
        record = work / "buildings.jsonl"
        site_plain_status, site_plain_stdout, site_plain_out = play(
            native, game_dir, recording, work, "site-plain", [], SITE_TICK
        )
        site_plain = demo_lines(site_plain_stdout)
        require(any(line.startswith("demo summary:") for line in site_plain), site_plain_out, "no demo summary")
        built_status, stdout, output = play(
            native,
            game_dir,
            recording,
            work,
            "buildings",
            ["--replay-brain", str(builder), "--replay-brain-seats", "2", "--brain-record", str(record)],
            SITE_TICK,
        )
        require(built_status == site_plain_status, output, f"the building play exited {built_status}")
        require(demo_lines(stdout) == site_plain, output, "the building play's demo lines differ")
        cells = building_cells(record, output)
        asker = work / "sites" / BRAIN
        pairs = ", ".join(f"{x}, {z}" for x, z in cells)
        plant(asker, SITES_SCRIPT % (pairs, EARLY_TICK, SITE_TICK, SITE_TYPE))
        record = work / "sites.jsonl"
        sites_status, stdout, output = play(
            native,
            game_dir,
            recording,
            work,
            "sites",
            ["--replay-brain", str(asker), "--replay-brain-seats", "1", "--brain-record", str(record)],
            SITE_TICK,
        )
        require(sites_status == site_plain_status, output, f"the site play exited {sites_status}")
        require(demo_lines(stdout) == site_plain, output, "the site play's demo lines differ")
        hidden, hidden_clear = check_sites(record, cells, output)

        status, whole_stdout, whole_out = play(
            native, game_dir, recording, work, "whole-plain", [], WHOLE_RECORDING
        )
        whole_plain = demo_lines(whole_stdout)
        require(any(line.startswith("demo summary:") for line in whole_plain), whole_out, "no demo summary")
        record = work / "whole.jsonl"
        seated_status, stdout, output = play(
            native,
            game_dir,
            recording,
            work,
            "whole-seated",
            ["--replay-brain", str(folder), "--brain-record", str(record)],
            WHOLE_RECORDING,
        )
        require(seated_status == status, output, f"the whole seated play exited {seated_status}, not {status}")
        require(demo_lines(stdout) == whole_plain, output, "the whole seated play's demo lines differ")
        whole_enemy_cells = check_whole_record(record, stdout, output)

        fixed_names = [Path(name) for name in arguments.fixed_recording if name]
        fixed_present = [name for name in fixed_names if name.is_file()]
        if fixed_present and not arguments.fixed_mod_dir:
            print("replay brain playback check: fixed-start plays skipped: no mod folder")
        elif fixed_present:
            fixed_mod = Path(arguments.fixed_mod_dir)
            fixed_maps = [Path(pack) for pack in arguments.fixed_maps if Path(pack).is_dir()]
            fixed_brain = work / "fixed" / BRAIN
            plant(fixed_brain, FIXED_SCRIPT)
            for index, fixed in enumerate(fixed_present):
                fixed_record = work / f"fixed-{index}.jsonl"
                fixed_status, fixed_stdout, fixed_out = play(
                    native,
                    game_dir,
                    fixed,
                    work,
                    f"fixed-{index}",
                    ["--replay-brain", str(fixed_brain), "--brain-record", str(fixed_record)],
                    2,
                    fixed_mod,
                    fixed_maps,
                )
                require(
                    fixed_status == 0,
                    fixed_out,
                    f"the fixed-start play of {fixed.name} exited {fixed_status}",
                )
                require(
                    "stood on a different start" not in fixed_out,
                    fixed_out,
                    f"a published start disagreed with a commander in {fixed.name}",
                )
                check_fixed(fixed_record, fixed_out)

    print(
        f"replay brain playback check: ok: {TICKS} ticks, 100 samples a seat, folder and "
        f"package alike, {enemy_cells} enemy cells in sight; at tick {SITE_TICK} {hidden} of "
        f"slot 2's {len(cells)} buildings out of slot 1's sight, {hidden_clear} of their sites "
        f"clear as at tick {EARLY_TICK}; the whole recording {whole_enemy_cells} enemy cells "
        f"in sight, slot 1 won and slot 2 lost"
    )


if __name__ == "__main__":
    try:
        main()
    except ScriptFailure as failure:
        print(f"replay brain playback check failed: {failure}")
        raise SystemExit(1) from None
