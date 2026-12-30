#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Both machines of a loopback match give their brains the same starts.

The script writes Brains/start-reader into a scratch user folder, and a
scratch preferences file that makes it the default brain, so every computer
seat on both machines takes it. Start Reader prints `game.starts` and every
player's start from `me:players()` on its first turn, by name in name order,
then builds as Steady Commander does in native-net-loopback-brain and stops,
so the engine's computer player takes the strike the loopback check requires.

It runs one headless loopback of 600 ticks with fixed starts, in which the
host and the joiner each seat one computer player. Each machine seats the
players in slots of its own, so the joiner's slots do not follow the host's,
and the host deals the fixed starts in its own slot order. The host sends
each machine only its own players' starts, so each machine works out the
other's from the host's slot table. The script reads the two
seat logs and requires one line in each, both saying `fixed` and naming the
same start for every player: 1 to 4, each once. The script exits 77 when no
game data is installed.
"""

from pathlib import Path
import re
import tempfile

import native_check
from native_check import run_game, show
from native_offline import Failure, preferences_text


RUN_TIMEOUT_SECONDS = 900
PLAYS = "plays start-reader 1.0"
BUILT = "net loopback check: the computer player built"
STARTS = re.compile(r"^tick \d+: starts (\w+): (.*)$", re.M)
ROW = re.compile(r"^(.+)=(\d+|none)$")

READER_MANIFEST = """oabrain: 1
id: start-reader
name: "Start Reader"
version: "1.0"
author:
  name: "Ridge Testers"
description: "Says where every player starts."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: firm
    name: "Firm"
    difficulty: hard
"""

# The building half is Steady Commander's from native-net-loopback-brain:
# four frames late in the build window, then a stop, so the engine's
# computer player builds on and takes the strike.
READER_SCRIPT = """local hooks = {}
local issued = 0
local watch = 0
local walking = false
local used = {}
local said = false

local function start_of(row)
  if row.start == nil then
    return "none"
  end
  return tostring(row.start)
end

-- Each machine numbers the players by its own slots, so the rows go by
-- name, in name order.
local function say_starts()
  local rows = me:players()
  local parts = {}
  for i = 1, #rows do
    parts[#parts + 1] = tostring(rows[i].name) .. "=" .. start_of(rows[i])
  end
  table.sort(parts)
  print("starts " .. tostring(game.starts) .. ": " .. table.concat(parts, ", "))
end

local function commander_of(units)
  for i = 1, #units do
    local kind = units[i].type
    if kind and kind.builder and kind.canmove and kind.candgun then
      return units[i]
    end
  end
  return nil
end

local function yards_of(commander)
  local list = game.build_list(commander.type)
  local yards = {}
  for i = 1, #list do
    local kind = list[i]
    if kind and not kind.canmove and not kind.builder and kind.buildtime then
      yards[#yards + 1] = kind
    end
  end
  table.sort(yards, function(a, b)
    return a.buildtime < b.buildtime
  end)
  return yards
end

function hooks.onTick(tick)
  if not said then
    said = true
    say_starts()
  end
  if tick >= 700 then
    error("the base is up")
  end
  if tick < 350 or (issued >= 4 and not walking) then
    return
  end
  local units = me:units()
  if walking then
    if #units > watch then
      walking = false
    else
      return
    end
  end
  if issued >= 4 then
    return
  end
  local commander = commander_of(units)
  if commander == nil then
    return
  end
  local yards = yards_of(commander)
  local spot = {x = commander.x, z = commander.z}
  for y = 1, #yards do
    local yard = yards[y]
    local cell_x, cell_z, x, z = brain.place(yard, spot, 200, 0)
    local key = cell_x ~= nil and (tostring(cell_x) .. ":" .. tostring(cell_z)) or nil
    if key ~= nil and not used[key] and brain.site(yard, cell_x, cell_z, 0, "yard")
        and commander:build(yard, {x = x, z = z}, 0, false) then
      used[key] = true
      issued = issued + 1
      watch = #units
      walking = true
      return
    end
  end
end

return hooks
"""


def write_brain(user):
    """Writes Start Reader: a manifest and its script."""
    folder = user / "Brains" / "start-reader"
    folder.mkdir(parents=True)
    (folder / "oabrain.yaml").write_text(READER_MANIFEST, encoding="utf-8")
    (folder / "brain.lua").write_text(READER_SCRIPT, encoding="utf-8")


def write_preferences(path):
    """A preferences file whose default brain is Start Reader."""
    path.write_text(
        preferences_text(("open-annihilation.first-run", "done"), ("open-annihilation.brain.default", "start-reader")),
        encoding="utf-8")


def start_lines(data):
    """Each seat log's starts lines, by log name."""
    lines = {}
    for path in sorted((data / "logs" / "brains").glob("seat-*.log")):
        text = path.read_text(encoding="utf-8", errors="replace")
        if not text.startswith("Start Reader 1.0 (start-reader)"):
            continue
        lines[path.name] = STARTS.findall(text)
    return lines


def rows_of(text):
    """The name=start pairs of one starts line, as a dict."""
    rows = {}
    for part in text.split(", "):
        found = ROW.match(part)
        if found is None:
            raise Failure(f"the starts line holds {part!r}")
        rows[found.group(1)] = found.group(2)
    return rows


def require_same_starts(lines):
    """Both seats wrote one fixed line, and they name the same starts."""
    if len(lines) != 2:
        raise Failure(f"{len(lines)} seat logs of Start Reader, not two")
    seen = []
    for name, found in lines.items():
        if len(found) != 1:
            raise Failure(f"{name} holds {len(found)} starts lines, not one")
        rule, text = found[0]
        if rule != "fixed":
            raise Failure(f"{name} says the starts are {rule}, not fixed")
        seen.append((name, text))
    (first_name, first), (second_name, second) = seen
    if first != second:
        raise Failure(
            f"the machines give different starts: {first_name} {first!r}, "
            f"{second_name} {second!r}"
        )
    rows = rows_of(first)
    starts = sorted(rows.values())
    if len(rows) != 4 or starts != ["1", "2", "3", "4"]:
        raise Failure(f"the starts {first!r} are not 1 to 4, one for each player")
    return first


def main():
    args = native_check.arguments(__doc__)
    game_dir = args.game_dir
    if not game_dir.is_dir():
        print("net brain starts: skipped, no installed game")
        return 77
    native = args.native
    scratch_root = args.scratch_root
    with tempfile.TemporaryDirectory(prefix="native-net-brain-starts-", dir=scratch_root) as temporary:
        work = Path(temporary)
        user = work / "user"
        write_brain(user)
        preferences = work / "preferences.conf"
        write_preferences(preferences)
        data = work / "data"
        status, output = run_game(
            native, game_dir, work, "--headless-check", "--net-loopback-check", 600,
            "--net-loopback-each-ai", "--net-loopback-fixed-starts", "--user-folder", user,
            "--data-dir", data, "--preferences-file", preferences, timeout=RUN_TIMEOUT_SECONDS)
        try:
            played = [line for line in output.splitlines() if PLAYS in line]
            if len(played) != 2:
                raise Failure(f"{len(played)} seats played Start Reader, not two")
            if BUILT not in output:
                raise Failure("the loopback did not report that the computer player built")
            if status != 0:
                raise Failure(f"open-annihilation exited with {status}")
            starts = require_same_starts(start_lines(data))
        except Failure as failure:
            show(output)
            for name, found in start_lines(data).items():
                print(f"net brain starts: {name}: {found}")
            print(f"net brain starts: {failure}", flush=True)
            return 1
    print(f"net brain starts: both machines' brains read the fixed starts {starts}")
    return 0


if __name__ == "__main__":
    native_check.run(main, "net brain starts")
