#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""One live Total Annihilation battle between two engine copies on a running service.

Skips when OA_BY_LIVE_SERVER, OA_BY_USER, OA_BY_PASSWORD, OA_BY_JOIN_USER or
OA_BY_JOIN_PASSWORD is unset. It shares the accounts with the War Room's live
checks beside it, so none of them runs at the same time. Both players use the
Boneyards' own consoles, as a person does: they log in, choose the same planet
and meet in its chat. The host hosts a duel with a password, and the joiner
finds it on the list of battles and gives that password. Both make ready in the
battle room, the host starts, and after --least seconds the joiner destroys its
commander. Both must read the result, come back to the Boneyards and leave them,
which signs them out.

No account name or password is written to this process's output, a log, a file or
a command line.
"""

import argparse
import base64
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[6]
sys.path.insert(0, str(ROOT / "src" / "boneyards" / "extension" / "tests"))

import check_native_boneyards_entry as entry  # noqa: E402
import check_native_mcp_lobby as lobby  # noqa: E402
from live_battle import NEEDED, SKIP, redact, server_argument  # noqa: E402

PASSWORD = "secret"
LINE = "live line"
NOTICE = "oa.registered"  # what the Boneyards tell a player who is back from a battle
LAUNCH_ANSWER = 45  # seconds until a battle the service launches has its room
RESULT_ANSWER = 45  # seconds from the last commander's end to the result on both screens


def own_copy(game_dir, folder):
    """A game folder of the game's own files alone, which is all the Boneyards let in.

    It keeps the install's own Boneyards files, so the entry fetches nothing.
    """
    source = Path(game_dir)
    entry.link_tree(source, folder, entry.stray_archives(ROOT, source) - {"by.ccx"})
    return str(folder)


def server_line(host):
    """The line of the game's own server list for that host; the host itself when it has none.

    The line names the service's area, whose war map the Boneyards show. A
    host alone names no area.
    """
    servers = ROOT / "data" / "boneyards" / "master-servers.byd"
    for line in servers.read_text(encoding="utf-8").splitlines():
        area, domain = (line.split("\t") + [""])[:2]
        if domain and re.fullmatch(rf"{re.escape(area)}\d*\.{re.escape(domain)}", host, re.I):
            return line
    return host


def screen(client):
    """The name of the screen a player sees."""
    return lobby.body_of(client.call("ui.screen")).get("screen")


def reach(client, name, seconds=LAUNCH_ANSWER):
    """Waits until a player sees a screen."""
    deadline = time.monotonic() + seconds
    while (shown := screen(client)) != name:
        lobby.require(time.monotonic() < deadline, f"the screen is {shown}, not {name}")
        time.sleep(0.25)


def enter(client, account):
    """Logs a player in and chooses the planet."""
    name, password = account
    lobby.member_login(client, name, password=password)
    lobby.wait_for_war_map(client)
    return lobby.choose_planet(client, lobby.SLAG_ID)


def meet(host, joiner, names):
    """The two meet in the planet's chat, and the joiner reads a line of the host's."""
    for client in (host, joiner):
        lobby.click_named(client, "MF_Chat_Button")
        lobby.wait_control(client, "ChatList")
    for client in (host, joiner):
        lobby.wait_rows(client, "Chat players", lambda rows: set(names) <= set(rows), "listed both")
    lobby.click_named(host, "Chat entry")
    host.call("ui.type", {"text": LINE, "submit": True}, lobby.CALL_TIMEOUT)
    said = f"{names[0]}: {LINE}"
    lobby.wait_rows(joiner, "ChatList", lambda rows: said in rows, "showed the host's line")


def host_battle(client, name):
    """Hosts a duel with a password."""
    lobby.click_named(client, "MF_Battle_Button")
    lobby.wait_control(client, "BattleList")
    lobby.click_named(client, "HOST")
    lobby.poll_leaf(client, "Battle name")
    lobby.type_into(client, "Battle name", name)
    lobby.type_into(client, "Battle password", PASSWORD)
    client.call("ui.select", {"list": "Game types", "item": "Duel"}, lobby.CALL_TIMEOUT)
    lobby.wait_selected(client, "Game types", "Duel")
    lobby.click_named(client, "START")
    reach(client, "mp_battleroom")


def join_battle(client, name):
    """Finds the host's battle on the list and joins it."""
    lobby.click_named(client, "MF_Battle_Button")
    lobby.wait_control(client, "BattleList")
    lobby.wait_rows(client, "BattleList", lambda rows: name in rows, "listed the host's battle")
    client.call("ui.select", {"list": "BattleList", "item": name}, lobby.CALL_TIMEOUT)
    lobby.poll_leaf(client, name, "BATTLE INTELLIGENCE")
    lobby.type_into(client, "Join password", PASSWORD)
    lobby.click_named(client, "JOIN", "BATTLE INTELLIGENCE")
    reach(client, "mp_battleroom")


def start(host, joiner):
    """Makes both ready in the battle room, and starts the battle."""
    for client in (host, joiner):
        for name in ("READY0", "READY1"):
            leaf = lobby.find_leaf(lobby.tree_of(client), name)
            if leaf and leaf.get("visible") and leaf.get("enabled"):
                lobby.click(client, name)
    lobby.click_named(host, "START")
    for client in (host, joiner):
        deadline = time.monotonic() + LAUNCH_ANSWER
        while not status(client)["in_match"]:
            lobby.require(time.monotonic() < deadline, "the battle did not start")
            time.sleep(0.25)


def status(client):
    """What the game says of the match."""
    return lobby.body_of(client.call("game.status"))


def fight(host, joiner, least):
    """Plays the battle until the joiner destroys its commander, and to its result."""
    time.sleep(least)
    for client in (host, joiner):
        lobby.require(screen(client) == "match", "the battle ended by itself")
        keep_picture(client, "battle")
    for chord in ("Ctrl+C", "Ctrl+D"):
        joiner.call("ui.key", {"chord": chord})
        time.sleep(0.5)
    # Neither player waits long for the other: each hears that the other is through.
    deadline = time.monotonic() + RESULT_ANSWER
    for client in (host, joiner):
        while screen(client) == "match":
            lobby.require(time.monotonic() < deadline, "a player was left in the battle")
            time.sleep(0.25)


def result(client, name):
    """Requires that a player's game has the host as the winner; how each player ended."""
    for note in reversed(lobby.events_of(client)):
        if note.get("event") == "match" and note.get("change") == "ended":
            ended = {row["name"].lower(): row["outcome"] for row in note.get("results") or []}
            lobby.require(str(note.get("winner")).lower() == name.lower(), "the host did not win")
            return ended
    raise lobby.Failure("the game told no result")


def come_back(client):
    """Closes the result and the notice after it, back in the Boneyards."""
    deadline = time.monotonic() + LAUNCH_ANSWER
    while screen(client) == "campaign_end":
        lobby.require(time.monotonic() < deadline, "the result did not close")
        client.call("ui.key", {"chord": "Space"})
        time.sleep(0.5)
        button = lobby.find_leaf(lobby.tree_of(client), "MainMenu")
        if button and button.get("visible") and screen(client) == "campaign_end":
            lobby.click(client, button["name"])
        time.sleep(0.5)
    while NOTICE not in lobby.body_of(client.call("ui.screen")).get("dialogs"):
        lobby.require(time.monotonic() < deadline, "the notice after a battle did not show")
        time.sleep(0.25)
    keep_picture(client, "back")
    client.call("ui.key", {"chord": "Return"})
    lobby.poll_leaf(client, "MF_Battle_Button")


def leave(client):
    """Leaves the Boneyards, which signs the player out and ends the game."""
    try:
        lobby.click_named(client, "ExitBYBtn")
    except lobby.Failure:
        # The game may have ended before it could answer the click.
        client.process.wait(timeout=LAUNCH_ANSWER)
    lobby.end_game(client)


def keep_picture(client, name):
    """Keeps a picture of what a player sees."""
    for block in client.call("capture.screenshot", {}).get("content") or []:
        if block.get("type") == "image" and block.get("data"):
            path = client.work / f"{name}-{client.role}.png"
            path.write_bytes(base64.b64decode(block["data"]))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--game-dir", required=True, help="Total Annihilation's folder")
    parser.add_argument("--mod-dir", required=True, help="the Boneyards' files")
    parser.add_argument("--work", required=True)
    parser.add_argument("--least", type=int, default=60, help="seconds the battle goes on")
    args = parser.parse_args()
    if any(not os.environ.get(name) for name in NEEDED):
        print("skipped: set " + ", ".join(NEEDED))
        return SKIP
    work = Path(args.work).resolve()
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    try:
        play(args, work)
    except (lobby.Failure, subprocess.TimeoutExpired, OSError, KeyError) as error:
        print("failed: %s" % redact(f"{type(error).__name__} {error}"))
        return 1
    return 0


def play(args, work):
    accounts = {
        "host": (os.environ["OA_BY_USER"], os.environ["OA_BY_PASSWORD"]),
        "join": (os.environ["OA_BY_JOIN_USER"], os.environ["OA_BY_JOIN_PASSWORD"]),
    }
    game_dir = own_copy(args.game_dir, work / "game")
    online = ("--boneyards-server", server_argument(server_line(os.environ["OA_BY_LIVE_SERVER"]), work))

    game_path, mod_dir = (str(Path(path).resolve()) for path in (args.game, args.mod_dir))

    def game(role):
        return lobby.running_game(game_path, game_dir, mod_dir, online, work, role)

    with game("host") as host, game("join") as joiner:
        for client, (client.role, account) in zip((host, joiner), accounts.items()):
            client.work = work
            enter(client, account)
        meet(host, joiner, [name for name, _ in accounts.values()])
        name = time.strftime("engine %H%M%S")
        host_battle(host, name)
        join_battle(joiner, name)
        for client in (host, joiner):
            keep_picture(client, "room")
        start(host, joiner)
        fight(host, joiner, args.least)
        for client in (host, joiner):
            time.sleep(2)  # the result fades in
            keep_picture(client, "result")
            come_back(client)
            print(client.role, "ends:", *sorted(result(client, accounts["host"][0]).values()))
        for client in (host, joiner):
            leave(client)
            print(client.role, "signed out, exit 0", flush=True)


if __name__ == "__main__":
    sys.exit(main())
