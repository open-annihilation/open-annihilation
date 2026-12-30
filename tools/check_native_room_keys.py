#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Keys in a hosted room, from a host and a joiner.

Both games run on the dummy SDL drivers, started with --mcp, in a 640x480
window. The host opens a TCP/IP room and the joiner enters it. By ui.key
alone the joiner picks a side and a colour, then gets ready, and the host
gets ready and starts. Ready is last because it locks the side and the
colour. Another launch, the host alone, sets the player's own repeat delay
and rate, and a held Right steps the Metal slider at that rate. Each launch
writes its preferences, log folder and user folder at the start, so a
second run of this script finds nothing the first one left.
Update checks stay off, so the game does not contact a catalogue.
"""

from pathlib import Path
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src/totala/app/mcp/tests"))
import native_offline  # noqa: E402
import mcp_client  # noqa: E402
from mcp_client import (  # noqa: E402,F401
    Failure, body_of, leaves, press, require, sample_names, screen_name, tree_of)
from native_check import free_port  # noqa: E402

ADDRESS = "127.0.0.1"
STEP_TIMEOUT = 45
ROOM_WAIT_MS = 150000
START_WAIT = 150
# The held-key launch: the player's own repeat, 300 ms before the first
# repeat and then ten a second, and how long Right is held, in seconds.
REPEAT_DELAY_MS = 300
REPEAT_RATE = 10
HOLD = 1.0


def focused_name(client):
    """The control ui.screen names as focused."""
    body = client.tool("ui.screen")
    return body.get("focused")


def leaf_named(tree, name):
    """The leaf of that name, or None."""
    for leaf in leaves(tree):
        if leaf.get("name") == name:
            return leaf
    return None


def shown_value(leaf):
    """The value a control shows, or its text when it has no value phrase."""
    text = leaf.get("value_text")
    if isinstance(text, str) and text:
        return text
    return str(leaf.get("text") or "")


def wait_value(client, name, before, timeout):
    """Polls until a control shows a new value and still has the focus.

    A joiner's side and colour are applied when the host answers, which is
    a later frame than the key.
    """
    deadline = time.monotonic() + timeout
    last = before
    while time.monotonic() < deadline:
        focus = focused_name(client)
        require(focus == name, f"{name} lost the focus to {focus!r}")
        leaf = leaf_named(tree_of(client), name) or {}
        last = shown_value(leaf)
        if last != before:
            return last
        time.sleep(0.05)
    raise Failure(f"{name} stayed {before!r}")


def wait_checked(client, name, timeout):
    """Polls until a control is checked."""
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        last = leaf_named(tree_of(client), name) or {}
        if last.get("checked") is True:
            return
        time.sleep(0.05)
    raise Failure(f"{name} is not checked: {last}")


def tab_to(client, wanted):
    """Tabs until that control is focused, stepping past an overlay's control."""
    for _ in range(64):
        name = focused_name(client)
        if name == wanted:
            return
        press(client, "Tab")
    raise Failure(f"Tab never reached {wanted}; focus is {focused_name(client)!r}")


def wait_screen(client, name):
    """Waits until that screen is shown, as long as a room may take."""
    mcp_client.wait_screen(client, name, wait_ms=ROOM_WAIT_MS)


def wait_enabled(client, name, timeout):
    """Polls until a control is enabled. Returns its leaf."""
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        tree = tree_of(client)
        leaf = leaf_named(tree, name)
        last = leaf
        if leaf is not None and leaf.get("enabled"):
            return leaf
        time.sleep(0.05)
    shown = None
    if last is not None:
        shown = {key: last.get(key) for key in ("name", "enabled", "visible", "text")}
    visible = sample_names(tree_of(client))
    raise Failure(f"{name} did not enable; last {shown}; controls: {visible}")


def own_ready(tree):
    """The player's own Ready, the one enabled control of that name."""
    found = None
    for leaf in leaves(tree):
        name = str(leaf.get("name") or "")
        ready = (
            len(name) == 6
            and name.startswith("READY")
            and name[-1].isdigit()
            and leaf.get("enabled")
        )
        if ready:
            if found is not None:
                raise Failure(
                    f"two Ready controls are enabled: {found.get('name')} and {name}"
                )
            found = leaf
    return found


def wait_own_ready(client, timeout):
    """Polls until the player's own Ready is enabled."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        found = own_ready(tree_of(client))
        if found is not None:
            return found
        time.sleep(0.05)
    tree = tree_of(client)
    raise Failure(f"no Ready was enabled; controls: {sample_names(tree)}")


def launch(native, game_dir, workdir, label, arguments, address="192.0.2.7", extra=()):
    """Starts one game from a fresh preferences file and returns its process and its client.

    `extra` holds more preference rows, as (key, value) pairs.
    """
    stored = native_offline.preferences_text(
        ("multiplayer|tcpaddr", address),
        ("open-annihilation.access.always-show-focus", "0"), *extra)
    client = mcp_client.start(native, game_dir, workdir, "native-room-keys", "--resolution", "640x480", *arguments,
                              preferences=stored, label=f"{label}-", timeout=180, step_timeout=STEP_TIMEOUT)
    return client.process, client


def stop(process):
    """Ends a game that is still running."""
    if process.poll() is None:
        process.kill()
        try:
            process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            pass


def host_room(native, game_dir, workdir, label, *arguments, port=None, extra=()):
    """Starts a game that hosts a room, waits until the room is shown and returns the game's client."""
    _process, client = launch(
        native, game_dir, workdir, label,
        ["--dplay-port", str(port or free_port()), "--host", "--player-name", "Hoster", "--game-name", "Open Room",
         *arguments], extra=extra)
    try:
        wait_screen(client, "mp_battleroom")
    except BaseException:
        client.stop()
        raise
    return client


# Next button moves to F7. Tab is left unbound to that command.
NEXT_ON_F7 = """oakeys: 1
id: next-f7
name: "Next on F7"
version: "1.0"
author: {name: The Open Annihilation Authors}
description: "Next button on F7."
tags: [window]
base: oa-default
bindings:
  ui.menu-focus-next: ["F7"]
"""


def click_named(client, wanted):
    """Clicks the control of that name."""
    tree = tree_of(client)
    leaf = leaf_named(tree, wanted)
    require(leaf is not None, f"no control {wanted}; controls: {sample_names(tree)}")
    client.call("ui.click", {"name": leaf["name"]})


def expect_f7_walks(client, where, focused):
    """Tab stays where it is, and F7, bound to Next button, moves the focus."""
    require(focused_name(client) == focused, f"{where} focuses {focused_name(client)!r}")
    press(client, "Tab")
    require(
        focused_name(client) == focused,
        f"Tab walked {where} from {focused} to {focused_name(client)!r}",
    )
    press(client, "F7")
    require(focused_name(client) != focused, f"F7 stayed on {focused} in {where}")


def expect_f7_reaches_mutators(client):
    """F7 walks on from Select Map to the host's Mutators, and Tab does not.

    Mutators is the layer's button, which takes its step in the room's order
    from Next button as the room does. Previous button is still Shift+Tab.
    """
    for _ in range(30):
        if focused_name(client) == "MAP":
            break
        press(client, "F7")
    require(
        focused_name(client) == "MAP",
        f"F7 never reached Select Map; at {focused_name(client)!r}",
    )
    press(client, "Tab")
    require(
        focused_name(client) == "MAP",
        f"Tab walked the battle room from Select Map to {focused_name(client)!r}",
    )
    press(client, "F7")
    require(
        focused_name(client) == "oa.mutators",
        f"F7 went from Select Map to {focused_name(client)!r}, not Mutators",
    )
    press(client, "Tab")
    require(
        focused_name(client) == "oa.mutators",
        f"Tab walked the battle room from Mutators to {focused_name(client)!r}",
    )
    press(client, "F7")
    require(
        focused_name(client) == "METAL",
        f"F7 went from Mutators to {focused_name(client)!r}, not Metal",
    )
    press(client, "Shift+Tab")
    require(
        focused_name(client) == "oa.mutators",
        f"Previous button went from Metal to {focused_name(client)!r}, not Mutators",
    )


def rebound(native, game_dir, workdir):
    """With Next button on F7, F7 walks the battle room, Mutators included, and the game list."""
    keys = workdir / "keys"
    keys.mkdir()
    (keys / "oakeys.yaml").write_text(NEXT_ON_F7, encoding="utf-8")
    with host_room(native, game_dir, workdir, "rebound-host", "--keys", str(keys)) as host:
        expect_f7_walks(host, "the battle room", "MESSAGE")
        expect_f7_reaches_mutators(host)
        host.leave()

    _process, browse = launch(native, game_dir, workdir, "rebound-list",
                              ["--dplay-port", str(free_port()), "--keys", str(keys)], address=ADDRESS)
    with browse:
        wait_screen(browse, "main_menu")
        click_named(browse, "MULTI")
        wait_screen(browse, "mp_providers")
        click_named(browse, "SELECT")
        wait_screen(browse, "mp_tcp")
        click_named(browse, "OK")
        wait_screen(browse, "mp_game_list")
        # The list has the focus once the search under "Updating..." is over.
        deadline = time.monotonic() + ROOM_WAIT_MS / 1000
        while focused_name(browse) != "GAMENAME" and time.monotonic() < deadline:
            time.sleep(0.05)
        expect_f7_walks(browse, "the game list", "GAMENAME")
        browse.leave()


def steps_between(least_ms, most_ms):
    """The fewest and the most steps a press held that long makes.

    The press steps once, and each repeat that falls due while the key is
    down steps once more. A frame may pass between a repeat falling due and
    the release, so a frame's worth is allowed at each end.
    """
    interval = 1000 // REPEAT_RATE

    def steps(held_ms):
        if held_ms < REPEAT_DELAY_MS:
            return 1
        return 2 + int((held_ms - REPEAT_DELAY_MS) // interval)

    return steps(max(0, least_ms - interval)), steps(most_ms) + 1


def metal_value(client):
    """The Metal slider's value, as a number."""
    leaf = leaf_named(tree_of(client), "METAL") or {}
    text = shown_value(leaf)
    require(text.isdigit(), f"Metal shows {text!r}")
    return int(text)


def held(native, game_dir, workdir):
    """With the player's own repeat, a held Right steps Metal at that rate."""
    repeat = (
        ("open-annihilation.access.repeat-delay-ms", str(REPEAT_DELAY_MS)),
        ("open-annihilation.access.repeat-rate", str(REPEAT_RATE)),
    )
    with host_room(native, game_dir, workdir, "held-host", extra=repeat) as host:
        tab_to(host, "METAL")
        press(host, "Home")
        deadline = time.monotonic() + STEP_TIMEOUT
        while metal_value(host) != 0:
            require(time.monotonic() < deadline, "Home did not put Metal at 0")
            time.sleep(0.05)
        began = time.monotonic()
        host.call("ui.key", {"chord": "Right", "phase": "press"})
        time.sleep(HOLD)
        host.call("ui.key", {"chord": "Right", "phase": "release"})
        most_ms = (time.monotonic() - began) * 1000
        time.sleep(0.5)
        require(focused_name(host) == "METAL", f"Right left Metal for {focused_name(host)!r}")
        stepped = metal_value(host) // 100
        least, most = steps_between(HOLD * 1000, most_ms)
        require(
            least <= stepped <= most,
            f"Right held {HOLD} s, released after at most {most_ms:.0f} ms, stepped Metal "
            f"{stepped} times, not {least} to {most}, at a {REPEAT_DELAY_MS} ms delay and "
            f"{REPEAT_RATE} a second",
        )
        host.leave()


def make_ready(client):
    """Tabs to the player's own Ready and presses it."""
    name = str(wait_own_ready(client, 60).get("name"))
    tab_to(client, name)
    press(client, "Return")
    wait_checked(client, name, 15)


def play(native, game_dir, workdir):
    """Hosts a room, joins it, and plays the keys that ready the room and start it."""
    port = free_port()
    with host_room(native, game_dir, workdir, "host", port=port) as host:
        _process, joiner = launch(native, game_dir, workdir, "joiner",
                                  ["--dplay-port", str(port), "--join", ADDRESS, "--player-name", "Visitor"])
        with joiner:
            wait_screen(joiner, "mp_battleroom")
            slot = str(wait_own_ready(joiner, 60).get("name"))[-1]
            for name, chord in (("SIDE" + slot, "Return"), ("LOGO" + slot, "Right")):
                before = shown_value(wait_enabled(joiner, name, 60))
                tab_to(joiner, name)
                press(joiner, chord)
                wait_value(joiner, name, before, 15)
            make_ready(joiner)
            make_ready(host)
            wait_enabled(host, "START", START_WAIT)
            tab_to(host, "START")
            press(host, "Return")
            deadline = time.monotonic() + START_WAIT
            screen = None
            while time.monotonic() < deadline:
                screen = screen_name(host.tool("ui.screen"))
                if screen in ("loading", "match"):
                    break
                time.sleep(0.05)
            require(screen in ("loading", "match"), f"the host's screen is {screen}")
            joiner.leave()
        host.leave()


def check(native, game_dir, folder):
    """Runs the rooms one after another."""
    play(native, game_dir, folder)
    rebound(native, game_dir, folder)
    held(native, game_dir, folder)


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-room-keys", check))
