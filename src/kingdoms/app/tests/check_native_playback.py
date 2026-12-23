#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Watch corpus recordings in the battle the game runs.

A relay log plays from --play-demo on its recorded map. Both players' logs of the
same game, in the Recordings folder, become one recording when the first is watched
from the Library, and that recording plays to its end: each player has
the units in mid-game, and the kills and losses at the end, of their own log. The
playback menu holds the battle, Resume goes on from the held tick, and Stop watching
returns to where the battle was started. Escape opens the same menu when the
player's setting says so, and otherwise leaves the recording playing.

With --missing-map it plays a relay log in a game folder that has the recorded map, to
its end, and in one without the archive that holds the map. There the game says which
file it could not find, from --play-demo and from the Library alike.

With --recording FILE TICK DIGEST it plays that recording alone, which must end at that
tick with the units the live game ended with.
"""

from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline

from check_native_lan_captures import linked_game


def click(x, y):
    point = {"kind": "pointer_move", "x": x, "y": y}
    down = {"kind": "button_down", "x": x, "y": y, "button": "left"}
    up = {"kind": "button_up", "x": x, "y": y, "button": "left"}
    return [point, down, up]


def run(command, extra, home, frames=None, script=None):
    env = dict(os.environ, HOME=str(home), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    args = [*command, *extra]
    if frames is not None:
        args += ["--frames", str(frames)]
    if script is not None:
        args += ["--input-events", str(script)]
    return subprocess.run(args, env=env, capture_output=True, text=True, timeout=300, check=False)


def require(text, needles, label):
    missing = [needle for needle in needles if needle not in text]
    if missing:
        sys.exit(label + " missing " + ", ".join(missing) + "\n" + text)


def press_f1():
    return [{"kind": "key_down", "key": "F1", "scancode": 58, "keycode": 1073741882}]


def press_escape():
    return [{"kind": "key_down", "key": "Escape", "scancode": 41, "keycode": 27}]


def steps(path, events):
    """Write one input file from (frame, events) pairs."""
    path.write_text(
        json.dumps({"steps": [{"frame": frame, "events": item} for frame, item in events]}),
        encoding="utf-8",
    )
    return path


def stopped_tick(result, label):
    if result.returncode:
        sys.exit(f"{label} exited {result.returncode}\n{result.stdout}\n{result.stderr}")
    found = re.search(r"^Stopped at tick (\d+)\.$", result.stdout, re.MULTILINE)
    if not found:
        sys.exit(f"{label} did not stop\n{result.stdout}")
    return int(found.group(1))


# The playback menu's Resume and Stop watching, in game space.
RESUME = (454, 212)
STOP = (274, 139)
# Play an Opponent, then Recordings, which opens the Library's replays.
OPEN_RECORDINGS = [(5, click(518, 300)), (8, click(570, 60))]
# The list's Details, then Watch on the card of the newest recording, which is selected.
DETAILS = (458, 383)
WATCH = (116, 383)
WATCH_LISTED = [*OPEN_RECORDINGS, (11, click(*DETAILS)), (14, click(*WATCH))]
# The archive that holds the relay log's map, and what the game says without it.
MAP_ARCHIVE = "maps.hpi"
MISSING_MAP = "Could not find maps/Athri Cay.ota."
# The monarch's placement record in the relay log.
MIDDLE = "8000"  # a tick of the corpus game with both armies in the field
MONARCH = "WATCH slot 126 ARAKING #14 XYZ 382730240,4849664,217055232 "


def units(text):
    """The type of each unit listed at the end of a run, by the name of its player.

    A unit lives and dies by its owner's records alone. Its place and health also
    follow the other player's shots and units, which the owner's log does not hold.
    """
    seats = re.findall(r"^Recorded player (.+): [A-Z]+, colour \d+, slots (\d+)-(\d+)", text, re.M)
    final = re.findall(r"^FINAL slot (\d+) (\S+) ", text, re.M)
    return {
        name: {slot: unit for slot, unit in final if int(first) <= int(slot) <= int(last)}
        for name, first, last in seats
    }


def play(command, profile, home, file):
    """Each player's units in the middle of a recording, and what each came to at its end."""
    watch = ["--headless-check", *profile, "--play-demo", str(file), "--match-ticks"]
    told = re.search(r"The recording ends at tick (\d+)\.", run(command, [*watch, "1000000"], home).stderr)
    if not told:
        sys.exit(f"{file.name} does not tell its last tick")
    with ThreadPoolExecutor() as pool:
        middle, end = pool.map(lambda tick: run(command, [*watch, tick], home), (MIDDLE, told[1]))
    if middle.returncode or end.returncode or f"Recording ended at tick {told[1]}, " not in end.stdout:
        sys.exit(f"{file.name} did not play to its end\n{end.stdout[-4000:]}\n{middle.stderr}{end.stderr}")
    results = re.findall(r"^Recorded player (.+) ended with (.*)\.$", end.stdout, re.M)
    return units(middle.stdout), dict(results)


def check_recording(command, profile, home, file, tick, digest):
    """Plays a recording to its end and compares its final units with the live game's."""
    played = run(command, ["--headless-check", *profile, "--play-demo", file, "--match-ticks", tick], home)
    if played.returncode:
        sys.exit(f"{file} exited {played.returncode}\n{played.stdout[-4000:]}\n{played.stderr}")
    require(
        played.stdout,
        [f"Recording ended at tick {tick}, ", f"Unit digest {digest} of 2 units at tick {tick}."],
        "recording",
    )
    print(f"playback check: the recording ends with the live game's units, {digest}")


def check_import(command, profile, home, logs, recording):
    """Plays each log and the recording made of them, and compares each log's own player."""
    files = {**logs, "joined": recording}
    with ThreadPoolExecutor() as pool:
        played = dict(zip(files, pool.map(lambda file: play(command, profile, home, file), files.values())))
    for name in logs:
        for joined, alone, what in zip(played["joined"], played[name], ("units", "result")):
            if not alone[name] or joined[name] != alone[name]:
                sys.exit(f"{name}'s {what} differ:\n{joined[name]}\n{alone[name]}")


def check_missing_map(command, profile, home, file):
    """Plays a recording with its map in the game folder and without it."""
    whole = linked_game(home / "whole-game")
    lacking = linked_game(home / "lacking-game", without=(MAP_ARCHIVE,))
    play([*command, "--game-dir", str(whole)], profile, home, file)

    command = [*command, "--game-dir", str(lacking)]
    watch = ["--headless-check", *profile, "--play-demo", str(file)]
    for name, extra in (("counted", ["--match-ticks", "10"]), ("watched", ["--frames", "20"])):
        refused = run(command, [*watch, *extra], home)
        if refused.returncode != 1 or MISSING_MAP not in refused.stderr.splitlines():
            sys.exit(f"{name}: exited {refused.returncode}\n{refused.stdout[-4000:]}\n{refused.stderr}")

    listed = home / "lacking-user" / "Recordings" / "default"
    listed.mkdir(parents=True)
    shutil.copyfile(file, listed / "steve.cgr1")
    screen = run(
        command,
        ["--headless-check", "--user-folder", str(home / "lacking-user"), *profile],
        home,
        frames=45,
        script=steps(home / "lacking.json", WATCH_LISTED),
    )
    if screen.returncode or "Recorded battle" in screen.stdout:
        sys.exit(f"the screen exited {screen.returncode}\n{screen.stdout}\n{screen.stderr}")
    require(screen.stdout, [MISSING_MAP], "the Library without the map")
    print("playback check: a recording without its map is refused")


def main(argv):
    args = list(argv)
    if "--" not in args or "--home" not in args:
        sys.exit("pass --home and the game after --")
    home = Path(args[args.index("--home") + 1])
    command = args[args.index("--") + 1 :]
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    profile = ["--preferences-file", str(native_offline.ensure(home / "preferences.conf"))]
    if "--recording" in args:
        at = args.index("--recording")
        check_recording(command, profile, home, *args[at + 1 : at + 4])
        return 0
    corpus = Path(os.environ["OA_KINGDOMS_CORPUS_DIR"])
    relay = corpus / "relay" / "513a65dedcef72" / "513a65dedcef72-steve-out.rec.zst"
    if "--missing-map" in args:
        check_missing_map(command, profile, home, relay)
        return 0
    loaded = [
        "Terrain: Athri Cay,",
        "Loading screen players: steve 100% Player 2 100%",
        "Recorded player steve: ARAMON, colour 0, slots 1-200",
        "Recorded player Player 2: TAROS, colour 1, slots 201-400",
        "Recorded battle at tick 1,",
    ]
    watch = ["--headless-check", "--play-demo", str(relay), *profile]

    # One tick passes each frame. The menu opens on frame 20 in both runs. One
    # stops there 40 frames later, the other resumes first and stops later.
    held = run(
        command,
        watch,
        home,
        frames=70,
        script=steps(home / "held.json", [(20, press_f1()), (60, click(*STOP))]),
    )
    held_tick = stopped_tick(held, "held watch")
    require(
        held.stdout,
        [*loaded, "Playback menu oa_f2menu_replay", MONARCH, "OA screen mainmenu1"],
        "held watch",
    )
    resumed = run(
        command,
        watch,
        home,
        frames=70,
        script=steps(
            home / "resumed.json",
            [(20, press_f1()), (25, click(*RESUME)), (55, press_f1()), (60, click(*STOP))],
        ),
    )
    resumed_tick = stopped_tick(resumed, "resumed watch")
    if not 0 < held_tick <= 20 or not held_tick + 25 <= resumed_tick <= held_tick + 35:
        sys.exit(f"the menu did not hold the recording: ticks {held_tick} and {resumed_tick}")

    # Escape opens the menu on the same frame when the setting is on. When it
    # is off, the recording plays on until F1 opens the menu.
    opens = home / "escape.conf"
    shutil.copyfile(profile[1], opens)
    with opens.open("a", encoding="utf-8") as file:
        file.write('"open-annihilation.escape-opens-menu" "1"\n')
    for name, settings, events in (
        ("escape", ["--preferences-file", str(opens)], [(20, press_escape()), (60, click(*STOP))]),
        ("escape off", profile, [(10, press_escape()), (20, press_f1()), (60, click(*STOP))]),
    ):
        escaped = run(
            command,
            ["--headless-check", "--play-demo", str(relay), *settings],
            home,
            frames=70,
            script=steps(home / "escape.json", events),
        )
        escaped_tick = stopped_tick(escaped, name)
        require(escaped.stdout, ["Playback menu oa_f2menu_replay"], name)
        if escaped_tick != held_tick:
            sys.exit(f"{name}: the recording was held at {escaped_tick}, not {held_tick}")

    # The same log, listed in the Library and watched from it.
    user = home / "user"
    listed = user / "Recordings" / "default"
    listed.mkdir(parents=True)
    second = relay.with_name("513a65dedcef72-second-out.rec.zst")
    shutil.copyfile(relay, listed / "steve.cgr1")
    shutil.copyfile(second, listed / "second.cgr1")
    os.utime(listed / "second.cgr1", (0, 0))  # the list starts at the newest, steve's
    script = steps(
        home / "watch.json",
        [
            *WATCH_LISTED,
            (30, press_f1()),
            (35, click(*STOP)),
        ],
    )
    screen = run(
        command,
        ["--headless-check", "--user-folder", str(user), *profile],
        home,
        frames=45,
        script=script,
    )
    stopped_tick(screen, "recordings watch")
    both = [line.replace("Player 2", "second") for line in loaded]
    require(
        screen.stdout,
        [*both, MONARCH, "Imported 2 relay logs into steve.tkd."],
        "recordings watch",
    )
    after = screen.stdout.split("Stop watching\n", 1)[1]
    require(
        after,
        ["Multiplayer screen selectgame", "OA screen oa_library"],
        "the Library after the battle",
    )
    if [path.name for path in listed.glob("*.tkd*")] != ["steve.tkd"]:
        sys.exit(f"the import left {sorted(listed.iterdir())}")
    check_import(command, profile, home, {"steve": relay, "second": second}, listed / "steve.tkd")
    print("playback check: relay and recordings watch ok")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
