#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Find and join every Kingdoms game through the installed connection screen."""

from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
import os
from pathlib import Path
import signal
import socket
import struct
import sys
import tempfile
import time
from unittest.mock import patch

from check_native_fark import DOWN, ENTER, ESCAPE, FASTER, Player, automation, connect, expect
from check_native_lan_match import FRAME_HEADER, RECEIVED, SENT
from check_native_lan_players import wait_for
from kingdoms_lan import HOST_BUTTONS, JOIN_BUTTONS, addresses, host_keys, listen, live_steps, script

ENUM = 47624
BACKSPACE, HOME, END = 42, 74, 77
FIRST = (100, 137)
LAST = (100, 357)


def stop(process):
    process.kill()
    process.wait()


def recorded_reply(command=1, last=False):
    """Read a DirectPlay message from the two-player recording."""
    path = Path(os.environ["OA_KINGDOMS_CORPUS_DIR"]) / "captures/2026-12-12-two-client-tcp/host.pcap"
    data = path.read_bytes()
    marker = b"play" + struct.pack("<HH", command, 14)
    start = (data.rindex if last else data.index)(marker) - 20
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
    games = []
    for _ in range(count):
        fields = {c["name"]: c.get("text") for c in player.client.ask("controls")["controls"]}
        games.append((fields["Host"], fields["Game"], fields["MapName"]))
        player.key(DOWN)
    expect("last row", value(player, "Host"), games[-1][0])
    return games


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
    names = [host for host, _, _ in rows(player, 3)]
    print("Two local hosts, two addresses, wrong version, distinct cut and short replies:", names, flush=True)
    expect("compatible hosts exactly once", sorted(names), ["Host", "hosta", "hostb"])

    # A second answer for the same game during discovery.
    clear_answers(player)
    player.click(*JOIN_BUTTONS[1])
    query, endpoint = request(relay)
    send_reply(sources[0], endpoint, reply)
    player.reach("selectgame")
    title = value(player, "Game")
    started = time.monotonic()
    print(f"0.000s first title {title}", flush=True)
    expect("original title", title, "Capture")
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
    title = value(player, "Game")
    print(f"{time.monotonic() - started:.3f}s changed title {title}", flush=True)
    expect("changed game", title, "Another")
    player.key(END)
    expect("last host", value(player, "Host"), "hosta")
    player.key(HOME)
    expect("before Update", value(player, "Game"), "Another")
    print(f"{time.monotonic() - started:.3f}s Update", flush=True)
    player.click(*JOIN_BUTTONS[1])
    _, endpoint = request(relay)
    send_reply(sources[1], endpoint, reply)
    player.reach("selectgame")
    title = value(player, "Game")
    print(f"{time.monotonic() - started:.3f}s refreshed title {title}", flush=True)
    expect("after Update", title, "Capture")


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
        names = [host for host, _, _ in rows(player, len(hosts))]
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
    if len(hosts) == 2:
        expect("both games again", sorted(h for h, _, _ in rows(player, 2)), sorted(hosts.values()))


def check_departure(player, relay, hosts, host, name, survivor):
    """Follow the open list while a host stops and another changes the map."""
    started = time.monotonic()

    def snapshot(phase, expected):
        expect(phase, player.screen()["screen"], "selectgame")
        elapsed = time.monotonic() - started
        games = rows(player, len(expected))
        print(f"{elapsed:.3f}s {phase} (host, game, map) {games}", flush=True)
        expect(phase, sorted(h for h, _, _ in games), sorted(expected))
        return next(level for h, _, level in games if h == "hosta")

    expect("initial map", snapshot("before departure", hosts.values()), "Abnar's Terrace")
    stop(host)
    print(f"{time.monotonic() - started:.3f}s stopped {name}", flush=True)
    survivor.press("Map")
    survivor.reach("choosemap")
    survivor.key(HOME)
    survivor.key(DOWN)
    survivor.press("OK")
    survivor.reach("battlemenumulti")
    chosen = value(survivor, "MapName")
    print(f"{time.monotonic() - started:.3f}s hosta chose {chosen}", flush=True)
    expect("second map in the room", chosen, "Alkhest Quadrille")
    snapshot("after map change", hosts.values())
    time.sleep(1.6)
    snapshot("open list before Update", hosts.values())
    clear_answers(player)
    print(f"{time.monotonic() - started:.3f}s Update", flush=True)
    player.click(*JOIN_BUTTONS[1])
    request(relay, hosts)
    player.reach("selectgame")
    remaining = set(hosts.values()) - {name}
    player.until("remaining hosts", lambda _: listed(player, len(remaining)))
    expect("map after Update", snapshot("after Update", remaining), "Alkhest Quadrille")
    player.click(*JOIN_BUTTONS[1])
    request(relay)
    player.reach("selectgame")
    expect("no host left", value(player, "Host"), "")
    expect("join disabled", automation.find_control(player.client, "Join")["enabled"], False)


def receive(listener):
    """Read one complete reply, even when it crossed several stream segments."""
    stream, _ = listener.accept()
    with stream, stream.makefile("rb") as data:
        stream.settimeout(10)
        header = data.read(4)
        length = struct.unpack("<I", header)[0] & 0xfffff
        message = header + data.read(length - 4)
        expect("reply length", len(message), length)
        return message


def participant(cleanup, native, folder, address, target, steps=None):
    folder.mkdir()
    options = ["--game", "kingdoms", "--user-folder", str(folder / "user")]
    if steps:
        path = folder / "room.json"
        script(path, steps)
        options.extend(["--input-events", str(path)])
    with patch.dict(os.environ, OA_KINGDOMS_BIND_ADDRESS=address, OA_KINGDOMS_JOIN_ADDRESS=target):
        game = automation.Game(native, os.environ["OA_KINGDOMS_GAME_DIR"], folder, options, keeps_data=False)
    cleanup.callback(game.stop)
    client = connect(game)
    cleanup.callback(client.close)
    return Player(client, game)


def heard(player, prefix):
    player.game.take_output()
    return any(line.startswith(prefix) for line in player.game.lines)


def enter_address(player, address):
    player.press("EnterTCPIPAddress")
    player.reach("entertcpipaddress")
    for _ in value(player, "TCPIPAddress"):
        player.key(BACKSPACE)
    for digit in address:
        player.key(55 if digit == "." else 30 + "1234567890".index(digit))
    expect("host address", value(player, "TCPIPAddress"), address)
    player.key(ENTER)


def check_late_join(native, root, late, relay, host_ip, guest_ip):
    """Hold a search result across Play, then try again during loading and in battle."""
    with ExitStack() as cleanup:
        host = participant(cleanup, native, root / "host", host_ip, host_ip,
                           {at: events for at, events in live_steps(True).items() if at < 120})
        host.until("host", lambda _: heard(host, "Kingdoms host listening"))
        late.press("Update")
        request(relay, [host_ip])
        late.reach("selectgame")
        expect("open room", value(late, "Host"), "host")
        address = relay.getsockname()[0]
        guest = participant(cleanup, native, root / "join", guest_ip, address, live_steps(False, ready=240))
        query, guest_endpoint = request(relay)
        # Replies go to the address that asked and the port in the request.
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as forward:
            forward.bind((guest_ip, 0))
            forward.sendto(query, (host_ip, ENUM))
        host.until("ready room", lambda _: heard(host, "Kingdoms room abnar's terrace players 2"))

        def listen_for_reply(message):
            listener = cleanup.enter_context(socket.socket())
            listener.bind((address, 0))
            listener.listen()
            listener.settimeout(5)
            message[6:8] = struct.pack(">H", listener.getsockname()[1])
            return listener

        def description():
            # Ask for all sessions, including closed ones.
            query = bytearray(recorded_reply(2))
            query[-4:] = struct.pack("<I", 0x82)
            with listen_for_reply(query) as listener:
                relay.sendto(query, (host_ip, ENUM))
                return receive(listener)

        cached = description()
        endpoint = (host_ip, struct.unpack_from(">H", cached, 6)[0])
        # The guest cannot acknowledge loading until the third player has tried to join.
        threads = cleanup.enter_context(ThreadPoolExecutor(1))
        guest.game.process.send_signal(signal.SIGSTOP)
        try:
            play = threads.submit(host.click, *HOST_BUTTONS[-1])
            changed = recorded_reply(0x1a, last=True)
            closed = cached

            def entering():
                nonlocal closed
                closed = description()
                return closed[32:36] == changed[44:48]

            wait_for(entering, 3, [host.game.process])
            # The session change has three more words before the descriptor than a search reply.
            expect("session flags at Play", closed[32:36], changed[44:48])
            expect("player count and entering bits", closed[105], changed[117])
            late.press("Join")
            late.reach("ok")
            expect("join during loading", value(late, "Message"), "There was an error joining the game.")
            print("Loading refused the cached room, session flags", closed[32:36].hex(), flush=True)
        finally:
            guest.game.process.send_signal(signal.SIGCONT)

        play.result()
        for player in (host, guest):
            player.reach("battle")
        late.press("Ok")
        request(relay, [host_ip])
        late.reach("selectgame")
        expect("room after refresh", value(late, "Host"), "")
        expect("no join after Play", automation.find_control(late.client, "Join")["enabled"], False)
        enter_address(late, host_ip)
        late.reach("selectgame")
        expect("room by address", value(late, "Host"), "")
        expect("no join by address", automation.find_control(late.client, "Join")["enabled"], False)

        # Repeat a stale answer. Join still has to ask the real host every time.
        enter_address(late, address)
        for _ in range(10):
            _, target = request(relay)
            send_reply(host_ip, target, cached)
            late.reach("selectgame")
            expect("cached game", value(late, "Host"), "host")
            late.press("Join")
            late.reach("ok")
            expect("late join", value(late, "Message"), "There was an error joining the game.")
            late.press("Ok")
        _, target = request(relay)
        # The recorded host's last description in a reply to a delayed search.
        reply = bytearray(recorded_reply())
        reply[28:108] = changed[40:120]
        send_reply(host_ip, target, reply)
        late.reach("selectgame")
        late.press("Join")
        late.reach("ok")
        expect("recorded closed game", value(late, "Message"), "The game is locked or in progress.")
        late.press("Ok")
        late.reach("selectgame")

        # Replay the other direction too. A stale client asks for its machine id.
        join = bytearray(recorded_reply(5))
        listener = listen_for_reply(join)
        send_reply(address, endpoint, join)
        answer = receive(listener)
        expect("refused machine", (answer[20:28], answer[28:32], answer[-4:]),
               (b"play\x07\x00\x0e\x00", bytes(4), struct.pack("<I", 0x8877003c)))
        # An application player whose machine had joined just before Play.
        created = recorded_reply(8)
        send_reply(address, endpoint, created)
        send_reply(address, guest_endpoint, created)
        rejection = "19" + created[32:36].hex() + "03"
        host.until("closed room rejection", lambda _: rejection in sent_frames(host))
        print("Closed by list and IP, ten stale joins, recorded host and pending player OK", flush=True)
        check_continuation((host, guest))


def check_continuation(players):
    before = [player.screen()["tick"] for player in players]
    for _ in range(10):
        players[0].key(FASTER)
    # Leave two seconds for the update of tick 3000 to reach the other player.
    for player, tick in zip(players, before):
        player.until("3000 more ticks", lambda screen: screen["tick"] >= tick + 3060, seconds=160)
    seats = []
    for player in players:
        match = player.client.ask("match")
        expect("still playing", (match["in_match"], match["game_over"]), (True, False))
        seats.append(sorted((p["name"], p["side"], p["colour"], p["kills"], p["losses"],
                             p["units_created"]) for p in match["players"]))
    expect("same players", seats[0], seats[1])
    expect("only the original two", [p[0] for p in seats[0]], ["guest", "host"])
    for player in players:
        player.game.take_output()
    logs = ["\n".join(player.game.lines) for player in players]
    for tick, sender, receiver in zip(before, logs, reversed(logs)):
        # Match the complete frame in both logs. An update starts with its type,
        # two length bytes and the owner's tick.
        sent = set(SENT.findall(sender))
        received = RECEIVED.findall(receiver)
        ticks = [struct.unpack_from("<I", bytes.fromhex(frame[FRAME_HEADER:]), 3)[0]
                 for frame in received if frame.startswith("2c", FRAME_HEADER) and frame in sent]
        expect("owner updates continued", max(ticks, default=0) >= tick + 3000, True)
    print("Both games played on from", before, "to", [p.screen()["tick"] for p in players],
          seats[0], flush=True)


def sent_frames(player):
    player.game.take_output()
    return " ".join(SENT.findall("\n".join(player.game.lines)))


def open_browser(cleanup, native, folder, address):
    """Start an interactive game on its own interface and enter Select Game."""
    player = participant(cleanup, native, folder, address, address)
    player.reach("mainmenu1")
    player.click(*JOIN_BUTTONS[0])
    player.reach("selectgame")
    return player


def main(native, root):
    guest, *sources = addresses(count=17)
    with ExitStack() as cleanup:
        relay = cleanup.enter_context(socket.socket(socket.AF_INET, socket.SOCK_DGRAM))
        relay.bind((guest, ENUM))
        relay.settimeout(15)
        player = open_browser(cleanup, native, root / "guest", guest)
        try:
            player.key(43)
            for letter in "guest":
                player.key(ord(letter) - 93)
            reply = recorded_reply() if os.environ.get("OA_KINGDOMS_CORPUS_DIR") else None
            if os.environ.get("OA_KINGDOMS_CORPUS_DIR"):
                check_late_join(native, root, player, relay, *sources[-2:])
                clear_answers(player)
            survivor = open_browser(cleanup, native, root / "hosta", sources[0])
            survivor.click(*HOST_BUTTONS[1])
            survivor.reach("hostgame")
            survivor.client.ask("input", events=host_keys("hosta", "duel"))
            survivor.reach("battlemenumulti")
            hosts = {sources[0]: "hosta"}
            for i, address in enumerate(sources[1:14], 1):
                name = "host" + chr(ord("a") + i)
                host = listen([native, "--game", "kingdoms", "--skip-intro", "--mute"],
                              root / name, address, name, "duel")
                cleanup.callback(stop, host)
                hosts[address] = name
                if len(hosts) == 2 and reply:
                    check_replies(player, relay, sources[-2:], hosts, reply)
                if len(hosts) in (2, 14):
                    visit(player, relay, hosts, sources[-1], reply)
            check_departure(player, relay, hosts, host, name, survivor)
            if reply:
                check_capacity(player, relay, sources[-1], sources[0], reply)
            player.click(*JOIN_BUTTONS[1])
            request(relay)
            expect("input during search", player.screen()["screen"], "searchmessage")
            player.key(ESCAPE)
            player.reach("selectgame")
        except Exception:
            player.game.take_output()
            print("\n".join(player.game.lines[-35:]))
            raise


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="oa-search-") as folder:
        main(sys.argv[1], Path(folder))
