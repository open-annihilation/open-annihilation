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
import subprocess
import sys
import tempfile

from check_native_game_files import place
import native_offline

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src/kingdoms/app/tests"))
from battle_steps import darien_steps
from check_native_openings import installation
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


def campaign(command, home, env):
    """Open both copied players in list order, including the player with no progress."""
    door, _, accept, _ = darien_steps()
    for name, y, chapter in (("Anna", 215, "1: All Hell Broken Loose"), ("Walk", 237, "5: Black Peace")):
        steps = [door, click(199, y), accept]
        text, _ = play(command, home, env, f"book-{name}", dict(enumerate(steps, 2)), 6)
        require_in_order(text, ["Opened campaign choice.", f"Book of Darien, chapter {chapter}"])
        if not any((saves / name).is_dir() for saves in (home / "Open Annihilation").rglob("Saves")):
            sys.exit(f"The copied player's row did not open {name}")
        print(f"Kingdoms copy: {name} at chapter {chapter}")


def main():
    with tempfile.TemporaryDirectory() as scratch:
        home = Path(scratch).resolve()
        env = dict(os.environ, HOME=str(home), SDL_VIDEO_DRIVER="dummy",
                   SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software",
                   XDG_DATA_HOME=str(home / "offline-data"), XDG_CONFIG_HOME=str(home / "config"))
        source = installation(home, {"walk": "takmission05_dh", "anna": None}, place=place)
        # A case-sensitive volume can also hold an empty folder with the displayed spelling.
        (source / "SavedGames" / "Walk").mkdir(exist_ok=True)
        del env["OA_KINGDOMS_GAME_DIR"]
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
        saved = home / "Open Annihilation" / "Kingdoms" / "SavedGames"
        players = sorted(path.name for path in saved.iterdir() if path.is_dir())
        if players != ["anna", "walk"]:
            sys.exit(f"Unexpected copied player folders: {players}")
        progress = Path("walk/highwater.tak")
        if (saved / progress).read_bytes() != (source / "SavedGames" / progress).read_bytes():
            sys.exit("Walk's progress changed during setup")
        multiplayer(common, home, env, source, picture.read_bytes())


if __name__ == "__main__":
    main()
