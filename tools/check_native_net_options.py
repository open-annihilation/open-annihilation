#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check hosting and joining a network game from the command line, end to end.

Each game runs as a program of its own through its main loop on the dummy SDL
drivers, over 127.0.0.1, at a DirectPlay port of the check's own
(--dplay-port), so the check runs beside anything else on this machine:

- a host started with --host, --player-name and --game-name reaches its
  battle room;
- a joiner started with --join and --player-name joins it: both battle rooms
  list both players by the names given;
- with a game hosted with --game-password, a joiner that sends the wrong
  password is refused with the notice the game list shows ("You did not have
  the correct password"), and one that sends the right password and names
  the game with --game-name joins it.

The joiners' preferences hold a TCP/IP address and a player's name of their
own, which the run must leave as they were.
"""
from pathlib import Path
import tempfile

import native_check
from native_offline import Failure, preferences_text
from native_room import ADDRESS, free_port, Game, preferences_file

# Frames a joiner runs before it ends by itself: enough to join and hear the
# host many times over, or to be refused.
JOIN_FRAMES = "900"
# The address and name a joiner's preferences hold before the run.
STORED_ADDRESS = "192.0.2.7"
STORED_NAME = "Stored"
PREFERENCES = (preferences_text() +
               f'"multiplayer|tcpaddr" "{STORED_ADDRESS}"\n'
               f'"Total Annihilation|Nickname" "{STORED_NAME}"\n')


def joiner(native, game_dir, workdir, name, port, arguments):
    """Starts a joiner whose preferences hold an address and a name of their own."""
    preferences_file(workdir, name).write_text(PREFERENCES, encoding="utf-8")
    return Game(native, game_dir, workdir, name,
                ["--dplay-port", str(port), "--join", ADDRESS, "--frames", JOIN_FRAMES, *arguments],
                served=False, skip_intro=False)


def check_preferences_kept(game):
    """Raises Failure when a joiner's run changed the address or name its preferences held."""
    text = game.preferences.read_text(encoding="utf-8", errors="replace")
    for key, value in (("multiplayer|tcpaddr", STORED_ADDRESS),
                       ("Total Annihilation|Nickname", STORED_NAME)):
        if f'"{key}" "{value}"' not in text:
            raise Failure(f"{game.name}'s preferences no longer hold {key} {value}")


def check(native, game_dir, workdir):
    """Hosts and joins both games; raises Failure when a game differs."""
    with native_check.stopped_at_end() as games:
        port = free_port()
        host = Game(native, game_dir, workdir, "open-host",
                    ["--dplay-port", str(port), "--host", "--player-name", "Hoster",
                     "--game-name", "Open Room"], served=False, skip_intro=False)
        games.append(host)
        host.wait_for('multiplayer: in the battle room of "Open Room" as Hoster')
        visitor = joiner(native, game_dir, workdir, "open-joiner", port,
                         ["--player-name", "Visitor"])
        games.append(visitor)
        visitor.wait_for('multiplayer: in the battle room of "Open Room" as Visitor')
        visitor.wait_for("multiplayer: battle room players: Visitor, Hoster")
        host.wait_for("multiplayer: battle room players: Hoster, Visitor")
        visitor.wait_end()
        check_preferences_kept(visitor)
        host.stop()

        port = free_port()
        keeper = Game(native, game_dir, workdir, "locked-host",
                      ["--dplay-port", str(port), "--host", "--player-name", "Keeper",
                       "--game-name", "Locked Room", "--game-password", "secret"],
                      served=False, skip_intro=False)
        games.append(keeper)
        keeper.wait_for('multiplayer: in the battle room of "Locked Room" as Keeper')
        guesser = joiner(native, game_dir, workdir, "wrong-password", port,
                         ["--player-name", "Guesser", "--game-password", "wrong"])
        games.append(guesser)
        guesser.wait_for(f"multiplayer: could not join {ADDRESS}: "
                         "You did not have the correct password")
        guesser.wait_end()
        friend = joiner(native, game_dir, workdir, "right-password", port,
                        ["--player-name", "Friend", "--game-name", "Locked Room",
                         "--game-password", "secret"])
        games.append(friend)
        friend.wait_for('multiplayer: in the battle room of "Locked Room" as Friend')
        friend.wait_for("multiplayer: battle room players: Friend, Keeper")
        keeper.wait_for("multiplayer: battle room players: Keeper, Friend")
        friend.wait_end()
        check_preferences_kept(friend)
        if any("Guesser" in line for line in keeper.lines):
            raise Failure("the locked game's host seated the joiner with the wrong password")
    print("net options check: --host reached the battle room, --join joined it by address with "
          "both names listed on both machines, a wrong --game-password was refused and the right "
          "one joined the game --game-name named; the joiners' preferences kept their address "
          "and name")


def main():
    args = native_check.arguments(__doc__)
    with tempfile.TemporaryDirectory(prefix="native-net-options-", dir=args.scratch_root) as scratch:
        check(args.native, args.game_dir, Path(scratch))


if __name__ == "__main__":
    native_check.run(main, "net options check")
