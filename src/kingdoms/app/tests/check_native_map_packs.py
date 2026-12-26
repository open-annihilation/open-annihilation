#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play an installed map as a game file and from a signed local map pack."""

import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from zipfile import ZipFile

from check_native_library_registry import (
    BOOKS, GET, MAPS, MAPS_NAME, PLAY_THE_MACHINE, REFRESH, Shelf, UNINSTALL, UPDATE, offers, packs, require)
from battle_steps import check, click, key
from check_native_battle_room import DIALOG_OVERVIEW, MAP_OVERVIEW, box, room
from check_native_lan_captures import battle, linked_game
from check_native_lan_match import check_recordings
from check_native_match_trace import digests
import kingdoms_lan as lan
import native_registry

STEM = "00Glen"
NAME = f"{STEM}@{MAPS}"
TICKS = 3000
FIRST = key(1073741898, 74)  # Home
ENTER = key(13, 40)
STEPS = [None, PLAY_THE_MACHINE, FIRST]
GAME = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
PACKAGE = " Alchemist Glen.kmp"


def publish(registry, folder, release):
    """Serve a release made from the player's own map files."""
    version = f"{release}.0"
    (folder / "oamap.yaml").write_text(f"""oamap: 1
id: "{MAPS}"
name: "{MAPS_NAME}"
version: "{version}"
author: {{name: "Open Annihilation"}}
packaging: {{revision: 1, date: "2026-11-01", packager: "Open Annihilation"}}
maps:
  - stem: "{STEM}"
    name: "Glen"
""", encoding="utf-8")
    packed = registry.work / f"{release}.oamap"
    subprocess.run([registry.tool, "pack", folder, "--out", packed, "--game-dir", GAME], check=True,
                   env={**os.environ, lan.native_offline.OWN_PROFILE: "1"})
    entry = native_registry.package("oamap", MAPS, MAPS_NAME, release, packed, version)
    entry.update(supportedGames=["kingdoms"], maps=[
        {"map": NAME, "name": "Glen", "players": 2, "size": "5x5"}])
    digest = entry["sha256"]
    shutil.copyfile(packed, registry.served / "v1" / "p" / f"{digest}.oamap")
    registry.state.files[digest] = "oamap"
    registry.entries = [entry]
    registry.publish(release + 1)
    with ZipFile(packed) as archive:
        return archive.read("oamap.yaml")


def match(command, folder, name):
    """Read the trace of the same fixed-seed match for each map source."""
    trace = folder / f"{name}.trace"
    check([*command, "--terrain", name, "--seed", "7", "--resolution", "640x480",
           "--match-ticks", str(TICKS), "--trace-digest", trace], name, [None], None,
          f"Ticks run: {TICKS} of {TICKS}.", timeout=240, snapshot=True)
    data = trace.read_bytes()
    ticks = {tick for kind, tick in (struct.unpack_from("<II", data, at)
                                    for at in range(16, len(data) - 23, 24)) if kind == 1}
    if not ticks.issuperset(range(1, TICKS + 1)):
        sys.exit(f"{name}: incomplete trace")
    return digests(data, TICKS, 1)


def previews(command, select):
    """Take the map pictures in Play the Machine and the network map list."""
    single = room(command, "skirmish map", select)
    pictures = []
    check(command, "network map", [None, select, None], None, "Opened choosemap.",
          menu="choosemap", snapshot=True, pictures=pictures)
    return box(single, MAP_OVERVIEW), box(pictures[0], DIALOG_OVERVIEW)


def play(game, root, shelf):
    """Compare every update, load a save, and play a room and its recordings."""
    base = [game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check"]
    user = ["--user-folder", str(shelf.user)]
    command = base + user
    # The package alone comes last, after all built-in maps. The pack's
    # qualified name comes first, even with all the packages installed.
    os.environ["OA_KINGDOMS_GAME_DIR"] = str(linked_game(root / "one", PACKAGE))
    try:
        expected = previews(base, key(1073741901, 77))  # End
    finally:
        os.environ["OA_KINGDOMS_GAME_DIR"] = str(GAME)
    for name, seen, original in zip(("skirmish", "network"), previews(command, FIRST), expected):
        if len(set(original)) <= 16 or seen != original:
            sys.exit(f"{name}: the preview differs from {PACKAGE}")
    print("Both map lists draw the installed file's picture.", flush=True)
    plain = match(base, root, "Alchemist Glen")
    packed = match(command, root, NAME)
    if packed != plain:
        sys.exit(f"Map traces differ at tick {next(i for i in range(TICKS) if plain[i] != packed[i]) + 1}")
    print(f"Matched {TICKS} updates on {NAME}, last checksum {packed[-1]}", flush=True)
    ctrl = key(1073742048, 224)
    save = [ctrl[0], *key(115, 22), ctrl[1]]
    check(command, "save pack map", STEPS + [click(563, 432), None, save, key(102, 9), ENTER, None],
          None, f"Terrain: {NAME}", "Saved battle to ", profile_home=root)
    resume = [None, PLAY_THE_MACHINE, click(143, 434), ENTER, None, None]
    check(command, "load pack map", resume, None, "Restored chapter at tick ", f"Terrain: {NAME}",
          profile_home=root)
    ticks = 120
    choose = [lan.click(140, 434), FIRST, lan.click(502, 411)]
    texts, logs = lan.play(command, root, lambda folder, _: [
        "--seed", "7", "--match-ticks", str(ticks), "--net-record", str(folder / "match.tkd")],
        room=(choose, None))
    if not all(f"terrain: {NAME.lower()}" in text.lower() for text in texts):
        lan.fail("the room did not play the pack", logs)
    print("Room and recordings matched", check_recordings(command, root, texts, logs, ticks), flush=True)
    # The guest closes the message and presses Ready, again and again: the host
    # can choose the map before or after the first press. It is told each time,
    # and the host, who presses Play each second, has nobody to start with.
    presses = {}
    for frame in range(600, 6000, 60):
        presses |= {frame: lan.click(500, 308), frame + 30: lan.click(*lan.JOIN_BUTTONS[-1])}
    missing = f"Kingdoms room message: Install map pack {MAPS}"
    problem, paths = battle(
        base, root / "missing", 0, lambda host, guest: lan.text_of(guest).count(missing) > 1,
        dict(zip((300, 330, 360), choose)), presses, arguments=(user, ()))
    if not problem and any(f"kingdoms room {NAME} players".lower() in lan.text_of(path).lower() for path in paths):
        problem = "a guest without the pack was ready"
    if problem:
        lan.fail(problem, paths)
    print("The guest was told twice and was not ready:", missing, flush=True)
    return command, resume


def map_source(tool, root):
    """Extract the installed map files for the local registry."""
    source = root / "source"
    (source / "maps").mkdir(parents=True)
    package = GAME / "Maps" / PACKAGE
    for ext in ("ota", "tnt", "crt", "txt"):
        subprocess.run([tool, "extract", package, f"kmap/Alchemist Glen.{ext}",
                        source / "maps" / f"{STEM}.{ext}"], check=True)
    return source


def main(tool, game, root):
    """Install, update, play, remove and check what is missing."""
    source = map_source(tool, root)
    shelf = Shelf(game, root / "player", None)
    registry = packs.PackRegistry(tool, root / "registry")
    try:
        registry.add_to(shelf.user)
        steps = BOOKS, REFRESH, "library.tab.maps", f"library.row.{packs.REGISTRY}.{MAPS}"
        manifest = shelf.user / "Maps" / MAPS / "oamap.yaml"
        first = publish(registry, source, 1)
        got = shelf.walk("installed map", *steps, GET)
        require(got, manifest.is_file() and manifest.read_bytes() == first, "Get did not install the map")
        second = publish(registry, source, 2)
        updated = shelf.walk("updated map", *steps, UPDATE)
        require(updated, manifest.read_bytes() == second, "Update did not replace the map")
        command, resume = play(game, root, shelf)
        opening = [PLAY_THE_MACHINE, None, click(92, 12), None]
        more = shelf.play("More maps", opening)
        require(more, MAPS in more.last, "More maps did not open Maps")
        back = shelf.play("back to the room", opening + [key(27, 41), None, FIRST, None, click(563, 432)])
        require(back, f"Terrain: {NAME}" in back.report, "The room lost the map after More maps")
        removed = shelf.walk("removed map", *steps, UNINSTALL, "prompt.uninstall")
        require(removed, not manifest.exists() and offers(removed, GET), "Uninstall left the pack")
        check(command, "missing saved map", resume, None, f"Install map pack {MAPS}", without=("Restored chapter",),
              profile_home=root)
        watched = subprocess.run([*command, "--play-demo", root / "host/match.tkd", "--match-ticks", "120",
                                  "--preferences-file", root / "preferences.conf"],
                                 env=dict(os.environ, HOME=str(root), **lan.DRIVERS),
                                 capture_output=True, text=True, timeout=120)
        if not watched.returncode or f"Install map pack {MAPS}" not in watched.stdout + watched.stderr:
            sys.exit(f"Playback did not name the missing pack: {watched.stdout}{watched.stderr}")
        print("The Library installed, updated and removed the pack. The save and recording name the missing pack.")
    finally:
        registry.close()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as scratch:
        main(*sys.argv[1:], Path(scratch))
