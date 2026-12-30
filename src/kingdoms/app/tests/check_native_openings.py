#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Campaign missions open exactly as the original game recorded them.

Each mission is opened from the book with a progress file that names it, and
runs its first ticks. The trace digests the units, players and
shots of every tick and the state of both random streams. The expected value
digests the original game's own trace of the same ticks.

- sight: Darien 4. The mission file asks for no line of sight, and a campaign
  plays with it all the same.
- yard: Darien 2. A building without a yard map stands on it.
- effects: The Iron Plague 10. Buildings placed by the mission file start
  their effects from the loading stream.
- height: Darien 38. The map script makes a building and then animals, which
  keep the building's height until they move.
- pose: The Iron Plague 14. Archers aim at a priest's body, where the last
  picture showed it.
- orders: Darien 1 and 15. Orders given after ticks 1, 2 and 3 hold: a unit
  destroys itself, walks, attacks and builds. Ctrl+A before the first tick
  leaves out Emen, whom the mission makes selectable in that tick, so Ctrl+D
  spares him and the mission goes on. From the first tick on he is chosen
  too, and the mission is lost.
"""

from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

from battle_steps import click, darien_steps, key
from check_native_match_trace import digests, native_offline

TICKS = 5
ORDER_TICKS = 300
DARIEN = ("book of darien.tdf", "highwater.tak")
IRON = ("the iron plague.tdf", "highwaterEXPthe iron plague.tdf.tak")

OPENINGS = {
    "sight": (DARIEN, "takmission04_ph", "f1462c891f52bf24"),
    "yard": (DARIEN, "takmission02_mt", "fd79387cf2bb6c53"),
    "effects": (IRON, "takx10_mt", "9fcf9901e3e0e6d5"),
    "height": (DARIEN, "takmission38_mt", "ac340d39152ccda7"),
    "pose": (IRON, "takx14_mt", "374a2339fd160270"),
}

FIRST = (DARIEN, "takmission01_mt")
ISLANDS = (DARIEN, "takmission15_ph")
ARCHER, ZOMBIE, FLAGSHIP = 46, 265, 37

# Each order is given after each of ticks 1, 2 and 3.
ORDERS = {
    "destroy": (FIRST, dict(slot=ARCHER, self_destruct=True),
                ("db71f7fc8c075e41", "25838a5e90e3ce25", "95a717db244c31b3")),
    "move": (FIRST, dict(slot=ARCHER, x=82, z=124),
             ("6fbf4f810fd54e7a", "22f8231ca9d4d5c7", "a8070c9785055145")),
    "attack": (FIRST, dict(slot=ARCHER, target=ZOMBIE),
               ("be2952ebf70ba9d4", "81e80fe9ab21be07", "0f1d94f881d78b10")),
    "build": (ISLANDS, dict(slot=FLAGSHIP, x=190, z=325, build="VERFLTWR"),
              ("f72a0e08b7eea361", "1fcd3710b79ba98a", "b1e793030cd23c32")),
}

# The ticks after which Ctrl+A and Ctrl+D are pressed, how many units they
# take, the tick of the defeat and the digest.
KEYS = [
    (0, 1, 11, None, "8f70ac3f1d18be73"),
    (1, 1, 12, 90, "ad6ab9d05354cda4"),
    (2, 2, 12, 90, "dc5fcbeb274c0303"),
    (3, 3, 12, 90, "6c4975273784a541"),
]


def progress_file(campaign, mission):
    """A player's progress that leaves the book open on one mission."""
    texts = ("Kingdoms Saved Game v1", "Summary", "Victory", "Campaign", "Mission", campaign, mission)
    pool, places = b"", []
    for text in texts:
        places.append(len(pool))
        pool += text.encode("latin-1") + b"\0"
    title, account, victory, campaign_key, mission_key, campaign_at, mission_at = places
    values = struct.pack("<2I", victory, 1)
    values += struct.pack("<4I", campaign_key, campaign_at, mission_key, mission_at)
    record = struct.pack("<8I", 32 + len(values), account, 1, 0, 2, 0, 0, 0)
    start = 0x22
    head = struct.pack("<8s5I", b"HAPIBANK", title, start + len(record) + len(values), start, 1, 0)
    return head.ljust(start, b"\0") + record + values + pool


def installation(folder, players, campaign_file=DARIEN, *, place=None, without=()):
    """Give each player a folder and optionally a mission in the chosen book.
    Setup skips symbolic links, so its check supplies a file placement function.
    The archives named in `without`, in small letters, are left out.
    """
    install = folder / "game"
    saved = install / "SavedGames"
    saved.mkdir(parents=True)
    campaign, progress = campaign_file
    for name, mission in players.items():
        player = saved / name
        player.mkdir()
        if mission:
            (player / progress).write_bytes(progress_file(campaign, mission))
    for item in Path(os.environ["OA_KINGDOMS_GAME_DIR"]).iterdir():
        if item.name.lower() in ("savedgames", *without):
            continue
        target = install / item.name
        if place is None:
            native_offline.bring_in(item, target)
        elif item.is_dir():
            shutil.copytree(item, target, copy_function=lambda old, new: place(Path(old), Path(new)))
        else:
            place(item, target)
    return install


def play(game, campaign_file, mission, ticks, script=None, options=()):
    """Opens one mission, plays its first ticks and returns the report and the trace's digest."""
    door, player, ok, start = darien_steps()
    steps = [door, player, *([click(368, 236)] if campaign_file == IRON else []), ok, start]
    script = {"steps": [{"frame": at, "events": events} for at, events in enumerate(steps, 1)],
              **(script or {})}
    with tempfile.TemporaryDirectory(prefix="oa-opening-") as folder:
        folder = Path(folder)
        install = installation(folder, {"Walk": mission}, campaign_file)
        events, trace = folder / "events.json", folder / "opening.oat"
        events.write_text(json.dumps(script), encoding="utf-8")
        result = subprocess.run(
            [game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check",
             "--resolution", "640x480", "--frames", str(len(steps) + 3), "--seed", "7",
             "--match-ticks", str(ticks), "--input-events", str(events), "--trace-digest", str(trace),
             "--preferences-file", native_offline.ensure(folder / "preferences.conf"), *options],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding="cp1252", errors="replace",
            env=dict(os.environ, HOME=str(folder), OA_KINGDOMS_GAME_DIR=str(install),
                     SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            timeout=240, check=False)
        if result.returncode or not trace.is_file() or f"missions/{mission}.ota" not in result.stdout:
            print(result.stdout)
            sys.exit(f"{mission} did not open: exit {result.returncode}")
        found, = digests(trace.read_bytes(), ticks, ticks)
    return result.stdout, found


def early_orders(game):
    """Every order and key press of the first three ticks, side by side."""
    ctrl_down, ctrl_up = key(1073742048, 224)
    select_all = [ctrl_down, *key(97, 4), ctrl_up]
    destroy = [ctrl_down, *key(100, 7), ctrl_up]
    runs = []
    for name, (opening, order, expected) in ORDERS.items():
        runs += [(f"{name} after tick {tick}", opening, {"moves": [dict(order, tick=tick)]}, digest)
                 for tick, digest in enumerate(expected, 1)]
    for select, press, chosen, lost, digest in KEYS:
        # A battle step's events come before the tick it names.
        steps = {select + 1: select_all}
        steps[press + 1] = steps.get(press + 1, []) + destroy
        runs.append((f"Ctrl+A after tick {select}, Ctrl+D after tick {press}", FIRST,
                     {"play_past_end": True,
                      "battle": [dict(tick=tick, events=events) for tick, events in steps.items()]},
                     digest, f"SelfDestruct for {chosen} selected at tick {press}.", lost))
    with ThreadPoolExecutor(4) as pool:
        results = list(pool.map(lambda run: play(game, *run[1], ORDER_TICKS, run[2]), runs))
    wrong = []
    for (name, _opening, _script, expected, *keys), (report, found) in zip(runs, results):
        if found != expected:
            wrong.append(f"{name}: digest {found}, the original's is {expected}")
        if keys:
            said, lost = keys
            defeat = re.search(r"^Defeat at tick (\d+)\.", report, re.MULTILINE)
            if said not in report or (int(defeat[1]) if defeat else None) != lost:
                wrong.append(f"{name}: wanted {said!r} and defeat at {lost}\n{report}")
    if wrong:
        sys.exit("\n".join(wrong))
    print(f"{len(runs)} early orders: {ORDER_TICKS} ticks each as recorded")


def main():
    name, game = sys.argv[1:3]
    if name == "orders":
        early_orders(game)
        return
    campaign_file, mission, expected = OPENINGS[name]
    _report, found = play(game, campaign_file, mission, TICKS)
    if found != expected:
        sys.exit(f"{mission}, ticks 1 to {TICKS}: digest {found}, the original's is {expected}")
    print(f"{mission}: {TICKS} ticks as recorded")


if __name__ == "__main__":
    main()
