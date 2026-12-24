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
import time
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


def instance(reply, serial, wrong=False):
    """A separate instance, optionally advertising an incompatible version."""
    packet = bytearray(reply)
    struct.pack_into("<I", packet, 36, serial)
    if wrong:
        packet[92] ^= 1
    return packet


def rows(player, count):
    player.key(HOME)
    names = []
    for _ in range(count):
        names.append(value(player, "Host"))
        player.key(DOWN)
    expect("last row", value(player, "Host"), names[-1])
    return names


def clear_answers(player):
    player.game.take_output()
    player.game.lines.clear()


def check_replies(player, relay, sources, hosts, reply):
    """Read the list after bad replies, one game on two addresses and two local hosts."""
    clear_answers(player)
    player.click(*JOIN_BUTTONS[1])
    query, endpoint = request(relay)
    short = reply.replace("15 abnar".encode("utf-16le"), "25 abnar".encode("utf-16le"))
    send_reply(sources[0], endpoint, instance(reply, 1, wrong=True))
    send_reply(sources[1], endpoint, instance(reply, 2)[:-8])
    send_reply(sources[1], endpoint, instance(short, 3))
    for source in sources:
        send_reply(source, endpoint, reply)
    for address in hosts:
        relay.sendto(query, (address, ENUM))
    player.reach("selectgame")
    # Let even the last answer arrive before examining the visible list.
    time.sleep(1.6)
    names = rows(player, 3)
    print("Two local hosts, two addresses, wrong version, distinct cut and short replies:", names, flush=True)
    expect("compatible hosts exactly once", sorted(names), ["Host", "hosta", "hostb"])

    # Keep a populated list on screen while the advertised text changes.
    clear_answers(player)
    player.click(*JOIN_BUTTONS[1])
    query, endpoint = request(relay)
    send_reply(sources[0], endpoint, reply)
    player.reach("selectgame")
    expect("original title", value(player, "Game"), "Capture")
    live = next(iter(hosts))
    relay.sendto(query, (live, ENUM))
    player.until("live reply", lambda _: listed(player, 2))
    player.key(DOWN)
    expect("late host", value(player, "Host"), "hosta")
    changed = reply.replace("Capture".encode("utf-16le"), "Another".encode("utf-16le"))
    send_reply(sources[0], endpoint, changed)
    player.until("new title", lambda _: listed(player, 3))
    expect("selection after a change", value(player, "Host"), "hosta")
    player.key(HOME)
    expect("changed game", value(player, "Game"), "Another")
    player.key(END)
    expect("last host", value(player, "Host"), "hosta")
    player.key(HOME)
    expect("before Update", value(player, "Game"), "Another")
    player.click(*JOIN_BUTTONS[1])
    _, endpoint = request(relay)
    send_reply(sources[1], endpoint, reply)
    player.reach("selectgame")
    expect("after Update", value(player, "Game"), "Capture")
    print("Recorded and live games, late reply, title Capture -> Another -> Update -> Capture OK", flush=True)


def wheel(player, x, y):
    player.client.ask("input", events=[{"kind": "wheel", "dx": 0, "dy": -1, "x": x, "y": y}])


def listed(player, count):
    """Wait for the answers before driving the list. The checks read the screen itself."""
    player.game.take_output()
    return sum(line.startswith("Kingdoms game ") for line in player.game.lines) >= count


def join(player, chosen, count):
    expect("selected host", value(player, "Host"), chosen)
    player.click(*JOIN_BUTTONS[2])
    player.reach("battlemenumulti")
    player.until(chosen, lambda _: any(c.get("text") == chosen for c in player.client.ask("controls")["controls"]))
    print(f"Joined {chosen} of {count} games", flush=True)
    player.click(77, 435)


def check_capacity(player, relay, source, live, reply):
    """Fill the browser up to the last slot and join the live host there."""
    clear_answers(player)
    player.click(*JOIN_BUTTONS[1])
    query, endpoint = request(relay)
    packets = []
    for i in range(1, 256):
        title = f"Game{i:03d}".encode("utf-16le")
        packets.append(instance(reply.replace("Capture".encode("utf-16le"), title), i))
    send_reply(source, endpoint, b"".join(packets))
    player.until("255 recorded games", lambda _: listed(player, 255), seconds=5)
    relay.sendto(query, (live, ENUM))
    player.until("last live game", lambda _: listed(player, 256), seconds=5)
    player.key(HOME)
    expect("first game", value(player, "Game"), "Game001")
    player.key(END)
    join(player, "hosta", 256)
    request(relay)
    player.reach("selectgame")


def visit(player, relay, hosts, source, reply):
    """Read all the rows, then join each by its host, even if answer order changes."""
    wanted = set(hosts.values())
    player.click(*JOIN_BUTTONS[1])
    while wanted:
        clear_answers(player)
        query, endpoint = request(relay)
        mixed = reply and len(wanted) == 14
        if mixed:
            send_reply(source, endpoint, b"".join(instance(reply, i, wrong=True) for i in range(1, 4)))
            player.screen()
        for address in hosts:
            relay.sendto(query, (address, ENUM))
        player.reach("selectgame")
        if mixed:
            time.sleep(1.6)
        else:
            player.until("all hosts", lambda _: listed(player, len(hosts)))
        names = rows(player, len(hosts))
        if mixed:
            print("After three wrong versions, listed:", names, flush=True)
        expect("listed hosts", sorted(names), sorted(hosts.values()))
        player.key(HOME)
        if len(hosts) == 14:
            wheel(player, 460, 200)
            player.click(*FIRST)
            expect("wheel outside list", value(player, "Host"), names[0])
            player.click(368, 265)
            player.click(*FIRST)
            expect("bar moved one row", value(player, "Host"), names[1])
            wheel(player, 110, 200)
            player.click(*LAST)
            expect("wheel reached the bottom", value(player, "Host"), names[-1])
        chosen = next(name for name in reversed(names) if name in wanted)
        if value(player, "Host") != chosen:
            player.key(HOME)
            for _ in range(names.index(chosen)):
                player.key(DOWN)
        join(player, chosen, len(names))
        wanted.remove(chosen)
    clear_answers(player)
    request(relay, hosts)
    player.reach("selectgame")
    player.until("repopulated list", lambda _: listed(player, len(hosts)))
    expect("before departure", sorted(rows(player, len(hosts))), sorted(hosts.values()))


def check_departure(player, relay, hosts, host, name):
    stop(host)
    time.sleep(1.6)
    before = rows(player, 14)
    expect("open list before Update", sorted(before), sorted(hosts.values()))
    clear_answers(player)
    player.click(*JOIN_BUTTONS[1])
    request(relay, hosts)
    player.reach("selectgame")
    player.until("remaining hosts", lambda _: listed(player, 13))
    after = rows(player, 13)
    expect("closed host gone on Update", sorted(after), sorted(set(hosts.values()) - {name}))
    print(f"Stopped {name} on populated list. Before Update {before}, after {after}", flush=True)
    player.click(*JOIN_BUTTONS[1])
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
            reply = recorded_reply() if os.environ.get("OA_KINGDOMS_CORPUS_DIR") else None
            hosts = {}
            for i, address in enumerate(sources[:14]):
                name = "host" + chr(ord("a") + i)
                host = listen([native, "--game", "kingdoms", "--skip-intro", "--mute"],
                              root / name, address, name, "duel")
                cleanup.callback(stop, host)
                hosts[address] = name
                if len(hosts) == 2 and reply:
                    check_replies(player, relay, sources[-2:], hosts, reply)
                if len(hosts) in (2, 14):
                    visit(player, relay, hosts, sources[-1], reply)
            check_departure(player, relay, hosts, host, name)
            if reply:
                check_capacity(player, relay, sources[-1], sources[0], reply)
            player.click(*JOIN_BUTTONS[1])
            request(relay)
            expect("input during search", player.screen()["screen"], "searchmessage")
            player.key(ESCAPE)
            player.reach("selectgame")
        except Exception:
            game.take_output()
            print("\n".join(game.lines[-35:]))
            raise


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="oa-search-") as folder:
        main(sys.argv[1], Path(folder))
