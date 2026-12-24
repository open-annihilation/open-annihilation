#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive Game files in a new home and reopen its Kingdoms copy without the source.

The copy holds no module file. From its main menu, Play an Opponent opens the
game list, with the picture the source folder gives, and Host Game opens the
battle room of a LAN game. A player of the source folder's SavedGames comes
along: the campaign's book opens at the chapter they reached.
"""

import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from check_native_game_files import place
import native_offline

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src/kingdoms/app/tests"))
from battle_steps import darien_steps
from check_native_openings import progress_file
from kingdoms_lan import HOST_BUTTONS, addresses, click, type_keys


def play(command, home, env, name, steps, frames):
    """Runs the menu steps, one list of events a frame; returns the output and the last picture."""
    events = home / f"{name}.json"
    events.write_text(json.dumps(
        {"steps": [{"frame": frame, "events": step} for frame, step in steps.items()]}))
    picture = home / f"{name}.ppm"
    result = subprocess.run(
        [*command, "--headless-check", "--frames", str(frames), "--input-events", str(events),
         "--snapshot", str(picture)],
        cwd=home, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=120)
    print(result.stdout, end="", flush=True)
    result.check_returncode()
    return result.stdout, picture.read_bytes()


def require_in_order(text, lines):
    """Exits unless the output holds the lines in this order."""
    at = 0
    for line in lines:
        found = text.find(line + "\n", at)
        if found < 0:
            sys.exit(f"Missing or out of order: {line}")
        at = found + len(line) + 1


def multiplayer(command, home, env, source, menu):
    """Opens the game list of the copy and hosts a LAN game from it."""
    copy = home / "Open Annihilation" / "Kingdoms"
    modules = [path.name for path in copy.rglob("*") if path.suffix.lower() == ".icd"]
    if modules:
        sys.exit(f"The copy holds module files: {modules}")
    # A player's first visit shows a hint over the list; a press on the empty edge closes it.
    opponent = {2: click(*HOST_BUTTONS[0]), 3: click(5, 5)}
    text, games = play(command, home, env, "selectgame", opponent, 4)
    require_in_order(text, ["Opened guis/selectgame.gui", "Multiplayer screen selectgame"])
    _, expected = play([*command, "--game-dir", source], home, env, "source-selectgame", opponent, 4)
    if games == menu or games != expected:
        sys.exit("The copy does not show the game list the source folder shows")
    env = dict(env, OA_KINGDOMS_BIND_ADDRESS=addresses()[0])
    steps = opponent | {5: click(*HOST_BUTTONS[1]), 8: type_keys("\t\thost\tmatch\r")}
    text, room = play(command, home, env, "battle-room", steps, 12)
    require_in_order(text, [
        "Multiplayer screen selectgame", "Multiplayer screen hostgame",
        "Kingdoms host listening", "Multiplayer screen battlemenumulti"])
    if room in (menu, games):
        sys.exit("The battle room was not drawn")
    print("Kingdoms copy without a module file: game list and hosted battle room")


def with_players(folder, home):
    """The game's folder with two players in its SavedGames; Walk has reached the fifth chapter."""
    source = home / "installed"
    for name, mission in (("Walk", "takmission05_dh"), ("anna", "takmission02_mt")):
        player = source / "SavedGames" / name
        player.mkdir(parents=True)
        (player / "highwater.tak").write_bytes(progress_file("book of darien.tdf", mission))
    for item in Path(folder).iterdir():
        if item.name.lower() == "savedgames":
            continue
        if item.is_dir():
            shutil.copytree(item, source / item.name, copy_function=lambda old, new: place(Path(old), Path(new)))
        else:
            place(item, source / item.name)
    return str(source)


def campaign(command, home, env):
    """Opens Walk's book from the copy: the second row of the list, after Anna's."""
    door, _, accept, _ = darien_steps()
    second_row = click(199, 237)
    text, _ = play(command, home, env, "book", dict(enumerate([door, second_row, accept], 2)), 6)
    require_in_order(text, ["Opened campaign choice.", "Book of Darien, chapter 5: Black Peace"])
    print("Kingdoms copy: its players are in order, and Walk's book opens at chapter 5")


def main():
    with tempfile.TemporaryDirectory() as scratch:
        home = Path(scratch).resolve()
        env = dict(os.environ, HOME=str(home), SDL_VIDEO_DRIVER="dummy",
                   SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software",
                   XDG_DATA_HOME=str(home / "offline-data"), XDG_CONFIG_HOME=str(home / "config"))
        source = with_players(env.pop("OA_KINGDOMS_GAME_DIR"), home)
        preferences = native_offline.ensure(home / "preferences.conf")
        common = [*sys.argv[1:], "--preferences-file", str(preferences),
                  "--skip-intro", "--mute"]
        first = home / "first.dmg"
        first.write_bytes(b"unfinished download")
        result = subprocess.run(
            [*common, "--check-game-files", "--game-files-route", "folder",
             "--game-files-source", source, "--frames", "3"],
            cwd=home, env=dict(env, OA_KINGDOMS_CANCEL_PACKAGE=str(first)),
            stdout=subprocess.PIPE, text=True, timeout=300)
        print(result.stdout, end="", flush=True)
        result.check_returncode()
        require_in_order(result.stdout, [
            "Kingdoms cancelling package: first.dmg", "game-files check: kingdoms: passed"])
        if not (home / "Open Annihilation" / "Kingdoms" / "data.hpi").is_file():
            sys.exit("The checked copy is missing")
        picture = home / "menu.ppm"
        subprocess.run([*common, "--headless-check", "--snapshot", str(picture)],
                       cwd=home, env=env, check=True)
        digest = hashlib.sha256(picture.read_bytes()).hexdigest()
        if digest != "34d19405b45516378ef55a08dfbd7a713127d635ead55b4b928a52f15fff0e5d":
            sys.exit(f"Unexpected Kingdoms main menu: {digest}")
        print(f"Kingdoms main menu from copy: {digest}")
        campaign(common, home, env)
        multiplayer(common, home, env, source, picture.read_bytes())


if __name__ == "__main__":
    main()
