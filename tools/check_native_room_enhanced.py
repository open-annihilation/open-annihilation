#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check the battle room's Enhanced Mode on three programs.

Each game runs as a program of its own through its main loop on the dummy SDL
drivers, over 127.0.0.1, at a DirectPlay port of the check's own
(--dplay-port), driven through the automation endpoint.

1. A host with Enhanced Mode on in its Settings, so its switch starts on, and
   two guests, one with Enhanced Mode on in its Settings and one with it off.
   Every machine plays Revision 1 and posts "*** Enhanced Mode: Revision 1."
   once, written whole to its log; the host's switch reads "Enhanced Mode ·
   Revision 1" and each guest's is read-only. START waits until every hash
   matches, the match plays past the integrity report with one game-data
   digest on all three, and both guests' recordings (--net-record) carry the
   Enhanced Mode sector of Revision 1, the same as a skirmish played with
   Enhanced Mode on.
2. A second room: a host with the switch on and one guest play Revision 1.
   A guest started with --presence-without-enhanced-mode, which sends no
   revision as Open Annihilation 0.9.2 does, joins: the room goes Off and
   both machines post "*** Enhanced Mode is off: Older's game doesn't have
   it." once, whichever of the host's record and Older's reaches the guest
   first, and neither posts "*** Enhanced Mode: Off." besides. It leaves,
   and the room returns to Revision 1 with one line. It joins again, and
   START plays Off: the match passes the integrity report on all three and
   the guest's recording has no Enhanced Mode sector.

A game's automation endpoint answers a new client busy until it has seen the
check's last one go, so hello is tried again for a few seconds.

The scratch folder is removed whatever happens, so a second run starts as the
first did.
"""
from pathlib import Path
import tempfile
import time

import native_check
from native_offline import Failure
from native_recording import enhanced_sectors
# Other checks take the names this one does not use from here.
from native_room import (ADDRESS, click_ready, clients_of, control_named, free_port, Game,  # noqa: F401
                         LINE_TIMEOUT, MATCH_TIMEOUT, open_client, play_match, room_picture, RUNNER,
                         same_integrity, wait_enabled)

PLAYS = "multiplayer: Enhanced Mode: the room plays "
REVISION_LINE = "*** Enhanced Mode: Revision 1."
OFF_LINE = "*** Enhanced Mode is off: Older's game doesn't have it."
# The line for an Off no seat explains. A room Older turns Off never posts it.
PLAIN_OFF_LINE = "*** Enhanced Mode: Off."
ROOM = 'multiplayer: in the battle room of "Open Room" as '


def host_game(native, game_dir, workdir, name, port):
    """Starts a host whose Settings turn Enhanced Mode on."""
    return Game(native, game_dir, workdir, name,
                ["--dplay-port", str(port), "--host", "--player-name", "Hoster",
                 "--game-name", "Open Room", "--enhanced-mode"])


def joiner_game(native, game_dir, workdir, name, port, player, extra):
    """Starts a joiner that stays until the check quits it."""
    return Game(native, game_dir, workdir, name,
                ["--dplay-port", str(port), "--join", ADDRESS, "--player-name", player, *extra])


def plays(game):
    """Returns the last revision the room said this machine plays, or None."""
    game.drain()
    found = [line[len(PLAYS):] for line in game.lines if line.startswith(PLAYS)]
    return found[-1] if found else None


def wait_switch(game, text, enabled):
    """Waits until the game's Enhanced Mode switch reads `text`, enabled or read-only."""
    seen = None
    with clients_of(game) as (client,):
        deadline = time.monotonic() + LINE_TIMEOUT
        while time.monotonic() < deadline:
            control = control_named(client, "oa.enhanced-mode")
            if control is not None:
                seen = (control.get("text"), bool(control.get("enabled")))
                if seen == (text, enabled):
                    return
            time.sleep(0.1)
    raise Failure(
        f"{game.name}'s switch reads {seen}, not {(text, enabled)}")


def wait_file(game, path):
    """Waits for a recording the game wrote."""
    deadline = time.monotonic() + LINE_TIMEOUT
    while time.monotonic() < deadline and not path.is_file():
        time.sleep(0.2)
    if not path.is_file():
        raise Failure(f"{game.name} wrote no recording at {path.name}")


def revision_one_sector(native, game_dir, workdir):
    """The Enhanced Mode sector a skirmish played with Enhanced Mode on records."""
    recording = workdir / "skirmish-revision.tad"
    native_check.play(
        native, game_dir, workdir, "skirmish", "--headless-check", "--enhanced-mode", "--give-orders",
        "--match-ticks", 60, "--record-game", recording, "--user-folder", workdir / "skirmish-user",
        timeout=600)
    if not recording.is_file():
        raise Failure("the Enhanced Mode skirmish was not recorded")
    sectors = enhanced_sectors(recording)
    if len(sectors) != 1 or sectors[0][0] != 1:
        raise Failure(f"the Enhanced Mode skirmish recorded {sectors}")
    return sectors[0]


def check(native, game_dir, workdir):
    """Runs both rooms; raises Failure when a game differs.

    Returns the lines the success report prints.
    """
    evidence = []
    with native_check.stopped_at_end() as games:
        expected = revision_one_sector(native, game_dir, workdir)
        evidence.append(f"Enhanced Mode skirmish sector: revision {expected[0]}, "
                        f"features 0x{expected[1]:x}, needs 0x{expected[2]:06x}")

        # 1. Settings On and Off on the guests: every machine plays Revision 1.
        port = free_port()
        host = host_game(native, game_dir, workdir, "host", port)
        games.append(host)
        host.wait_for(ROOM + "Hoster")
        host.wait_for(PLAYS + "Revision 1")
        recordings = {}
        guests = []
        for name, player, extra in (
            ("guest-on", "Visitor", ["--enhanced-mode"]),
            ("guest-off", "Ridge", ["--no-enhanced-mode"]),
        ):
            recordings[name] = workdir / f"{name}.tad"
            guest = joiner_game(native, game_dir, workdir, name, port, player,
                                [*extra, "--net-record", str(recordings[name])])
            games.append(guest)
            guests.append(guest)
            guest.wait_for(ROOM + player)
            guest.wait_for(PLAYS + "Revision 1")
        wait_switch(host, "Enhanced Mode · Revision 1", True)
        for guest in guests:
            wait_switch(guest, "Enhanced Mode · Revision 1", False)
        for game in (host, *guests):
            if game.count(REVISION_LINE) != 1:
                raise Failure(
                    f"{game.name} wrote {REVISION_LINE!r} {game.count(REVISION_LINE)} times")
            evidence.append(f"{game.name}: {REVISION_LINE} (once); {PLAYS}{plays(game)}")
        play_match(host, *guests)
        digest = same_integrity(host, *guests)
        evidence.append(f"multiplayer: integrity game data {digest} on all three")
        for game in (host, *guests):
            if plays(game) != "Revision 1":
                raise Failure(f"{game.name} played {plays(game)}, not Revision 1")
        for guest in guests:
            wait_file(guest, recordings[guest.name])
            sectors = enhanced_sectors(recordings[guest.name])
            if sectors != [expected]:
                raise Failure(
                    f"{guest.name}'s recording holds {sectors}, not Revision 1's {expected}")
            evidence.append(f"{guest.name}'s recording: revision {sectors[0][0]}, "
                            f"features 0x{sectors[0][1]:x}, needs 0x{sectors[0][2]:06x}")

        # 2. An older build turns the room Off, and its leaving brings it back.
        port = free_port()
        host = host_game(native, game_dir, workdir, "second-host", port)
        games.append(host)
        host.wait_for(ROOM + "Hoster")
        host.wait_for(PLAYS + "Revision 1")
        recording = workdir / "second-guest.tad"
        guest = joiner_game(native, game_dir, workdir, "second-guest", port, "Visitor",
                            ["--net-record", str(recording)])
        games.append(guest)
        guest.wait_for(ROOM + "Visitor")
        guest.wait_for(PLAYS + "Revision 1")
        older = joiner_game(native, game_dir, workdir, "older", port, "Older",
                            ["--presence-without-enhanced-mode"])
        games.append(older)
        older.wait_for(ROOM + "Older")
        for game in (host, guest):
            game.wait_until("the room Off for Older", lambda lines: OFF_LINE in lines)
            game.wait_until("Off", lambda lines: [
                line for line in lines if line.startswith(PLAYS)][-1] == PLAYS + "Off")
            if game.count(OFF_LINE) != 1:
                raise Failure(
                    f"{game.name} wrote {OFF_LINE!r} {game.count(OFF_LINE)} times")
            evidence.append(f"{game.name}: {OFF_LINE} (once); {PLAYS}{plays(game)}")
        wait_switch(host, "Enhanced Mode · off", True)
        before = {game.name: game.count(REVISION_LINE) for game in (host, guest)}
        with clients_of(older) as (client,):
            client.request("quit")
        older.wait_end()
        for game in (host, guest):
            game.wait_until("Revision 1 again", lambda lines, seen=before[game.name]:
                            lines.count(REVISION_LINE) > seen)
        time.sleep(2)
        for game in (host, guest):
            added = game.count(REVISION_LINE) - before[game.name]
            if added != 1 or plays(game) != "Revision 1":
                raise Failure(
                    f"{game.name} wrote {added} revision lines as Older left and plays "
                    f"{plays(game)}")
            evidence.append(f"{game.name}: {REVISION_LINE} (once, as Older left); "
                            f"{PLAYS}{plays(game)}")
        wait_switch(host, "Enhanced Mode · Revision 1", True)
        older = joiner_game(native, game_dir, workdir, "older-again", port, "Older",
                            ["--presence-without-enhanced-mode"])
        games.append(older)
        older.wait_for(ROOM + "Older")
        for game in (host, guest):
            game.wait_until("the room Off for Older again",
                            lambda lines: lines.count(OFF_LINE) == 2)
        play_match(host, guest, older)
        digest = same_integrity(host, guest, older)
        evidence.append(f"multiplayer: integrity game data {digest} on all three, Off")
        for game in (host, guest, older):
            if plays(game) != "Off":
                raise Failure(f"{game.name} played {plays(game)}, not Off")
        # Each time Older turned the room Off, the line named Older and no
        # other line said so, whichever record reached the guest first.
        for game in (host, guest):
            if game.count(PLAIN_OFF_LINE) != 0:
                raise Failure(
                    f"{game.name} wrote {PLAIN_OFF_LINE!r} {game.count(PLAIN_OFF_LINE)} times "
                    f"besides naming Older")
        evidence.append(f"second-host and second-guest: never {PLAIN_OFF_LINE}")
        wait_file(guest, recording)
        sectors = enhanced_sectors(recording)
        if sectors:
            raise Failure(f"the Off match recorded Enhanced Mode sectors {sectors}")
        evidence.append("second-guest's recording: no Enhanced Mode sector")
    return evidence


def main():
    args = native_check.arguments(__doc__)
    with tempfile.TemporaryDirectory(prefix="native-net-room-enhanced-",
                                     dir=args.scratch_root) as scratch:
        evidence = check(args.native, args.game_dir, Path(scratch))
    for line in evidence:
        print(line)
    print("room enhanced check: a host with the switch on and guests whose own settings were "
          "on and off all played Revision 1, posted its line once, started once every hash "
          "matched and recorded Revision 1's sector; a guest that sends no revision turned "
          "the room Off with a line naming it, its leaving brought Revision 1 back with one "
          "line, and the room it sat in played Off")


if __name__ == "__main__":
    native_check.run(main, "room enhanced check")
