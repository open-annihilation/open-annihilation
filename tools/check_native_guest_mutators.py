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
import argparse
import os
from pathlib import Path
import queue
import shlex
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time

import native_offline

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through; empty runs it directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))
ADDRESS = "127.0.0.1"
HOST_BIND_ADDRESS = "0.0.0.0"
# Seconds the guest may take to join and finish its check.
GUEST_TIMEOUT = 300
# The line the host prints once its battle room is up.
HOST_ROOM = 'multiplayer: in the battle room of "Open Room" as '
# Seconds the host may take to open its room.
HOST_TIMEOUT = 120


class GuestMutatorsFailure(Exception):
    """A behaviour that differs from the expected one."""


def free_port():
    """Returns a free UDP port using the native host's wildcard bind."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        probe.bind((HOST_BIND_ADDRESS, 0))
        return probe.getsockname()[1]


class Game:
    """One running game, whose output the check keeps line by line."""

    def __init__(self, native, game_dir, workdir, name, arguments):
        self.name = name
        self.lines = []
        self._queue = queue.Queue()
        environment = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                           SDL_RENDER_DRIVER="software")
        folder = workdir / name
        folder.mkdir(parents=True, exist_ok=True)
        self.folder = folder
        preferences = folder / f"{name}.conf"
        preferences.write_text(native_offline.preferences_text(), encoding="utf-8")
        command = [*RUNNER, str(native), "--game-dir", str(game_dir), "--mute", "--skip-intro",
                   "--preferences-file", str(preferences),
                   "--user-folder", str(folder / "Open Annihilation"),
                   "--data-dir", str(folder / "data"), *arguments]
        self.process = subprocess.Popen(
            command, cwd=folder, env=environment, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True, errors="replace")
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.process.stdout:
            self._queue.put(line.rstrip("\n"))
        self._queue.put(None)

    def drain(self):
        """Takes every line printed so far."""
        while True:
            try:
                line = self._queue.get_nowait()
            except queue.Empty:
                return
            if line is not None:
                self.lines.append(line)

    def wait_for(self, prefix, timeout):
        """Waits for a line that starts with the prefix."""
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self.drain()
            if any(line.startswith(prefix) for line in self.lines):
                return
            if self.process.poll() is not None:
                self.drain()
                raise GuestMutatorsFailure(f"{self.name} ended before: {prefix}")
            time.sleep(0.1)
        raise GuestMutatorsFailure(f"{self.name} never printed: {prefix}")

    def wait_end(self, timeout):
        """Waits for the game to end by itself and returns its status."""
        try:
            status = self.process.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            self.stop()
            raise GuestMutatorsFailure(f"{self.name} did not end within {timeout} s") from None
        time.sleep(0.2)
        self.drain()
        return status

    def stop(self):
        """Ends the game if it still runs."""
        if self.process.poll() is None:
            self.process.kill()
            self.process.wait()

    def output(self):
        """What the game printed, each line under its name."""
        self.drain()
        return "".join(f"{self.name}: {line}\n" for line in self.lines)


def check(native, game_dir, workdir, pictures):
    """Runs the host and the guest; raises GuestMutatorsFailure when the guest's check fails."""
    port = free_port()
    host = Game(native, game_dir, workdir, "host",
                ["--dplay-port", str(port), "--host", "--player-name", "Hoster",
                 "--game-name", "Open Room"])
    guest = None
    try:
        host.wait_for(HOST_ROOM, HOST_TIMEOUT)
        guest = Game(native, game_dir, workdir, "guest",
                     ["--dplay-port", str(port), "--join", ADDRESS, "--player-name", "Guest",
                      "--check-guest-mutators"])
        status = guest.wait_end(GUEST_TIMEOUT)
        for line in guest.lines:
            if line.startswith("guest mutators check: ") and " wrote " not in line:
                print(line)
        if pictures is not None:
            pictures.mkdir(parents=True, exist_ok=True)
            for picture in sorted(guest.folder.glob("guest-mutators-*.png")):
                shutil.copy2(picture, pictures / picture.name)
        if status != 0:
            raise GuestMutatorsFailure(f"the guest's check ended with {status}")
    except GuestMutatorsFailure:
        sys.stderr.write(host.output())
        if guest is not None:
            sys.stderr.write(guest.output())
        raise
    finally:
        if guest is not None:
            guest.stop()
        host.stop()


def main():
    """Runs the guest Mutators check."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--scratch-root", type=Path, required=True)
    parser.add_argument("--pictures", type=Path, help="a folder that keeps the guest's pictures")
    args = parser.parse_args()
    args.scratch_root.mkdir(parents=True, exist_ok=True)
    pictures = args.pictures.resolve() if args.pictures is not None else None
    with tempfile.TemporaryDirectory(prefix="guest-mutators-",
                                     dir=args.scratch_root.resolve()) as scratch:
        try:
            check(args.native.resolve(), args.game_dir.resolve(), Path(scratch), pictures)
        except GuestMutatorsFailure as failure:
            print(f"native-net-guest-mutators: {failure}", file=sys.stderr)
            return 1
    print("native-net-guest-mutators: the guest's Mutators meets no control of the room nor the "
          "Enhanced Mode switch, in the 3.1c room and in rooms laid out as mods lay theirs out")
    return 0


if __name__ == "__main__":
    sys.exit(main())
