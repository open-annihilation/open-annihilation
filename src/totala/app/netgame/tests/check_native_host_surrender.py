#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Both players move the view, then the host changes an alliance and surrenders through F2."""

import argparse
from contextlib import ExitStack
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "tools"))
import check_native_room_keys as room


def play(args, work, games):
    """Starts two games on loopback with the room check's 640x480 window."""
    port = str(room.free_port())

    def player(name, *options, extra=()):
        """Joins the room and keeps this game running until the result is in."""
        process, client = room.launch(
            args.native, args.game_dir, work, name,
            ["--dplay-port", port, "--player-name", name, "--game-name", "Open Room",
             "--map", "Greenhaven", "--mapping", "unmapped", *options],
            extra=extra,
        )
        games.callback(room.stop, process)
        room.wait_screen(client, "mp_battleroom")
        return client

    # Only the host uses right-click orders, leaving the left button for the view.
    host = player("Hoster", "--host", extra=[("Total Annihilation|Interface Type", "1")])
    guest = player("Visitor", "--join", room.ADDRESS)
    for client in (guest, host):
        ready = room.wait_own_ready(client, room.STEP_TIMEOUT)["name"]
        room.click_named(client, ready)
        room.wait_checked(client, ready, room.STEP_TIMEOUT)
    room.wait_enabled(host, "START", room.START_WAIT)
    room.click_named(host, "START")
    for client in (host, guest):
        room.wait_screen(client, "match")

    def expect(name):
        """Checks which panel took the last press."""
        tree = room.tree_of(host)
        room.require(
            room.leaf_named(tree, name) is not None,
            f"expected {name}, host shows {room.sample_names(tree)}",
        )

    def click(x, y, client=host, button="left"):
        """Presses and releases at the same window pixel."""
        client.call("ui.drag", {"x0": x, "y0": y, "x1": x, "y1": y,
                                "space": "window", "button": button})

    def camera(client):
        """The map pixel at the top left of the battlefield."""
        place = room.body_of(client.call("camera.get"))
        return place["x"], place["z"]

    # With nothing selected the guest's order button does nothing on open
    # ground. Each player's other button must take the view to the same spot.
    target = (3888, 3954)  # Greenhaven at (64, 65) in a 640x480 window
    for client, button in ((host, "left"), (guest, "right")):
        start = camera(client)
        room.require(start != target, f"already at the minimap target {target}")
        if client is guest:
            click(64, 65, guest, "left")
            room.require(camera(guest) == start, "the guest's order button moved the view")
        click(64, 65, client, button)
        after = camera(client)
        room.require(
            after == target, f"{button} minimap click: {start} to {after}, expected {target}"
        )
        print(f"native-net-host-surrender: {button} minimap click: {start} to {after}")

    # F2 dismisses the bar itself. After Allies closes, the same key must
    # open the game menu on the first press.
    room.press(host, "Tab")
    expect("ALLIES")
    room.press(host, "F2")
    tree = room.tree_of(host)
    room.require(
        not room.leaf_named(tree, "ALLIES") and not room.leaf_named(tree, "EXIT"),
        f"F2 over the tab menu left {room.sample_names(tree)}",
    )
    room.press(host, "Tab")
    expect("ALLIES")
    click(320, 462)  # Allies
    expect("LIVEALLY1")
    click(404, 152)  # second player's alliance
    click(367, 420)  # OK
    room.press(host, "F2")
    expect("EXIT")
    click(60, 373)  # Exit
    expect("EXITGAME")
    click(384, 190)  # Surrender
    expect("CHOICE1")
    click(311, 254)  # Yes
    room.wait_screen(host, "main_menu")
    room.wait_screen(guest, "campaign_end")
    events = room.body_of(guest.call("events.read"))["events"]
    room.require(
        any(e["event"] == "alliance" and e["from"] == "Hoster" and e["allied"] for e in events),
        "the guest did not see the host's alliance",
    )
    ended = [e for e in events if e["event"] == "match" and e["change"] == "ended"]
    room.require(len(ended) == 1, f"guest match endings: {ended}")
    results = {p["name"]: p["outcome"] for p in ended[0]["results"]}
    room.require(results == {"Hoster": "left", "Visitor": "won"}, f"guest results: {results}")
    print("native-net-host-surrender: Allies, OK, F2, Exit, Surrender, Yes", results)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", required=True, type=Path)
    parser.add_argument("--game-dir", required=True, type=Path)
    parser.add_argument("--scratch-root", required=True, type=Path)
    args = parser.parse_args()
    args.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.scratch_root) as work, ExitStack() as games:
        play(args, work, games)
