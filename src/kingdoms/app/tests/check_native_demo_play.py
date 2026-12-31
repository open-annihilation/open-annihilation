#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play the installed Kingdoms demo through its main menu, in one live session.

Play an Opponent stays on the menu, before and after a battle. Options opens
its page. Play the Machine starts a battle on the demo's map, which a lost
monarch ends, and leads back to the menu. Play the Adventure starts the first
mission, saves it, and loads that save.
"""

import argparse
from pathlib import Path
import sys
import tempfile

import check_native_fark as fark
from check_native_fark import A, CTRL, D, ENTER, ESCAPE, F1, SHIFT, TICKS_A_SECOND, W, Failure, automation, expect

NOTICE = "The full game adds LAN and Internet play, more maps and longer campaigns."
MENU = {"PlayComputer", "PlayStory", "PlayPlayer", "Credits", "Options", "Exit"}


def text(client, name):
    return automation.find_control(client, name)["text"]


def notice(player):
    """Play an Opponent says what the full game adds, once for each press, and stays here."""
    player.game.take_output()
    before = player.game.lines.count(NOTICE)
    player.press("PlayPlayer")

    def told(_):
        player.game.take_output()
        return player.game.lines.count(NOTICE) == before + 1

    player.until("notice", told)
    player.reach("mainmenu1", [])


def options(player):
    player.press("Options")
    player.until("options", lambda _: "SetDefaults" in fark.listed(player.client))
    player.key(ESCAPE)
    player.until("menu", lambda _: "PlayStory" in fark.listed(player.client))


def skirmish(player):
    client = player.client
    player.press("PlayComputer")
    player.reach("battlemenusingle")
    expect("the map", text(client, "MapNameTemplate"), "The Pits of Namtar")
    if "CrusadesBalance" in fark.listed(client):
        raise Failure("the demo's room offers Crusades Balance")
    player.press("Play")
    player.reach("battle")
    player.until("second of battle", lambda shown: shown["tick"] >= TICKS_A_SECOND)
    expect("the seats", [(seat["status"], seat["units_created"] > 0)
                         for seat in client.ask("match")["players"]],
           [("local", True), ("computer", True)])
    player.key(CTRL, A)
    player.key(CTRL, D)
    player.reach("defeat")
    player.press("Proceed")
    player.reach("battlemenusingle")
    player.press("Previous")
    player.reach("mainmenu1", [])


def mission(player):
    client = player.client
    player.press("PlayStory")
    player.reach("playerdialogue")
    expect("the book", text(client, "BookOfDarien"), "Book of Darien")
    player.press("PlayerEditName")
    player.key(SHIFT, W)
    player.key(A)
    player.press("OK")
    player.reach("bod")
    expect("the chapter", text(client, "ChapterText"), "Taros: Kaf Mountains Battle")
    player.press("Play")
    player.reach("battle", ["briefing"])
    player.key(ENTER)
    player.reach("battle", [])
    player.until("second of the mission", lambda shown: shown["tick"] >= TICKS_A_SECOND)
    player.key(F1)
    player.reach("battle", ["f2menu"])
    player.press("SaveGame")
    player.reach("battle", ["savegame"])
    saved = player.screen()["tick"]
    player.key(D)
    player.press("SaveGame")
    player.until("save's end", lambda shown: shown["dialogs"] != ["savegame"])
    return saved


def load(player, saved):
    client = player.client
    player.reach("mainmenu1", [])
    player.press("PlayStory")
    player.until("book", lambda shown: shown["screen"] in ("bod", "playerdialogue"))
    if player.screen()["screen"] == "playerdialogue":
        player.press("OK")
    player.reach("bod")
    player.press("LoadGame")
    player.until("saved games", lambda _: "GameName" in fark.listed(client) or
                 "DeleteGame" in fark.listed(client))
    player.press("LoadGame")
    player.reach("battle")
    shown = player.screen()["tick"]
    if shown < saved:
        raise Failure(f"the loaded mission is at tick {shown}, before {saved}")


def play(player):
    player.reach("mainmenu1", [])
    if missing := MENU - set(fark.listed(player.client)):
        raise Failure(f"the main menu does not list {missing}")
    notice(player)
    options(player)
    skirmish(player)
    # The menu that follows a battle is built anew.
    notice(player)
    return mission(player)


def session(args, scratch, part):
    # The last session's address is of no use to this one.
    (scratch / "endpoint" / "automation.json").unlink(missing_ok=True)
    game = automation.Game(args.native, args.demo, scratch, ["--game", "kingdoms"], keeps_data=False,
                           stored="")
    client = None
    try:
        client = fark.connect(game)
        result = part(fark.Player(client, game))
        client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
        game.wait_end()
        return result
    except Exception:
        game.take_output()
        print("\n".join(game.lines[-40:]), file=sys.stderr)
        raise
    finally:
        if client is not None:
            client.close()
        game.stop()


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--native", required=True, type=Path)
    parser.add_argument("--demo", required=True, type=Path, help="the folder that holds demo.hpi")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="oa-demo-") as folder:
        saved = session(args, Path(folder), play)
        session(args, Path(folder), lambda player: load(player, saved))
        saves = [path.relative_to(folder).as_posix() for path in Path(folder).rglob("*")
                 if path.is_file() and "saves" in path.as_posix().lower()]
        if not saves or not all("kingdoms-demo/" in path for path in saves):
            raise Failure(f"the demo's saves are not in its own folder: {saves}")
    print("kingdoms demo: skirmish, mission, save and load: ok")


if __name__ == "__main__":
    main()
