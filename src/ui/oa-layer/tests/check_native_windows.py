#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive the two games' small windows through the running game's controls."""

from contextlib import closing
import os
from pathlib import Path
import shutil
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "kingdoms/app/tests"))
from check_native_fark import Player, automation, connect, expect, hits, listed
from check_native_pickers import install
from check_native_update_install import FEED, LINUX_PACKAGE, PACKAGE, STORED, helper, publish


BRAIN = "ridge-walker"


def library(player, home, game):
    """Check the entire More button, including the edge closest to Back."""
    client = player.client
    if game == "kingdoms":
        hits.open_settings(client)
        hits.show_section(client, "oa.settings.nav.games")
        hits.click(client, hits.bring_into_view(client, "oa.settings.games.atlas.open"))
        page = home / "data/kingdoms-atlas/index.html"
        expect("prepared Atlas", page.is_file(), True)
        hits.close_settings(client)
    hits.click_named(client, "oa.button")
    hits.click_named(client, "oa.library.tab.brains")
    hits.click_named(client, "oa.library.row." + BRAIN)
    controls = listed(client)
    more = controls["oa.library.action"]["window_rect"]
    back = controls["oa.library.back"]["window_rect"]
    x, y, width, height = more
    left, top, across, down = back
    expect(f"{game} More {more} clear of Back {back}",
           x + width <= left or left + across <= x or y + height <= top or top + down <= y, True)
    player.click(x + width - 2, y + height // 2)
    expect("More opens", "oa.library.action.open-folder" in listed(client), True)
    print(game, "More", more, "opens beside Back", back)


def play_question(player, game):
    """What Play on a game asks, with the Library open on Games."""
    hits.click_named(player.client, f"oa.library.games.{game}.play")
    return listed(player.client)["oa.game-switch.body"]["text"]


def demo(player):
    """From its demo, Kingdoms' full game must not be said to close the other game."""
    client = player.client
    hits.click_named(client, "oa.button")
    hits.click_named(client, "oa.library.tab.games")
    expect("Play on the demo", play_question(player, "kingdoms-demo"),
           "Play\nThe current game will close and Total Annihilation: Kingdoms Demo will start.")
    hits.click_named(client, "oa.game-switch.play")
    player.reach("mainmenu1", [])
    hits.click_named(client, "oa.button")
    hits.click_named(client, "oa.library.tab.games")
    for game, asked in (("kingdoms", "Total Annihilation: Kingdoms"), ("totala", "Kingdoms closes. ")):
        body = play_question(player, game)
        print("In the demo, Play on", game, "asks:", body)
        expect(f"Play on {game} says '{asked}'", asked in body, True)
        expect(f"Play on {game} says that Total Annihilation closes",
               "Total Annihilation closes" in body, False)
        hits.click_named(client, "oa.game-switch.cancel")


def dialogs(player, game):
    """Work the gallery and both pickers with their normal menu controls."""
    client = player.client
    hits.open_settings(client)
    hits.show_section(client, "oa.settings.nav.developer")
    hits.click(client, hits.bring_into_view(client, "oa.settings.kit-gallery.show"))
    hits.click_named(client, "oa.gallery.close")
    hits.close_settings(client)
    if game == "kingdoms":
        player.press("PlayComputer")
        player.reach("battlemenusingle")
    else:
        player.press("SINGLE")
        player.reach("single_player")
        player.press("Skirmish")
        player.reach("skirmish")
    hits.click_named(client, "oa.mutators")
    hits.click_named(client, "oa.mutators.cancel")
    hits.click_named(client, "oa.brain-seat.1")
    hits.click_named(client, "oa.brain-menu.row." + BRAIN)
    hits.click_named(client, "oa.brain-seat.1")
    hits.click_named(client, "oa.brain-menu.options")
    hits.click_named(client, "oa.brains.row." + BRAIN)
    hits.click_named(client, "oa.brains.use")


def updates(player):
    """A download that differs from the signed list must explain why in Settings."""
    client = player.client
    hits.click_named(client, "oa.prompt.update")
    hits.open_settings(client)
    hits.click_named(client, "oa.settings.nav.updates")
    details = "oa.settings.update-status.details"
    hits.click_named(client, details)
    controls = listed(client)
    expect("details over Settings", "oa.update-receipt.ok" in controls, True)
    body = controls["oa.update-receipt.body"]["text"]
    expect("reason for refusal", "not the file the signed list names" in body, True)
    hits.click_named(client, "oa.update-receipt.ok")
    expect("back on Updates", details in listed(client), True)
    print("Show details", body)


def check(native, tool, name, part):
    """Start one game with its own home and files."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder).resolve()
        user = home / "user"
        install(user, brain=True)
        args = ["--game", name, "--user-folder", str(user), "--resolution", "640x480"]
        server = None
        if part == "updates":
            helper.write_tree(home / "install", helper.OLD)
            server, key = publish(tool, home, "9.9.9", LINUX_PACKAGE)
            package = server.files[PACKAGE]
            server.files[PACKAGE] = bytes([package[0] ^ 1]) + package[1:]
            prefs = home / "check.conf"
            prefs.write_text("\n".join(STORED) + "\n", encoding="utf-8")
            args += ["--preferences-file", str(prefs), "--update-install-folder", str(home / "install"),
                     "--update-feed", f"http://127.0.0.1:{server.server_address[1]}{FEED}", "--update-key", key]
        elif part == "welcome":
            args.append("--first-run")
        directory = os.environ["OA_KINGDOMS_GAME_DIR" if name == "kingdoms" else "OA_GAME_DIR"]
        variables = {"OA_NOTE_LIBRARY": "1"}
        stored = ""
        if part == "demo":
            # A game the command line chose leaves no Play to press, so the preferences choose it.
            args = args[2:]
            stored = '"open-annihilation.last-game" "totala"\n'
            variables.update(HOME=str(home), XDG_CONFIG_HOME=str(home / "config"),
                             XDG_DATA_HOME=str(home / "offline-data"))
            installed = user / "Games/kingdoms-demo"
            installed.mkdir(parents=True)
            shutil.copyfile(Path(os.environ["OA_KINGDOMS_DEMO_DIR"]) / "demo.hpi", installed / "demo.hpi")
        game = automation.Game(native, directory, home, args, stored=stored, variables=variables)
        try:
            with closing(connect(game)) as client:
                player = Player(client, game)
                if part == "welcome":
                    hits.click_named(client, "oa.first-run.language.next")
                    hits.click_named(client, "oa.first-run.online.skip")
                else:
                    player.reach("mainmenu1" if name == "kingdoms" else "main_menu")
                    if part == "updates":
                        updates(player)
                    elif part == "dialogs":
                        dialogs(player, name)
                    elif part == "demo":
                        demo(player)
                    else:
                        library(player, home, name)
                client.ask("quit")
                game.wait_end()
                sounds = [line for line in game.lines if line.startswith("Layer sound ")]
                print(name, sounds)
                if part == "welcome":
                    # With --first-run, the welcome can open again on the next frame.
                    tour = [line.split()[-1] for line in sounds if " first-run " in line]
                    expect("welcome", tour[:3], ["open", "press", "cancel"])
                elif part == "updates":
                    expect("update questions", [line for line in sounds if " settings " not in line],
                           ["Layer sound prompt open", "Layer sound prompt accept",
                            "Layer sound update-receipt open", "Layer sound update-receipt accept"])
                elif part == "dialogs":
                    # Kingdoms changes the seat menu into the picker in place.
                    picker = ["press", "accept"]
                    if name == "kingdoms":
                        expect("seat menu", [line.split()[-1] for line in sounds if " brain-menu " in line],
                               ["open", "accept", "open"])
                    else:
                        picker.insert(0, "open")
                    for screen, actions in (("gallery", ["open", "cancel"]),
                                            ("mutator-picker", ["open", "cancel"]),
                                            ("brain-picker", picker)):
                        expect(screen, [line.split()[-1] for line in sounds if f" {screen} " in line], actions)
                elif name == "kingdoms":
                    page = home / "data/kingdoms-atlas/index.html"
                    expect("Atlas browser request", "open-annihilation: link: would open " + page.as_uri()
                           in game.lines, True)
                    print("Atlas browser request", page.as_uri())
        except Exception:
            game.take_output()
            print("\n".join(game.lines[-20:]))
            raise
        finally:
            game.stop()
            if server:
                server.shutdown()
                server.server_close()


if __name__ == "__main__":
    check(*sys.argv[1:])
