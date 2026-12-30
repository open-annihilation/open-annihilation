#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A replay a Lua brain played in is watched whether that brain is the same, changed or gone.

A headless skirmish of 600 ticks seats the made-up brain replay-scout on place
1, from the remembered seats, as a player's skirmish does, and is recorded as a
.oademo, then played again and recorded as a .tad. The brain moves its first
unit every 150 ticks, and says a line and prints one every 300 ticks.

Each recording is then walked through the Library (--check-library-replay) by a
player whose Brains folder holds that brain as it was, a changed copy (another
version and another script), or no brain at all, and by one who still has the
brain remembered on place 1, as the player who recorded it does. Every walk
lists the replay, watches it, watches from the middle and plays to its end with
no error. Playback mirrors every recorded player and seats no brain, so the
brain on this computer never decides whether a replay plays.

A skirmish of ten players, the brain on every computer seat, is recorded too.
3.1c refused such a recording, since its watcher needs a slot of its own;
here the viewer takes none, and Watch plays it to its end. A Brain Lab match
of ten seats, the brain on every other one, is recorded and played back
without the brain, and each player's units, kills, losses, metal and energy
at its last tick are the ones the match itself ended with.

Every run passes --skip-intro and --mute, with its own preferences file and
content updates off, so no run reaches a server. The script exits 77 when no
game data is installed.
"""

from pathlib import Path
import re
import shutil
import tempfile

import native_check
from native_check import require
import native_offline


TICKS = "600"
RUN_TIMEOUT_SECONDS = 300
BRAIN_ID = "replay-scout"
REPLAY_FOLDER = "default"

RECORDED = "skirmish: recorded the game to"
TEN_PLAYER_MAP = "Ashap Plateau"
LAB_SEAT = re.compile(
    r"^brain lab: seat (\d+) units (\d+) built \d+ lost (\d+) kills (\d+) "
    r"metal (\d+) energy (\d+) ",
    re.MULTILINE,
)
DEMO_PLAYER = re.compile(
    r"^demo player: slot (\d+) units (\d+) kills (\d+) losses (\d+) "
    r"metal ([\d.]+) energy ([\d.]+)$",
    re.MULTILINE,
)
CLEAN_SUMMARY = re.compile(
    r"^demo summary: records applied \d+ refused 0, created \d+ refused 0 .*record errors 0, "
    r"tick errors 0,",
    re.MULTILINE,
)
WATCHED = re.compile(r"^library replay: Watch played ticks 0 to \d+$", re.MULTILINE)
PLAYED = re.compile(
    r"^library replay: played to tick (\d+), finished yes, errors 0, clean yes$", re.MULTILINE
)

MANIFEST = """oabrain: 1
id: replay-scout
name: "Replay Scout"
version: "1.2"
author:
  name: "Ridge Testers"
description: "Scouts, and says so."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: firm
    name: "Firm"
    difficulty: hard
"""

SCRIPT = """local hooks = {}
function hooks.onTick(tick)
  if tick % 150 == 0 then
    local unit = me:units()[1]
    if unit ~= nil and unit.x ~= nil then
      unit:move({x = unit.x + brain.random(401) - 201, z = unit.z + brain.random(401) - 201})
    end
  end
  if tick % 300 == 0 then
    print("scouting at " .. tick)
    brain.say("scouting at " .. tick)
  end
end
return hooks
"""

# The same brain, as its author changed it after the game was recorded.
CHANGED_MANIFEST = MANIFEST.replace('version: "1.2"', 'version: "1.3"')
CHANGED_SCRIPT = """local hooks = {}
function hooks.onTick(tick)
  if tick % 90 == 0 then
    print("a later scout at " .. tick)
  end
end
return hooks
"""


def write_preferences(path, places, players=0):
    """A preferences file with content updates off, in English, past the first run.

    places are the computer seats that remember replay-scout. players, when
    not 0, is the skirmish's size on TEN_PLAYER_MAP, the player on place 0 and
    computers on the rest.
    """
    rows = [
        ("open-annihilation.language", "en"),
        ("open-annihilation.first-run", "done"),
        ("Total Annihilation|SkirmishDifficulty", "2"),
    ]
    if players:
        rows.append(("Total Annihilation|NumSkirmishPlayers", str(players)))
        rows.append(("Total Annihilation|SkirmishMap", TEN_PLAYER_MAP))
        for place in range(players):
            slot = f"Total Annihilation\\Skirmish|Player{place}"
            rows.append((slot + "Controller", "1" if place == 0 else "2"))
            rows.append((slot + "Side", str(place % 2)))
    if places:
        seats = ",".join(
            '{"brain":"' + BRAIN_ID + '","level":"firm","place":' + str(place) + "}"
            for place in places
        )
        rows.append(("open-annihilation.brains.skirmish", '{"seats":[' + seats + "]}"))
    path.write_text(native_offline.preferences_text(*rows), encoding="utf-8")


def plant(user, manifest, script):
    """Writes the brain into a player's Brains folder."""
    folder = user / "Brains" / BRAIN_ID
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "oabrain.yaml").write_text(manifest, encoding="utf-8")
    (folder / "brain.lua").write_text(script, encoding="utf-8")


def launch(native, game_dir, work, user, preferences, extra):
    """Runs the game once in the folder of its preferences. Returns the status and the output."""
    return native_check.launch(native, game_dir, work, preferences.stem, *extra, user_folder=user,
                               timeout=RUN_TIMEOUT_SECONDS)


def record(native, game_dir, work, player, name, places=(1,), players=0):
    """Plays the brain's skirmish and records it as name. Returns the recording."""
    preferences = work / f"record-{name}.conf"
    write_preferences(preferences, places, players)
    recording = work / name
    status, output = launch(
        native,
        game_dir,
        work,
        player,
        preferences,
        ["--headless-check", "--match-ticks", TICKS, "--record-game", str(recording)],
    )
    require(status == 0, output, f"recording {name} exited with {status}")
    for place in places:
        seated = f"brains: player {place} plays {BRAIN_ID} 1.2 at firm"
        require(seated in output, output, f"recording {name} did not seat {BRAIN_ID} on {place}")
    require(RECORDED in output and recording.is_file(), output, f"{name} was not recorded")
    seats = "place 1" if len(places) == 1 else f"{len(places)} places"
    print(f"replay brain watch: recorded {name} with {BRAIN_ID} on {seats}")
    return recording


def walk_library(native, game_dir, work, recording, brain):
    """Runs one Library walk of a recording. Returns the status, the output and its name."""
    walk = work / f"watch-{recording.name}-{brain}"
    user = walk / "user"
    folder = user / "Recordings" / REPLAY_FOLDER
    folder.mkdir(parents=True)
    # The recording and the note the game wrote beside it.
    for written in recording.parent.glob(recording.name + "*"):
        shutil.copyfile(written, folder / written.name)
    if brain in ("same", "seated"):
        plant(user, MANIFEST, SCRIPT)
    elif brain == "changed":
        plant(user, CHANGED_MANIFEST, CHANGED_SCRIPT)
    preferences = walk / "watch.conf"
    write_preferences(preferences, (1,) if brain == "seated" else ())
    status, output = launch(
        native,
        game_dir,
        walk,
        user,
        preferences,
        ["--check-library-replay", f"{REPLAY_FOLDER}/{recording.name}"],
    )
    return status, output, f"{recording.name} with the brain {brain}"


def watch(native, game_dir, work, recording, brain):
    """Walks one recording through the Library with the brain the same, changed, gone or seated."""
    status, output, what = walk_library(native, game_dir, work, recording, brain)
    require("cannot watch" not in output, output, f"the Library refused {what}")
    require(status == 0, output, f"the Library walk of {what} exited with {status}")
    require(WATCHED.search(output) is not None, output, f"Watch did not play {what}")
    played = PLAYED.search(output)
    require(
        played is not None and int(played.group(1)) >= int(TICKS),
        output,
        f"{what} did not play to its end with no error",
    )
    require("library replay: done" in output, output, f"the Library walk of {what} did not finish")
    print(f"replay brain watch: watched {what} to tick {played.group(1)}")


def lab_setup(path):
    """A Brain Lab setup of ten seats on TEN_PLAYER_MAP: the brain on every other seat."""
    lines = ["brain-lab: 1", f"map: {TEN_PLAYER_MAP}", "seats:"]
    for seat in range(10):
        brain = BRAIN_ID if seat % 2 == 0 else "builtin"
        lines += [
            f"  - brain: {brain}",
            f"    level: {'firm' if brain == BRAIN_ID else 'hard'}",
            f"    side: {seat % 2}",
        ]
    lines.append("seed: 4242")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def lab_plays_as_recorded(native, game_dir, work, player):
    """Records a ten-seat Brain Lab match and plays it back without the brain.

    Each player's units, kills, losses, metal and energy at the last tick of
    the playback must be the ones the match ended with (Brain Lab cuts an
    amount toward zero). Returns the recording.
    """
    setup = work / "lab.yaml"
    lab_setup(setup)
    preferences = work / "record-lab.conf"
    write_preferences(preferences, ())
    recording = work / "lab.oademo"
    status, output = launch(
        native,
        game_dir,
        work,
        player,
        preferences,
        [
            "--headless-check",
            "--match-ticks",
            TICKS,
            "--record-game",
            str(recording),
            "--brain-lab",
            str(setup),
        ],
    )
    require(status == 0, output, f"the Brain Lab match exited with {status}")
    require(
        RECORDED in output and recording.is_file(), output, "the Brain Lab match was not recorded"
    )
    seats = {int(found[0]): found[1:] for found in LAB_SEAT.findall(output)}
    require(
        sorted(seats) == list(range(1, 11)), output, "the Brain Lab match did not report ten seats"
    )
    print(f"replay brain watch: recorded a Brain Lab match of ten seats with {BRAIN_ID} on five")

    viewer = work / "lab-viewer"
    viewer.mkdir()
    viewer_preferences = work / "watch-lab.conf"
    write_preferences(viewer_preferences, ())
    status, output = launch(
        native,
        game_dir,
        work,
        viewer,
        viewer_preferences,
        ["--headless-check", "--play-demo", str(recording), "--match-ticks", TICKS],
    )
    require(status == 0, output, f"playing the Brain Lab match back exited with {status}")
    require(
        CLEAN_SUMMARY.search(output) is not None, output, "the Brain Lab match played back unclean"
    )
    played = {int(found[0]): found[1:] for found in DEMO_PLAYER.findall(output)}
    for seat, (units, lost, kills, metal, energy) in seats.items():
        shown = played.get(seat - 1)
        require(shown is not None, output, f"playback did not report seat {seat}")
        units_now, kills_now, losses_now, metal_now, energy_now = shown
        same = (
            units_now == units
            and kills_now == kills
            and losses_now == lost
            and int(float(metal_now)) == int(metal)
            and int(float(energy_now)) == int(energy)
        )
        require(
            same,
            output,
            f"seat {seat} ended the match with units {units} kills {kills} losses {lost} "
            f"metal {metal} energy {energy}, and the playback with units {units_now} "
            f"kills {kills_now} losses {losses_now} metal {metal_now} energy {energy_now}",
        )
    print("replay brain watch: the Brain Lab match played back to the totals it ended with")
    return recording


def main():
    args = native_check.arguments(__doc__)
    game_dir = args.game_dir
    if not game_dir.is_dir():
        print("replay brain watch: skipped, no installed game")
        return 77
    native = args.native
    scratch_root = args.scratch_root
    with tempfile.TemporaryDirectory(prefix="native-replay-brain-watch-", dir=scratch_root) as made:
        work = Path(made)
        player = work / "player"
        plant(player, MANIFEST, SCRIPT)
        replay = record(native, game_dir, work, player, "scout.oademo")
        tad = record(native, game_dir, work, player, "scout.tad")
        for brain in ("same", "changed", "gone", "seated"):
            watch(native, game_dir, work, replay, brain)
        watch(native, game_dir, work, tad, "gone")
        ten = record(native, game_dir, work, player, "ten.oademo", range(1, 10), 10)
        watch(native, game_dir, work, ten, "gone")
        lab = lab_plays_as_recorded(native, game_dir, work, player)
        watch(native, game_dir, work, lab, "gone")
    print("replay brain watch: every replay played whatever the brain on this computer")
    print("replay brain watch: the ten-player replays played without a slot for the viewer")
    return 0


if __name__ == "__main__":
    native_check.run(main, "replay brain watch")
