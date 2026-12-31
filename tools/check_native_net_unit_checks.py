#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check version reports, commander states and unit identity digests in a real network game.

A host and one guest each run as a program of their own through the main loop
on the dummy SDL drivers, over 127.0.0.1, at a DirectPlay port of the check's
own (--dplay-port). Both play a mod profile the check writes, which turns on
network.version-reports, network.commander-start-state and
network.identity-digest and presents network version 4.9.

In the battle room the guest types .crcreport. Both machines then show both
players' lines, each with the CRC-32 of the installation's revision archive.
The check readies both players, presses START and plays past the third unit
identity digest. As each machine leaves the match its "unit checks:" line says
that it sent its commander's state and applied the other's, and compared the
other player's digests with none differing.

The scratch folder is removed whatever happens, so a second run starts as the
first did.
"""
from pathlib import Path
import re
import tempfile
import time
import zlib

import native_check
from check_native_automation import click_control, wait_screen
from native_offline import Failure
from native_room import ADDRESS, clients_of, free_port, Game, LINE_TIMEOUT, start_match

# Seconds the match may take to reach LAST_TICK on both machines.
MATCH_TIMEOUT = 600
GAME_NAME = "Unit Checks"
ROOM = f'multiplayer: in the battle room of "{GAME_NAME}" as '
# Past the digests of ticks 150, 300 and 450, which leave by tick 454.
LAST_TICK = 500
ARCHIVE = "rev31.gp3"
UNIT_CHECKS = re.compile(
    r"unit checks: commander states (\d+) sent (\d+) applied, early records (\d+), "
    r"identity digests (\d+) sent (\d+) compared (\d+) differing")
RETURN_SCANCODE = 40
PROFILE = """oamod: 1
id: ridge-unit-checks
name: Ridge Unit Checks
version: "1"
requires: {base: ta-3.1c, catalogue: 1}
author: {name: Open Annihilation}
packaging: {revision: 1, date: 2026-12-31, packager: Open Annihilation}
identity:
  network-version: [4, 9]
hacks:
  recorder.ta-demo-recorder: true
  network.chat-extension-channel: true
  network.version-reports: true
  network.commander-start-state: true
  network.identity-digest: true
"""


def archive_checksum(game_dir):
    """The CRC-32 of the installation's revision archive, as a version report writes it."""
    for path in sorted(Path(game_dir).iterdir()):
        if path.name.lower() == ARCHIVE:
            return f"{zlib.crc32(path.read_bytes()):X}"
    raise Failure(f"the installation has no {ARCHIVE}")


def type_in_room(client, line):
    """Types a line in the battle room's chat edit box and enters it."""
    click_control(client, "MESSAGE", "mp_battleroom")
    answer = client.request("input", expect_screen="mp_battleroom", events=[
        {"kind": "text", "text": line},
        {"kind": "key_down", "scancode": RETURN_SCANCODE},
        {"kind": "key_up", "scancode": RETURN_SCANCODE}])
    if not answer.get("ok"):
        raise Failure(f"the line {line} was answered {answer}")


def wait_chat(name, client, wanted):
    """Waits until a machine's room shows every line wanted."""
    deadline = time.monotonic() + LINE_TIMEOUT
    chat = []
    while time.monotonic() < deadline:
        chat = client.request("room").get("chat") or []
        if all(any(line in shown for shown in chat) for line in wanted):
            return
        time.sleep(0.1)
    raise Failure(f"{name}'s room never showed {wanted}: {chat}")


def play(host, guest, checksum):
    """Asks for the reports, plays the match past LAST_TICK and quits both games."""
    games = [host, guest]
    with clients_of(*games) as clients:
        for client in clients:
            wait_screen(client, "mp_battleroom")
        type_in_room(clients[1], ".crcreport")
        for game, client in zip(games, clients):
            wait_chat(game.name, client, [
                f"{ARCHIVE} {checksum}", "Hoster: Open Annihilation", "Visitor: Open Annihilation"])
        start_match(*clients)
        deadline = time.monotonic() + MATCH_TIMEOUT
        ticks = [0, 0]
        while min(ticks) < LAST_TICK:
            if time.monotonic() > deadline:
                raise Failure(f"the match reached ticks {ticks} in {MATCH_TIMEOUT} s")
            for game in games:
                game.drain()
            shown = [client.request("screen") for client in clients]
            if "main_menu" in [screen.get("screen") for screen in shown]:
                raise Failure(f"the match returned to the menu at ticks {ticks}")
            ticks = [screen.get("tick") or 0 for screen in shown]
            time.sleep(0.2)
        for client in clients:
            client.request("quit")
    for game in games:
        game.wait_end()


def check(native, game_dir, workdir):
    """Plays the game; raises Failure when a machine saw something else. Returns what each said."""
    checksum = archive_checksum(game_dir)
    mod = workdir / "ridge-unit-checks"
    mod.mkdir()
    (mod / "oamod.yaml").write_text(PROFILE, encoding="utf-8")
    evidence = [f"both rooms showed both players' {ARCHIVE} {checksum}"]
    with native_check.stopped_at_end() as games:
        port = free_port()
        host = Game(native, game_dir, workdir, "host", [
            "--mod-dir", str(mod), "--dplay-port", str(port), "--host", "--player-name", "Hoster",
            "--game-name", GAME_NAME])
        games.append(host)
        host.wait_for(ROOM + "Hoster")
        guest = Game(native, game_dir, workdir, "guest", [
            "--mod-dir", str(mod), "--dplay-port", str(port), "--join", ADDRESS,
            "--player-name", "Visitor"])
        games.append(guest)
        guest.wait_for(ROOM + "Visitor")
        play(host, guest, checksum)
        for game in games:
            found = game.found(UNIT_CHECKS)
            if len(found) != 1:
                raise Failure(f"{game.name} wrote {len(found)} unit checks lines")
            sent, applied, _, digests, compared, differing = map(int, found[0].groups())
            if (sent, applied, digests, differing) != (1, 1, 3, 0) or compared < 2:
                raise Failure(f"{game.name}: {found[0].group(0)}")
            evidence.append(f"{game.name}: {found[0].group(0)}")
    return evidence


def main():
    args = native_check.arguments(__doc__)
    with tempfile.TemporaryDirectory(prefix="native-net-unit-checks-", dir=args.scratch_root) as scratch:
        evidence = check(args.native, args.game_dir, Path(scratch))
    for line in evidence:
        print(line)
    print("net unit checks: a host and a guest, each a program of its own, showed each other's "
          "version reports, stood each other's commanders and agreed on every unit digest")


if __name__ == "__main__":
    native_check.run(main, "net unit checks")
