#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Choose a compatible brain, read it in the other game and restore the built-in player.

A default brain that fails at its start leaves the built-in player in the seat.
"""

from contextlib import closing
import os
from pathlib import Path
import sys
import tempfile

from check_native_fark import Player, automation, connect, expect, hits, listed
from check_native_library import BRAIN
from native_registry import disabled_registries

DEFAULT = '"open-annihilation.brain.default"'
USE = "oa.library.action.use-by-default"


def choose(native, home, name, installed):
    """The same profile and Brains folder pass from one application run to the next."""
    kingdom = name == "kingdoms"
    profile = home / "shared.conf"
    with tempfile.TemporaryDirectory(dir=home) as work:
        game = automation.Game(
            native, os.environ["OA_KINGDOMS_GAME_DIR" if kingdom else "OA_GAME_DIR"], Path(work),
            ["--game", name, "--user-folder", str(home / "user"), "--resolution", "1920x1080",
             "--preferences-file", str(profile)], profile=False)
        try:
            with closing(connect(game)) as client:
                Player(client, game).reach("mainmenu1" if kingdom else "main_menu", [])
                for control in ("oa.button", "oa.library.tab.brains", "oa.library.row.steady"):
                    hits.click_named(client, control)
                expect(name + " read the previous choice", "Default" in
                       listed(client)["oa.library.status"]["text"], not installed)
                if not installed:
                    hits.click_named(client, "oa.library.row.built-in")
                hits.click_named(client, USE)
                expect(name + " marked the choice", USE in listed(client), False)
                client.ask("quit")
                game.wait_end()
        finally:
            game.stop()
    saved = profile.read_text(encoding="utf-8")
    expect(name + " stored the shared choice", DEFAULT + ' "steady"' in saved, installed)
    expect(name + " cleared the key for built-in", DEFAULT in saved, installed)


def start_failing(native, home):
    """The skirmish room's Play starts the battle when the default brain cannot start."""
    profile = home / "start.conf"
    profile.write_text(automation.PREFERENCES + f'{DEFAULT} "breaks"\n', encoding="utf-8")
    with tempfile.TemporaryDirectory(dir=home) as work:
        game = automation.Game(
            native, os.environ["OA_KINGDOMS_GAME_DIR"], Path(work),
            ["--game", "kingdoms", "--user-folder", str(home / "user"),
             "--preferences-file", str(profile)], profile=False)
        try:
            with closing(connect(game)) as client:
                player = Player(client, game)
                player.reach("mainmenu1", [])
                player.press("PlayComputer")
                player.reach("battlemenusingle")
                player.press("Play")
                player.reach("battle")
                player.until("a second of battle", lambda shown: shown["tick"] >= 30)
                client.ask("quit")
                game.wait_end()
        finally:
            game.stop()
        expect("the log names the reason", "no such unit" in "".join(game.lines), True)


def main(native):
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        brain = home / "user" / "Brains" / "steady"
        brain.mkdir(parents=True)
        (brain / "oabrain.yaml").write_text(BRAIN.format(id="steady", games='"*"'), encoding="utf-8")
        (brain / "brain.lua").write_text("return {}\n", encoding="utf-8")
        disabled_registries(home / "user" / "Registries.yaml")
        (home / "shared.conf").write_text(automation.PREFERENCES, encoding="utf-8")
        for source, other in (("totala", "kingdoms"), ("kingdoms", "totala")):
            choose(native, home, source, True)
            choose(native, home, other, False)
            print(f"{other} recognised {source}'s default and cleared it for the built-in player")
        breaks = home / "user" / "Brains" / "breaks"
        breaks.mkdir()
        (breaks / "oabrain.yaml").write_text(BRAIN.format(id="breaks", games='"*"'),
                                             encoding="utf-8")
        (breaks / "brain.lua").write_text(
            "return { start = function() error('no such unit') end }\n", encoding="utf-8")
        start_failing(native, home)
        print("the built-in player took the seat of a brain that failed at its start")


if __name__ == "__main__":
    main(*sys.argv[1:])
