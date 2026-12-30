#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check a guest's Mutators in the battle room on two programs.

Each game runs as a program of its own through its main loop on the dummy SDL
drivers, over 127.0.0.1, at a DirectPlay port of the check's own
(--dplay-port). The host hosts a room (--host) and stays in it. The guest
joins it (--join) and runs --check-guest-mutators, which checks the guest's
Mutators button left of the Enhanced Mode switch, both grayed with their
lamps out, and, with the room's own controls moved where Total Mayhem's and TA Zero's GUIs put them, meeting no
control of the room nor the Enhanced Mode switch, inside the room, and back
beside the switch once the controls return. The guest must end with status 0.
Its pictures, guest-mutators-<state>-<w>x<h>.png, are copied to --pictures
when that is given.
"""
from pathlib import Path
import shutil
import tempfile

import native_check
from native_room import ADDRESS, free_port, Game

# Seconds the guest may take to join and finish its check.
GUEST_TIMEOUT = 300
# The line the host prints once its battle room is up.
HOST_ROOM = 'multiplayer: in the battle room of "Open Room" as '


def check(native, game_dir, workdir, pictures):
    """Runs the host and the guest; raises Failure when the guest's check fails."""
    port = free_port()
    with native_check.stopped_at_end() as games:
        host = Game(native, game_dir, workdir / "host", "host",
                    ["--dplay-port", str(port), "--host", "--player-name", "Hoster",
                     "--game-name", "Open Room"], served=False)
        games.append(host)
        host.wait_until(HOST_ROOM, lambda lines: any(line.startswith(HOST_ROOM) for line in lines))
        guest = Game(native, game_dir, workdir / "guest", "guest",
                     ["--dplay-port", str(port), "--join", ADDRESS, "--player-name", "Guest",
                      "--check-guest-mutators"], served=False, timeout=GUEST_TIMEOUT)
        games.append(guest)
        try:
            guest.wait_end()
        finally:
            for line in guest.lines:
                if line.startswith("guest mutators check: ") and " wrote " not in line:
                    print(line)
            if pictures is not None:
                pictures.mkdir(parents=True, exist_ok=True)
                for picture in sorted((workdir / "guest").glob("guest-mutators-*.png")):
                    shutil.copy2(picture, pictures / picture.name)


def main():
    """Runs the guest Mutators check."""
    args = native_check.arguments(
        __doc__, pictures={"type": Path, "help": "a folder that keeps the guest's pictures"})
    with tempfile.TemporaryDirectory(prefix="guest-mutators-", dir=args.scratch_root) as scratch:
        check(args.native, args.game_dir, Path(scratch), args.pictures)
    print("native-net-guest-mutators: the guest's Mutators meets no control of the room nor the "
          "Enhanced Mode switch, in the 3.1c room and in rooms laid out as mods lay theirs out")


if __name__ == "__main__":
    native_check.run(main, "native-net-guest-mutators")
