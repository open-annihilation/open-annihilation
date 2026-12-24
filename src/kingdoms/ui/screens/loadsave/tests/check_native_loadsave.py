#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Open each installed chooser from the game's F2 menu with an isolated profile."""

import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[6] / "tools"))
import native_offline


def click(x, y):
    return [dict(kind="pointer_move", x=x, y=y), dict(kind="button_down"), dict(kind="button_up")]


def key(scan, code):
    return [dict(kind=kind, scancode=scan, keycode=code) for kind in ("key_down", "key_up")]


def steps(scene):
    events = [
        [dict(kind="pointer_move", x=121, y=298), *key(59, 0x4000003B)],
        click(358 if scene == "loadgame" else 442, 139),
    ]
    if scene == "savegame":
        events.extend([click(181, 139), key(9, ord("f"))])
    return [dict(frame=i, events=step) for i, step in enumerate(events, 2)]


def run(game, scene, confirm, extra=(), second_save=False, games=(), deleted=1, user_folder=False):
    with tempfile.TemporaryDirectory() as directory:
        home = Path(directory)
        # The folder of a run that names its preferences file is beside that file.
        saves = home / "Open Annihilation" / "kingdoms" / "Saves"
        # --user-folder names the folder whose Saves the choosers list and write.
        user = ["--user-folder", str(home / "Chosen")] if user_folder else []
        if user_folder:
            saves = home / "Chosen" / "Saves"
        saves.mkdir(parents=True)
        if games:
            for index, leaf in enumerate(games):
                target = saves / leaf
                target.write_bytes(f"dummy {index}".encode())
                stamp = 5000 - 120 * index
                os.utime(target, (stamp, stamp))
        else:
            (saves / "Fleet.tak").write_bytes(b"damaged")
        if second_save:
            older = saves / "Earlier.tak"
            older.write_bytes(b"damaged")
            os.utime(older, (1, 1))
        script = home / "events.json"
        picture = home / "frame.ppm"
        journey = steps(scene)
        for step in extra:
            journey.append(dict(frame=len(journey) + 2, events=step))
        if confirm:
            journey.append(dict(frame=len(journey) + 2, events=key(40, 13)))
        script.write_text(json.dumps(dict(battle_menu_preview=True, steps=journey)))
        preferences = native_offline.ensure(home / "preferences.conf")
        result = subprocess.run(
            [game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check",
             "--preferences-file", preferences, "--frames", str(len(journey) + 2), "--input-events", script, "--snapshot", picture,
             *user],
            env=dict(os.environ, HOME=directory, XDG_CONFIG_HOME=directory,
                     SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            text=True, stdout=subprocess.PIPE, check=True, timeout=90,
        )
        if games:
            remaining = {p.name: p.read_bytes() for p in saves.iterdir()}
            expected_files = {name: f"dummy {i}".encode()
                              for i, name in enumerate(games) if i != deleted}
            if remaining != expected_files:
                missing = set(games) - remaining.keys()
                raise RuntimeError(f"Expected Delete of {games[deleted]}, missing {missing}")
            print(f"Deleted {games[deleted]} from {len(games)} games")
        lines = result.stdout.splitlines()
        requests = [line for line in lines if line.startswith(("OA save ", "OA load "))]
        wanted = [f"OA save skirmish {saves / 'f.tak'}"] if confirm and scene == "savegame" else []
        if requests != wanted:
            raise RuntimeError(f"Expected {wanted}, got {requests}")
        expected = ["OA screen f2menuskirmish", "OA screen " + scene]
        if confirm:
            expected.append("SAVED_GAME_CURRUPT" if scene == "loadgame"
                            else "The preview has no battle to save or resume.")
        if any(item not in lines for item in expected):
            raise RuntimeError(result.stdout)
        if not confirm and any(line in lines for line in (
                "SAVED_GAME_CURRUPT", "The preview has no battle to save or resume.")):
            raise RuntimeError(result.stdout)
        print(" -> ".join(expected))
        return picture.read_bytes()


if __name__ == "__main__":
    game = sys.argv[1]
    load = run(game, "loadgame", False)
    save = run(game, "savegame", False)
    if load == save:
        raise RuntimeError("Both dialogs drew the same picture")
    corrupt = run(game, "loadgame", True)
    accepted = run(game, "savegame", True)
    if corrupt == load or accepted == save or corrupt == accepted:
        raise RuntimeError("The closed dialogs did not return to their menus")
    # Type another letter, move the caret over it and back, then remove it.
    left, right = key(80, 0x40000050), key(79, 0x4000004F)
    edited = run(game, "savegame", False, [key(4, ord("a")), left, right, key(42, 8)])
    if edited != save:
        raise RuntimeError("Editing did not restore the original name")
    # Home and End move the caret and leave the list alone.
    home, end = key(74, 0x4000004A), key(77, 0x4000004D)
    if run(game, "savegame", False, [home]) == save:
        raise RuntimeError("Home did not move the caret in the name")
    edited = run(game, "savegame", False, [home, key(4, ord("a")), left, key(76, 127), end])
    if edited != save:
        raise RuntimeError("Editing the start of the name did not restore it")
    # Tab leaves the name, which then takes no letters, and a second Tab returns to it.
    tab, letter = key(43, 9), key(4, ord("a"))
    away = run(game, "savegame", False, [tab])
    if away == save or run(game, "savegame", False, [tab, letter]) != away:
        raise RuntimeError("Tab did not leave the name")
    if run(game, "savegame", False, [tab, letter, tab]) != save:
        raise RuntimeError("A second Tab did not return to the name")
    if run(game, "savegame", False, [key(41, 27)]) != accepted:
        raise RuntimeError("Cancel did not return to the pause menu")
    # Only the selection changes between these frames. Both files lack a preview.
    down, up = key(81, 0x40000051), key(82, 0x40000052)
    first = run(game, "loadgame", False, second_save=True)
    second = run(game, "loadgame", False, [down], second_save=True)
    back = run(game, "loadgame", False, [down, up], second_save=True)
    if first == second or first != back:
        raise RuntimeError("The list highlight did not follow the arrow keys")
    # Page and endpoint keys should reach the same highlights in a two-row list.
    for code in (77, 78):
        if run(game, "loadgame", False, [key(code, 0x40000000 + code)], second_save=True) != second:
            raise RuntimeError("End or Page Down did not select the last row")
    for code in (74, 75):
        if run(game, "loadgame", False, [down, key(code, 0x40000000 + code)], second_save=True) != first:
            raise RuntimeError("Home or Page Up did not select the first row")
    run(game, "savegame", True, [key(4, ord("a")), left, key(76, 127)])
    for pair in (("first.tak", "second.tak"), ("Fleet.tak", "fleet.tak")):
        run(game, "loadgame", False, [down, click(221, 342)], games=pair)
    # Delete identifies the highlighted file even when none has a readable preview.
    games = [f"Game {i:02}.tak" for i in range(30)]
    fourth, erase = click(161, 201), click(221, 342)
    wheel = [dict(kind="wheel", x=161, y=201, dx=0, dy=-1)]
    run(game, "loadgame", False, [fourth, wheel, fourth, erase], games=games, deleted=3)
    run(game, "loadgame", False, [click(320, 300), fourth, erase], games=games, deleted=4)
    # Drag beyond the bottom, release and press the track above the thumb.
    drag = [dict(kind="pointer_move", x=320, y=163), dict(kind="button_down"),
            dict(kind="pointer_move", x=320, y=360), dict(kind="button_up")]
    run(game, "loadgame", False, [drag, click(320, 180), fourth, erase], games=games, deleted=23)
    # With --user-folder both choosers use its Saves: the damaged file is found there and the new
    # save is written there.
    run(game, "loadgame", True, user_folder=True)
    run(game, "savegame", True, user_folder=True)
