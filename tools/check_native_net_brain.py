#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A loopback host seats Steady Commander before the match's first tick.

The script writes Brains/steady-commander into a scratch user folder, and a
scratch preferences file whose multiplayer key names that brain at firm for
the first computer this machine seats. A seated brain's turn replaces the
built-in order tick, so this brain places four frames late in the build
window and then stops. The engine's computer player takes the strike the
loopback check still requires. It runs one headless loopback of 600 ticks
with a computer player, and requires the host's "plays steady-commander 1.2
at firm" line once and the loopback's own pass line. It then records that
loopback and plays the recording back: playback names the brain and seats
none, and the note beside the recording lists it. The script exits 77 when
no game data is installed.
"""

from pathlib import Path
import re
import tempfile

import native_check
from native_check import run_game, show
from native_offline import Failure, preferences_text


RUN_TIMEOUT_SECONDS = 900
PLAYS = "plays steady-commander 1.2 at firm"
BUILT = "net loopback check: the computer player built"

STEADY_MANIFEST = """oabrain: 1
id: steady-commander
name: "Steady Commander"
version: "1.2"
author:
  name: "Ridge Testers"
description: "Holds the line."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: firm
    name: "Firm"
    difficulty: hard
"""

# A seated brain's play hook replaces the order tick, including a script
# with no hooks, so the engine's computer player never builds and never
# strikes. A fresh order replaces the yard under way, and an unattended
# frame decays once it has waited, so this brain places four frames beside
# its commander late in the build window, while each frame is still live,
# and then stops. The engine's computer player takes the strike.
BRAIN_SCRIPT = """local hooks = {}
local issued = 0
local watch = 0
local walking = false
local used = {}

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
    """Writes Steady Commander: a manifest and a brain that builds, then stops."""
    folder = user / "Brains" / "steady-commander"
    folder.mkdir(parents=True)
    (folder / "oabrain.yaml").write_text(STEADY_MANIFEST, encoding="utf-8")
    (folder / "brain.lua").write_text(BRAIN_SCRIPT, encoding="utf-8")


def write_preferences(path):
    """A preferences file that remembers Steady Commander at firm, place 0."""
    seats = '{"seats":[{"brain":"steady-commander","level":"firm","place":0}]}'
    path.write_text(
        preferences_text(("open-annihilation.first-run", "done"), ("open-annihilation.brains.multiplayer", seats)),
        encoding="utf-8")


def lines_with(output, phrase):
    """The log lines that hold a phrase."""
    return [line for line in output.splitlines() if phrase in line]


def player_of(output):
    """The player the host's plays line names, or None."""
    found = re.search(r"player (\d+) plays steady-commander 1\.2 at firm", output)
    if found is None:
        return None
    return found.group(1)


def note_lists_brain(path, player):
    """True when the note beside path names that player at firm."""
    note = Path(str(path) + ".oa-content")
    if not note.is_file():
        return False
    lines = note.read_text(encoding="utf-8", errors="replace").splitlines()
    try:
        at = lines.index(f"brain: {player} steady-commander")
    except ValueError:
        return False
    following = lines[at + 1:at + 3]
    return following == ["brain-version: 1.2", "brain-level: Firm"]


def record_and_play(native, game_dir, work, user, preferences):
    """Records the loopback and plays it back. Raises Failure when one differs."""
    recorded = work / "brain.tad"
    common = [
        "--headless-check",
        "--user-folder",
        str(user),
        "--preferences-file",
        str(preferences),
    ]
    status, output = run_game(
        native, game_dir, work, *common,
        "--net-loopback-check",
        "600",
        "--net-loopback-computer",
        "--net-record",
        str(recorded),
        timeout=RUN_TIMEOUT_SECONDS,
    )
    player = player_of(output)
    played = lines_with(output, PLAYS)
    if len(played) != 1 or player is None:
        show(output)
        raise Failure(
            f"the recorded host played Steady Commander {len(played)} times, not once"
        )
    if BUILT not in output or status != 0:
        show(output)
        raise Failure(f"the recorded loopback exited with {status}")
    if not note_lists_brain(recorded, player):
        show(output)
        raise Failure(f"the note beside {recorded.name} does not list player {player}")
    play_status, play_output = run_game(
        native, game_dir, work, *common,
        "--play-demo",
        str(recorded),
        "--demo-unit-table",
        "strict",
        "--match-ticks",
        "300",
        timeout=RUN_TIMEOUT_SECONDS,
    )
    demo_line = f"demo brains: player {player} played steady-commander 1.2 at firm"
    demo_lines = [line for line in play_output.splitlines() if line == demo_line]
    if len(demo_lines) != 1 or "plays steady-commander" in play_output or play_status != 0:
        show(play_output)
        raise Failure(
            f"playback of player {player} exited with {play_status}, "
            f"with {len(demo_lines)} demo brain lines"
        )
    print(f"net brain: recorded {recorded.name} naming player {player}")
    print(f"net brain: playback logs the brain for player {player} and seats none")


def main():
    args = native_check.arguments(__doc__)
    game_dir = args.game_dir
    if not game_dir.is_dir():
        print("net brain: skipped, no installed game")
        return 77
    native = args.native
    scratch_root = args.scratch_root
    with tempfile.TemporaryDirectory(prefix="native-net-brain-", dir=scratch_root) as temporary:
        work = Path(temporary)
        user = work / "user"
        write_brain(user)
        preferences = work / "preferences.conf"
        write_preferences(preferences)
        status, output = run_game(
            native, game_dir, work, "--headless-check", "--net-loopback-check", 600,
            "--net-loopback-computer", "--user-folder", user, "--preferences-file", preferences,
            timeout=RUN_TIMEOUT_SECONDS)
        played = lines_with(output, PLAYS)
        try:
            if len(played) != 1:
                raise Failure(f"the host played Steady Commander {len(played)} times, not once")
            if BUILT not in output:
                raise Failure("the loopback did not report that the computer player built")
            if status != 0:
                raise Failure(f"open-annihilation exited with {status}")
            record_and_play(native, game_dir, work, user, preferences)
        except Failure as failure:
            show(output)
            print(f"net brain: {failure}", flush=True)
            return 1
    print("net brain: the host plays steady-commander 1.2 at firm, and the computer player built")
    return 0


if __name__ == "__main__":
    native_check.run(main, "net brain")
