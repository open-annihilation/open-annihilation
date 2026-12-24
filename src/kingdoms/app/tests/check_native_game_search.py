#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Find and join every Kingdoms game through the installed connection screen."""

from contextlib import ExitStack
import os
from pathlib import Path
import socket
import struct
import sys
import tempfile
from unittest.mock import patch

from check_native_fark import DOWN, ESCAPE, Player, automation, connect, expect
from kingdoms_lan import JOIN_BUTTONS, addresses, listen

ENUM = 47624
HOME, END = 74, 77
FIRST = (100, 137)
LAST = (100, 357)


def stop(process):
    process.kill()
    process.wait()


def recorded_reply():
    """The first session reply in the two-player recording."""
    path = Path(os.environ["OA_KINGDOMS_CORPUS_DIR"]) / "captures/2026-12-12-two-client-tcp/host.pcap"
    data = path.read_bytes()
    start = data.index(b"play\x01\x00\x0e\x00") - 20
    length = struct.unpack_from("<I", data, start)[0] & 0xfffff
    return data[start:start + length]


def send_reply(address, endpoint, message):
    with socket.create_connection(endpoint, timeout=5, source_address=(address, 0)) as stream:
        stream.sendall(message)


def value(player, field):
    return automation.find_control(player.client, field).get("text", "")


def request(relay, hosts=()):
    """Fan one request out to the hosts. All answers and joins go directly between games."""
    message, (guest, _) = relay.recvfrom(1024)
    for address in hosts:
        relay.sendto(message, (address, ENUM))
    return message, (guest, struct.unpack_from(">H", message, 6)[0])


def check_replies(player, relay, sources, live):
    """One session on two interfaces, wrong and incomplete answers, then a live game."""
    reply = recorded_reply()
    player.click(*JOIN_BUTTONS[1])
    query, endpoint = request(relay)
    instance, version = 36, 92
    wrong = bytearray(reply)
    wrong[instance] ^= 1
    wrong[version] ^= 1
    send_reply(sources[0], endpoint, wrong)
    send_reply(sources[1], endpoint, reply[:-8])
    # A complete message with a short map name is unusable too.
    short = bytearray(reply.replace("15 abnar".encode("utf-16le"), "25 abnar".encode("utf-16le")))
    short[instance] ^= 2
    send_reply(sources[1], endpoint, short)
    for source in sources:
        send_reply(source, endpoint, reply)
    player.reach("selectgame")
    expect("game", value(player, "Game"), "Capture")
    expect("host", value(player, "Host"), "Host")
    # Ask the other machine only after the first game is already on screen.
    relay.sendto(query, (live, ENUM))
    player.until("live reply", lambda _: listed(player, 2))
    player.key(DOWN)
    expect("the duplicate took no row", value(player, "Host"), "hosta")
    changed = reply.replace("Capture".encode("utf-16le"), "Another".encode("utf-16le"))
    send_reply(sources[0], endpoint, changed)
    player.until("new title", lambda _: listed(player, 3))
    expect("selection after a change", value(player, "Host"), "hosta")
    player.key(HOME)
    expect("changed game", value(player, "Game"), "Another")
    player.key(END)
    expect("last host", value(player, "Host"), "hosta")
    print("Recorded and live games, duplicate addresses, wrong and cut replies, late and changed answers OK",
          flush=True)


def listed(player, count):
    """Wait for the answers before driving the list. The checks read the screen itself."""
    player.game.take_output()
    return sum(line.startswith("Kingdoms game ") for line in player.game.lines) >= count


def visit(player, relay, hosts):
    """Read all the rows, then join each by its host, even if answer order changes."""
    wanted = set(hosts.values())
    player.click(*JOIN_BUTTONS[1])
    while wanted:
        player.game.take_output()
        player.game.lines.clear()
        request(relay, hosts)
        player.reach("selectgame")
        player.until("all hosts", lambda _: listed(player, len(hosts)))
        player.key(HOME)
        names = []
        for i in range(len(hosts)):
            if i:
                player.key(DOWN)
            names.append(value(player, "Host"))
        expect("listed hosts", set(names), set(hosts.values()))
        player.key(DOWN)
        expect("last row", value(player, "Host"), names[-1])
        player.key(HOME)
        if len(hosts) == 14:
            player.click(368, 265)
            player.click(*FIRST)
            expect("bar moved one row", value(player, "Host"), names[1])
            player.client.ask("input", events=[{"kind": "wheel", "dx": 0, "dy": -1, "x": 110, "y": 200}])
            player.click(*LAST)
            expect("wheel reached the bottom", value(player, "Host"), names[-1])
        chosen = next(name for name in reversed(names) if name in wanted)
        if value(player, "Host") != chosen:
            player.key(HOME)
            for _ in range(names.index(chosen)):
                player.key(DOWN)
        expect("selected host", value(player, "Host"), chosen)
        player.click(*JOIN_BUTTONS[2])
        player.reach("battlemenumulti")
        player.until(chosen, lambda _: any(c.get("text") == chosen for c in player.client.ask("controls")["controls"]))
        wanted.remove(chosen)
        print(f"Joined {chosen} of {len(names)} games", flush=True)
        player.click(77, 435)
    request(relay)
    player.reach("selectgame")
    expect("no host left", value(player, "Host"), "")
    expect("join disabled", automation.find_control(player.client, "Join")["enabled"], False)


def main(native, root):
    guest, *sources = addresses(count=17)
    with ExitStack() as cleanup:
        relay = cleanup.enter_context(socket.socket(socket.AF_INET, socket.SOCK_DGRAM))
        relay.bind((guest, ENUM))
        relay.settimeout(15)
        with patch.dict(os.environ, OA_KINGDOMS_BIND_ADDRESS=guest, OA_KINGDOMS_JOIN_ADDRESS=guest):
            game = automation.Game(native, os.environ["OA_KINGDOMS_GAME_DIR"], root,
                                   ["--game", "kingdoms", "--user-folder", str(root / "guest")], keeps_data=False)
        cleanup.callback(game.stop)
        client = connect(game)
        cleanup.callback(client.close)
        player = Player(client, game)
        try:
            player.reach("mainmenu1")
            player.click(*JOIN_BUTTONS[0])
            player.reach("selectgame")
            player.key(43)
            for letter in "guest":
                player.key(ord(letter) - 93)
            player.click(*JOIN_BUTTONS[1])
            request(relay)
            expect("input during search", player.screen()["screen"], "searchmessage")
            player.key(ESCAPE)
            player.reach("selectgame")
            hosts = {}
            for i, address in enumerate(sources[:14]):
                name = "host" + chr(ord("a") + i)
                host = listen([native, "--game", "kingdoms", "--skip-intro", "--mute"],
                              root / name, address, name, "duel")
                cleanup.callback(stop, host)
                hosts[address] = name
                if len(hosts) == 1 and os.environ.get("OA_KINGDOMS_CORPUS_DIR"):
                    check_replies(player, relay, sources[-2:], address)
                if len(hosts) in (2, 14):
                    visit(player, relay, hosts)
            stop(host)
            player.game.take_output()
            player.game.lines.clear()
            player.click(*JOIN_BUTTONS[1])
            request(relay, hosts)
            player.reach("selectgame")
            player.until("remaining hosts", lambda _: listed(player, 13))
            remaining = set()
            for _ in range(14):
                remaining.add(value(player, "Host"))
                player.key(DOWN)
            expect("closed host gone on Update", remaining, set(hosts.values()) - {name})
            print("Update removed the closed game and kept the other 13")
        except Exception:
            game.take_output()
            print("\n".join(game.lines[-35:]))
            raise


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="oa-search-") as folder:
        main(sys.argv[1], Path(folder))
