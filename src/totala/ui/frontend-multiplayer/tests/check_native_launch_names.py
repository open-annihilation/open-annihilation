#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Read each launched player's name from the other game's room and running match."""

from contextlib import ExitStack
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "tools"))
import check_native_automation as automation
import check_native_room_enhanced as room
import native_offline


def arguments(work, source, role, name):
    """The entry case leaves the connection to the menus, with no direct game."""
    hosting = role == "host"
    if source == "option":
        start = ["--host"] if hosting else ["--join", room.ADDRESS]
        return [*start, "--player-name", name, "--game-name", "Open Room"]
    if source == "file":
        launch = work / f"{role}.oalaunch"
        address = "" if hosting else f"  address: {room.ADDRESS}\n"
        launch.write_text(
            f"oalaunch: 1\ngame:\n  role: {role}\n  name: Open Room\n"
            f"{address}player:\n  name: {name}\n", encoding="utf-8")
        return ["--launch", str(launch)]
    # Network play's frontend_entry supplies the nickname when the launch
    # names a provider but leaves its address to the player.
    launch = work / f"{role}.ini"
    launch.write_text(
        f"[TotalA]\nconnect=tcpip\ncreator={int(hosting)}\nplayer={name}\nsession=Open Room\n",
        encoding="utf-8")
    return ["-c", str(launch)]


def enter(client, role, name):
    """Supply only the address. The extension must already have named the player."""
    automation.wait_screen(client, "mp_tcp")
    if role == "join":
        client.request("input", expect_screen="mp_tcp",
                       events=[{"kind": "text", "text": room.ADDRESS}])
    automation.click_control(client, "OK", "mp_tcp")
    automation.wait_screen(client, "mp_game_list")
    automation.wait_dialogs(client, [])
    shown = automation.find_control(client, "NICKNAME").get("text")
    if shown != name:
        raise RuntimeError(f"{role} entry gave {name!r}, game list shows {shown!r}")
    button = "STARTNEW" if role == "host" else "JOINGAME"
    room.wait_enabled(client, button, "mp_game_list")
    automation.click_control(client, button, "mp_game_list")


def check_names(client, where, own, other):
    """Each program has its own seat numbering. Check the remote seat explicitly."""
    deadline = time.monotonic() + room.LINE_TIMEOUT
    while time.monotonic() < deadline:
        report = client.request(where)
        players = report.get("players", [])
        if len(players) == 2:
            local = report["local_slot" if where == "room" else "local_player"]
            names = {p["slot"] == local: p["name"] for p in players}
            if names != {True: own, False: other}:
                raise RuntimeError(f"{own}'s {where} expected peer {other}, saw {players}")
            print(f"{own}'s {where} sees {other}", flush=True)
            return
        time.sleep(0.05)
    raise RuntimeError(f"{own}'s {where} never showed two players: {report}")


def play(native, game_dir, work, source, host, guest):
    """Start two copies, join, ready both and start the battle."""
    port = room.free_port()
    clients = []
    with ExitStack() as exits:
        for role, name in (("host", host), ("join", guest)):
            game = room.Game(native, game_dir, work, role,
                             ["--dplay-port", str(port), *arguments(work, source, role, name)])
            exits.callback(game.stop)
            client = room.open_client(game)
            exits.callback(client.close)
            clients.append(client)
            if source == "entry":
                enter(client, role, name)
            automation.wait_screen(client, "mp_battleroom")
        check_names(clients[0], "room", host, guest)
        check_names(clients[1], "room", guest, host)
        for client in reversed(clients):
            room.click_ready(client)
        room.wait_enabled(clients[0], "START", "mp_battleroom")
        automation.click_control(clients[0], "START", "mp_battleroom")
        for client in clients:
            automation.wait_screen(client, "match")
        check_names(clients[0], "match", host, guest)
        check_names(clients[1], "match", guest, host)


def kingdoms(native, work, names, online):
    """Check Kingdoms seat names and the report at battle start."""
    sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "kingdoms/app/tests"))
    import kingdoms_lan as lan

    command = [*room.RUNNER, str(native), "--game", "kingdoms", "--skip-intro", "--mute",
               "--headless-check"]
    # A seventeenth letter is refused before either machine connects.
    for role in (["--host"], ["--join", room.ADDRESS]):
        result = subprocess.run(
            [*command, *role, "--player-name", names[1] + "G",
             *native_offline.flags(work / "preferences.conf", work / "data")],
            cwd=work, capture_output=True, text=True, timeout=room.LINE_TIMEOUT)
        if result.returncode != 2 or "--player-name: is longer than 16 characters" not in result.stderr:
            raise RuntimeError(f"Kingdoms {role} did not refuse the long name: {result}")
        print(f"Kingdoms {role[0]} refused {names[1]}G", flush=True)

    # --host and --join stop after the room exchange in Kingdoms. The two names are alike in
    # their first twelve letters.
    longest, alike = names[1], names[1][:13]
    players = {"host": names[0], "join": "EngineJoinA"}
    host, guest = lan.addresses()
    for own, other in ((longest, alike), (alike, longest), tuple(players.values())):
        with ExitStack() as exits:
            games, logs = [], []
            for role, address, name in (("host", host, own), ("join", guest, other)):
                log = work / f"{role}.log"
                start = ["--host"] if role == "host" else ["--join", host]
                args = [*command, *start, "--player-name", name,
                        *native_offline.flags(work / f"{role}.conf", work / role)]
                with log.open("w") as output:
                    game = exits.enter_context(subprocess.Popen(
                        args, cwd=work, stdout=output, stderr=subprocess.STDOUT,
                        env=dict(os.environ, **lan.DRIVERS, OA_KINGDOMS_BIND_ADDRESS=address)))
                exits.callback(game.kill)
                games.append(game)
                logs.append(log)
                if role == "host":
                    lan.wait_for_host(game, log)
            for game, log, peer in zip(games, logs, (other, own)):
                if game.wait(timeout=room.LINE_TIMEOUT) or f"Kingdoms seat 1 {peer} id " not in lan.text_of(log):
                    lan.fail(f"missing {peer} in the room", logs)
                if "Kingdoms peer runs Open Annihilation" not in lan.text_of(log):
                    lan.fail(f"{peer} was taken for the original game", logs)
                print(f"Kingdoms room shows {peer}", flush=True)
            # The list the original game reads too has a field of fifteen letters for the host.
            shown = own[:15]
            if f" {len(shown)} {shown} 15 abnar's terrace" not in lan.text_of(logs[1]):
                lan.fail(f"{own}'s game is not listed under {shown}", logs)

    if not online:
        return
    # An offline War Room launch goes on into the battle. Read the guest's
    # name in the host's battle start report and the host's in the guest's room.
    import check_native_warroom_launch as launch

    accounts = {role: (name, launch.PLAYERS[role][1]) for role, name in players.items()}
    args = SimpleNamespace(game=str(native), work=work)
    with patch.dict(launch.PLAYERS, accounts), ExitStack() as exits:
        sides = []
        for role in players:
            side = launch.start_side(args, "plain", role, ticks=300)
            exits.callback(side.stop)
            sides.append(side)
        deadline = time.monotonic() + room.MATCH_TIMEOUT
        for side, peer in zip(sides, reversed(players.values())):
            code, text = side.wait(deadline)
            if code or f"Kingdoms seat 1 {peer} id " not in text or not launch.TICKS.search(text):
                lan.fail(f"missing {peer} in the launched battle", [side.log_path])
            if side.role == "host":
                reported = [row[2] for row in launch.PLAYER_INFO.findall(text)]
                if reported != list(players.values()):
                    raise RuntimeError(f"Kingdoms reported {reported} at battle start")
            print(f"Kingdoms launched with {peer} and played 300 ticks", flush=True)


if __name__ == "__main__":
    names = ("EngineJoinB", "EngineJoinABCDEF")
    if "--kingdoms" in sys.argv:
        with tempfile.TemporaryDirectory(prefix="kingdoms-names-") as folder:
            kingdoms(Path(sys.argv[1]).resolve(), Path(folder), names, sys.argv[4] == "1")
    for source in ("option", "file", "entry"):
        for host, guest in (names, names[::-1]):
            print(f"{source}: {host} hosts, {guest} joins", flush=True)
            with tempfile.TemporaryDirectory(prefix="launch-names-") as folder:
                play(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), Path(folder),
                     source, host, guest)
