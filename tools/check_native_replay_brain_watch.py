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
version and another script), or no brain at all. Every walk lists the replay,
watches it, watches from the middle and plays to its end with no error.
Playback mirrors every recorded player and seats no brain, so the brain on
this computer never decides whether a replay plays.

Every run passes --skip-intro and --mute, with its own preferences file and
content updates off, so no run reaches a server. The script exits 77 when no
game data is installed.
"""

import argparse
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import tempfile
import native_offline

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through; empty runs the executable directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))

TICKS = "600"
RUN_TIMEOUT_SECONDS = 300
BRAIN_ID = "replay-scout"
REPLAY_FOLDER = "default"

PLAYS = f"brains: player 1 plays {BRAIN_ID} 1.2 at firm"
RECORDED = "skirmish: recorded the game to"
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


class ScriptFailure(Exception):
    """A run that did not do what the check asked."""


def quote_preference(text):
    """One preferences token, quoted as the file stores it."""
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def write_preferences(path, seat):
    """A preferences file with content updates off, in English, past the first run.

    seat is true for the recording runs, which remember replay-scout on place 1.
    """
    lines = [
        native_offline.preferences_text().rstrip("\n"),
        quote_preference("open-annihilation.language") + " " + quote_preference("en"),
        quote_preference("open-annihilation.first-run") + " " + quote_preference("done"),
        quote_preference("Total Annihilation|SkirmishDifficulty") + " " + quote_preference("2"),
    ]
    if seat:
        seats = '{"seats":[{"brain":"' + BRAIN_ID + '","level":"firm","place":1}]}'
        lines.append(
            quote_preference("open-annihilation.brains.skirmish") + " " + quote_preference(seats)
        )
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def plant(user, manifest, script):
    """Writes the brain into a player's Brains folder."""
    folder = user / "Brains" / BRAIN_ID
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "oabrain.yaml").write_text(manifest, encoding="utf-8")
    (folder / "brain.lua").write_text(script, encoding="utf-8")


def launch(native, game_dir, work, user, preferences, extra):
    """Runs the game once. Returns the status and the combined output."""
    environment = dict(
        os.environ,
        SDL_VIDEO_DRIVER="dummy",
        SDL_AUDIO_DRIVER="dummy",
        SDL_RENDER_DRIVER="software",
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
        *extra,
    ]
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
    return result.returncode, result.stdout + result.stderr


def require(condition, output, message):
    """Stops the check when a run did not do what it should."""
    if condition:
        return
    print(output, end="" if output.endswith("\n") or output == "" else "\n")
    raise ScriptFailure(message)


def record(native, game_dir, work, player, name):
    """Plays the brain's skirmish and records it as name. Returns the recording."""
    preferences = work / f"record-{name}.conf"
    write_preferences(preferences, True)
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
    require(PLAYS in output, output, f"recording {name} did not seat {BRAIN_ID} at firm")
    require(RECORDED in output and recording.is_file(), output, f"{name} was not recorded")
    print(f"replay brain watch: recorded {name} with {BRAIN_ID} on place 1")
    return recording


def watch(native, game_dir, work, recording, brain):
    """Walks one recording through the Library with the brain the same, changed or gone."""
    walk = work / f"watch-{recording.name}-{brain}"
    user = walk / "user"
    folder = user / "Recordings" / REPLAY_FOLDER
    folder.mkdir(parents=True)
    # The recording and the note the game wrote beside it.
    for written in recording.parent.glob(recording.name + "*"):
        shutil.copyfile(written, folder / written.name)
    if brain == "same":
        plant(user, MANIFEST, SCRIPT)
    elif brain == "changed":
        plant(user, CHANGED_MANIFEST, CHANGED_SCRIPT)
    preferences = walk / "watch.conf"
    write_preferences(preferences, False)
    status, output = launch(
        native,
        game_dir,
        walk,
        user,
        preferences,
        ["--check-library-replay", f"{REPLAY_FOLDER}/{recording.name}"],
    )
    what = f"{recording.name} with the brain {brain}"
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--scratch-root", type=Path, required=True)
    args = parser.parse_args()
    game_dir = args.game_dir.resolve()
    if not game_dir.is_dir():
        print("replay brain watch: skipped, no installed game")
        return 77
    native = args.native.resolve()
    scratch_root = args.scratch_root.resolve()
    scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="native-replay-brain-watch-", dir=scratch_root) as made:
        work = Path(made)
        player = work / "player"
        plant(player, MANIFEST, SCRIPT)
        replay = record(native, game_dir, work, player, "scout.oademo")
        tad = record(native, game_dir, work, player, "scout.tad")
        for brain in ("same", "changed", "gone"):
            watch(native, game_dir, work, replay, brain)
        watch(native, game_dir, work, tad, "gone")
    print("replay brain watch: every replay played whatever the brain on this computer")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except ScriptFailure as failure:
        print(f"replay brain watch: {failure}")
        raise SystemExit(1)
