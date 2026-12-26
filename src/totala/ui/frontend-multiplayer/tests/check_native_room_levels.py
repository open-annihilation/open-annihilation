#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Press Mem on a guest's computer from both ends of a TCP/IP room."""

from contextlib import ExitStack
from pathlib import Path
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "tools"))
from check_native_automation import click_control
from check_native_net_brain import write_brain
import check_native_room_enhanced as room


def wait_level(client, player, level, installed=False):
    """Wait for the guest's computer to show an editable difficulty."""
    deadline = time.monotonic() + 30
    while time.monotonic() < deadline:
        cell = room.control_named(client, "MEM2")
        seat = room.control_named(client, "oa.brain-seat.2")
        if cell and cell.get("enabled") and cell.get("text") == level:
            if installed and seat and seat.get("text") == f"Built-in · {level}":
                return
            if not installed and not seat:
                return
        time.sleep(0.05)
    raise RuntimeError(f"{player} expected {level}, saw {cell}, {seat}: {room.room_picture(client)}")


def check(native, game_dir, work, installed):
    """The guest adds a built-in computer. Each click must reach both rooms."""
    port = room.free_port()
    if installed:
        write_brain(work / "guest-user")
    with ExitStack() as exits:
        host = room.host_game(native, game_dir, work, "host", port)
        exits.callback(host.stop)
        host.wait_for(room.ROOM + "Hoster")
        guest = room.joiner_game(native, game_dir, work, "guest", port, "Visitor", [])
        exits.callback(guest.stop)
        guest.wait_for(room.ROOM + "Visitor")
        owner = room.open_client(guest)
        exits.callback(owner.close)
        viewer = room.open_client(host)
        exits.callback(viewer.close)
        screen = "mp_battleroom"
        room.wait_enabled(owner, "PLAYER2", screen)
        click_control(owner, "PLAYER2", screen)
        for actor, level in ((None, "Hard"), (viewer, "Easy"), (viewer, "Medium"), (owner, "Hard")):
            if actor:
                click_control(actor, "MEM2", screen)
            wait_level(owner, "guest", level, installed)
            wait_level(viewer, "host", level)
            who = "host" if actor is viewer else "guest"
            action = f"{who} pressed Mem" if actor else "guest seated computer"
            print(f"brain installed={installed}, {action}, both show {level}", flush=True)


if __name__ == "__main__":
    for brains in (False, True):
        with tempfile.TemporaryDirectory(prefix="room-levels-") as folder:
            check(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), Path(folder), brains)
