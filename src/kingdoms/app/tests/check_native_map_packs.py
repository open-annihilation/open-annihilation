#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play an installed map as a game file and from a signed local map pack."""

from contextlib import ExitStack
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from zipfile import ZipFile

from check_native_library_registry import (
    BOOKS, GET, MAPS, MAPS_NAME, PLAY_THE_MACHINE, REFRESH, Shelf, UNINSTALL, UPDATE, environment,
    offers, open_library_over_the_room, packs, require, reveal_control)
from check_native_pickers import room_player
from battle_steps import check, click, key
from check_native_battle_room import DIALOG_OVERVIEW, MAP_OVERVIEW, box, room
import check_native_fark as fark
from check_native_lan_captures import battle, linked_game
from check_native_lan_match import check_recordings
from check_native_match_trace import digests
import kingdoms_lan as lan
import native_registry

STEM = "00Glen"
NAME = f"{STEM}@{MAPS}"
TICKS = 3000
WAIT = 20 * fark.SCALE  # seconds for a player's screen to change; more on a slow machine
FIRST = key(1073741898, 74)  # Home
ENTER = key(13, 40)
STEPS = [None, PLAY_THE_MACHINE, FIRST]
GAME = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
PACKAGE = " Alchemist Glen.kmp"
CHOOSE = [lan.click(140, 434), FIRST, lan.click(502, 411)]  # the first map in Choose Map
SCREEN = (0, 0, 640, 480)
GREY = (132, 132, 132)  # the letters of a map that cannot be played, in the 16-bit frame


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


def releases(game, folder, older, second):
    """Update the host's pack in an open room: the guest is told, and is not ready before its own update."""
    pair, listed = lan.addresses(0), fark.listed
    with ExitStack() as cleanup:
        players = []
        for name in ("host", "guest"):
            user = folder / name / "home" / older.name
            shutil.copytree(older, user)
            homes = {key: value for key, value in environment(user.parent).items()
                     if key in ("HOME", "CFFIXED_USER_HOME", "XDG_DATA_HOME", "XDG_CONFIG_HOME")}
            player = room_player(cleanup, game, folder / name, user, "640x480", name, pair, homes=homes)
            player.until(f"{name} room", lambda _: "oa.more-maps" in listed(player.client), seconds=WAIT)
            players.append(player)
        host, guest = players

        def ready_in(lines):
            return any(f"kingdoms room {NAME} players".lower() in said.lower() for said in lines)

        def ready(start=0):
            host.game.take_output()
            return ready_in(host.game.lines[start:])

        def line(_):
            return listed(guest.client).get("oa.get-map-text", {}).get("text")

        def update(name, player):
            open_library_over_the_room(player)
            player.until(
                "oa.library.refresh",
                lambda _: listed(player.client).get("oa.library.refresh", {}).get("enabled"),
                seconds=WAIT,
            )
            # Settings opens the Library on its own tab. A player then chooses Maps.
            reveal_control(player, "oa.library.tab.maps", "oa.library.tab.")
            for control in (REFRESH, f"library.row.{packs.REGISTRY}.{MAPS}", UPDATE):
                control = "oa." + control
                player.until(control, lambda _: listed(player.client).get(control, {}).get("enabled"), seconds=WAIT)
                fark.hits.click_named(player.client, control)
            manifest = folder / name / "home" / older.name / "Maps" / MAPS / "oamap.yaml"
            player.until(f"{name}'s update", lambda _: manifest.read_bytes() == second, seconds=WAIT)
            for _ in range(4):
                if "oa.library" not in player.screen()["dialogs"]:
                    return
                player.key(41)  # Escape
                time.sleep(0.5)
            raise fark.Failure(f"{name}'s Library stayed open")

        host.click(140, 434)
        host.key(74)  # Home
        host.click(502, 411)
        guest.click(*lan.JOIN_BUTTONS[-1])
        host.until("a ready guest with the same release", lambda _: ready(), seconds=WAIT)
        fark.expect("line about the same release", line(None), None)
        update("host", host)
        guest.until("line about another release", line, seconds=WAIT)
        fark.expect("line", line(None), f"You have release 1 of {MAPS_NAME}; the host plays release 2.")
        host.game.take_output()
        before = len(host.game.lines)
        guest.click(*lan.JOIN_BUTTONS[-1])
        update("guest", guest)
        guest.until("no line about the host's release", lambda _: not line(None), seconds=WAIT)
        host.game.take_output()
        fark.expect("ready with another release", ready_in(host.game.lines[before:]), False)
        guest.click(*lan.JOIN_BUTTONS[-1])
        host.until("a ready guest with the new release", lambda _: ready(before), seconds=WAIT)
    print("The guest was told of the host's release 2, and was ready again once it had that release.", flush=True)


def needs_iron_plague(base, older):
    """The map of a pack that needs Iron Plague is grey while it is off, and nothing starts on it."""
    manifest = older / "Maps" / MAPS / "oamap.yaml"
    with manifest.open("a", encoding="utf-8") as file:
        file.write('requiredExpansions: ["iron-plague"]\n')
    command = [*base, "--user-folder", str(older)]
    down, off = key(1073741905, 81), {"PretendNoExpansion": 1, "IronPlagueNoticeFolder": GAME}
    # The row below is selected, so the map's own row has no highlight over its letters.
    on, without = (box(room(command, name, FIRST, down, preferences=chosen), SCREEN)
                   for name, chosen in (("Iron Plague on", None), ("Iron Plague off", off)))
    letters = sum(now == GREY != before for before, now in zip(on, without))
    if letters < 100:
        sys.exit(f"The map that needs Iron Plague has {letters} grey pixels with it off")
    check(command, "refused map", [*STEPS, click(563, 432), None], None, "Message box ok", preferences=off,
          without=("Skirmish battle at tick",))
    check(command, "refused network map", [None, FIRST, click(502, 411), None], None, "Message box ok",
          menu="choosemap", preferences=off, without=("Selected ",))
    print("The map that needs Iron Plague is grey and cannot be taken.", flush=True)


def pack_presses():
    """The host takes the pack's map. The guest closes a message and presses Ready, again and again."""
    presses = {}
    for frame in range(600, 6000, 60):
        presses |= {frame: lan.click(500, 308), frame + 30: lan.click(*lan.JOIN_BUTTONS[-1])}
    return dict(zip((300, 330, 360), CHOOSE)), presses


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
    texts, logs = lan.play(command, root, lambda folder, _: [
        "--seed", "7", "--match-ticks", str(ticks), "--net-record", str(folder / "match.tkd")],
        room=(CHOOSE, None))
    if not all(f"terrain: {NAME.lower()}" in text.lower() for text in texts):
        lan.fail("the room did not play the pack", logs)
    print("Room and recordings matched", check_recordings(command, root, texts, logs, ticks), flush=True)
    # The guest closes the message and presses Ready, again and again: the host
    # can choose the map before or after the first press. It is told each time,
    # and the host, who presses Play each second, has nobody to start with.
    choose, presses = pack_presses()
    missing = f"Kingdoms room message: Install map pack {MAPS}"
    problem, paths = battle(
        base, root / "missing", 0, lambda host, guest: lan.text_of(guest).count(missing) > 1,
        choose, presses, arguments=(user, ()))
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
        older = root / "older"
        shutil.copytree(shelf.user, older)
        second = publish(registry, source, 2)
        updated = shelf.walk("updated map", *steps, UPDATE)
        require(updated, manifest.read_bytes() == second, "Update did not replace the map")
        command, resume = play(game, root, shelf)
        base = [game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check"]
        releases(game, root / "releases", older, second)
        needs_iron_plague(base, older)
        opening = [PLAY_THE_MACHINE, None, click(394, 403), None]
        more = shelf.play("More maps", opening)
        require(
            more,
            "oa_map-browser" in more.report and "Dialog oa_library" not in more.report,
            "More maps did not open the map browser",
        )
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
