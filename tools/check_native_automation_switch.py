#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Switch games from the Library on Total Annihilation's menu through the automation endpoint."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from unittest.mock import patch

import native_offline
import check_native_automation as automation
from check_native_automation_frame import frame
from check_native_automation_screen_size import reconnect

Failure = automation.AutomationFailure
LIBRARY = "oa.button"
SETTINGS = "oa.settings-button"
GAMES = "oa.library.tab.games"
PLAY = "oa.library.games.kingdoms.play"
CLOSE = "oa.library.close"
SCANCODE = {"next": 43, "accept": 40, "cancel": 41, "right": 79, "down": 81}
PAD = {"next": "rb", "accept": "a", "cancel": "b", "right": "right", "down": "down"}


def tap(device, action):
    """Press and release a key or button."""
    if device == "pad":
        return [{"kind": "pad_" + phase, "button": PAD[action]} for phase in ("down", "up")]
    return [{"kind": "key_" + phase, "scancode": SCANCODE[action]} for phase in ("down", "up")]


def send(client, events):
    """Wait for the frame that took the events."""
    result = client.request("input", expect_screen="main_menu", events=events)
    if not result.get("ok"):
        raise Failure(f"{events} were refused: {result}")


def target(client, name):
    """Return the centre of the live control and check its target at 1x."""
    control = automation.find_control(client, name)
    x, y, width, height = control["window_rect"]
    if not control["visible"] or not control["enabled"] or min(width, height) < 44:
        raise Failure(f"{name} has no 44-point target: {control}")
    return x + width // 2, y + height // 2


def finger(phase, x, y):
    return {"kind": "finger_" + phase, "space": "window", "finger": 0, "x": x, "y": y}


def reach(client, device, name, direction="next"):
    """Navigate to a control and return the events which press it."""
    if device == "touch":
        x, y = target(client, name)
        return [finger("down", x, y), finger("up", x, y)]
    visited = []
    for _ in range(40):
        screen = client.request("screen")
        if screen.get("focused") == name and screen.get("focus_shown"):
            target(client, name)
            return tap(device, "accept")
        visited.append(screen.get("focused"))
        send(client, tap(device, direction))
    raise Failure(f"{device} could not reach {name}, visited {visited}")


def show_games(client, device):
    """Check the title, state and only available action in every row."""
    page = automation.find_control(client, GAMES)
    if not page.get("checked") or page["text"] != "Games":
        raise Failure(f"{device} did not open Games: {page}")
    for row, state, action in (("totala", "Playing", None),
                               ("totala-demo", "Not installed", "install"),
                               ("kingdoms", "Installed", "play"),
                               ("kingdoms-demo", "Not installed", "install")):
        prefix = "oa.library.games." + row + "."
        title = automation.find_control(client, prefix + "name")
        status = automation.find_control(client, prefix + "state")
        if "Total Annihilation" not in title["text"] or state not in status["text"]:
            raise Failure(f"Unexpected game row: {title} {status}")
        if action:
            target(client, prefix + action)


def drag_off(client):
    """Releasing the mouse outside the button must not open the Library."""
    x, y = target(client, LIBRARY)
    send(client, [dict(kind="button_down", space="window", x=x, y=y),
                  dict(kind="pointer_move", space="window", x=1, y=1),
                  dict(kind="button_up", space="window", x=1, y=1)])
    if client.request("screen").get("dialogs"):
        raise Failure("Dragging off the Library button opened a dialog")


def check_order(client):
    """Check that the Library and Settings are the only OA stops, and Tab wraps after them."""
    listed = [c["name"] for c in client.request("controls")["controls"] if c["name"].startswith("oa.")]
    if listed != [LIBRARY, SETTINGS]:
        raise Failure(f"Unexpected buttons of the main menu: {listed}")
    reach(client, "key", LIBRARY)
    send(client, tap("key", "next"))
    if client.request("screen").get("focused") != SETTINGS:
        raise Failure("Tab did not go from the Library to Settings")
    reach(client, "key", SETTINGS)
    send(client, tap("key", "next"))
    focused = client.request("screen").get("focused")
    if focused not in ("SINGLE", "SingleBtn"):
        raise Failure(f"Tab did not return to Single Player, focus is {focused}")


def resting_menu(client):
    """Compare the still portion of the menu, outside the animation and cursor."""
    send(client, [dict(kind="pointer_move", space="window", x=0, y=0)])
    answer, _ = frame(client, region=[0, 240, 640, 240], format="hash", source="composed")
    return answer["hash"]


def check_held(client, x, y):
    """Press Play, drag across to Install, then release. Neither action may fire."""
    cx, cy = target(client, "oa.library.games.kingdoms-demo.install")
    send(client, [dict(kind="button_down", space="window", x=x, y=y)])
    held = automation.find_control(client, PLAY)
    if not held["pressed"] or automation.find_control(client, "oa.library.games.kingdoms-demo.install")["pressed"]:
        raise Failure(f"The held Play button did not report its press: {held}")
    send(client, [dict(kind="pointer_move", space="window", x=cx, y=cy),
                  dict(kind="button_up", space="window", x=cx, y=cy)])
    if automation.find_control(client, PLAY)["pressed"]:
        raise Failure("Play stayed pressed after release")


def check(args, scratch, device, reference=None):
    # The process keeps its automation endpoint. Kingdoms takes its own
    # input while TA is absent, and then the same connection serves TA.
    script = scratch / "kingdoms.json"
    def touch(x, y):
        return [dict(kind="finger_" + phase, finger=0, x=x, y=y)
                for phase in ("down", "up")]

    data = {"steps": [
        {"frame": 2, "events": touch(544, 36)},
        {"frame": 3, "events": touch(505, 150)},
        {"frame": 4, "events": touch(480, 288)}
    ]}
    options = ["--resolution", "640x480"]
    if device == "key":
        # A secondary click on Kingdoms must leave the keyboard choice alone.
        data["choose"] = [
            {"kind": "button_down", "button": "right", "x": 458, "y": 292},
            {"kind": "button_up", "button": "right", "x": 458, "y": 292},
            *tap("key", "accept")
        ]
    script.write_text(json.dumps(data), encoding="utf-8")
    if device == "locked":
        options.extend(["--game", "totala"])
    elif device != "fresh":
        options.extend(["--input-events", str(script)])
    # Discover the second game from a launcher even though the first
    # folder was given explicitly. Leave both installations untouched.
    with patch.dict(os.environ):
        if device == "key" and sys.platform.startswith("linux"):
            folder = os.environ.pop("OA_KINGDOMS_GAME_DIR")
            os.environ.update(HOME=str(scratch), XDG_CONFIG_HOME=str(scratch / "config"),
                              XDG_DATA_HOME=str(scratch / "data"))
            catalogue = scratch / "config" / "heroic" / "gog_store" / "installed.json"
            catalogue.parent.mkdir(parents=True)
            catalogue.write_text(json.dumps({"installed": [{"install_path": folder}]}),
                                 encoding="utf-8")
        game = automation.Game(args.native, args.game_dir, scratch, options)
    client = None
    try:
        endpoint = game.endpoint()
        client = automation.Client(endpoint["address"])
        hello = client.request("hello", versions=[1], client="games", token=endpoint["token"])
        if not hello.get("ok"):
            raise Failure(f"hello was refused: {hello}")
        automation.wait_screen(client, "main_menu")
        if device == "fresh":
            picture = resting_menu(client)
            check_order(client)
            # Losing a client with the shoulder held must release its pad.
            # A new client's first press must move focus again.
            send(client, [{"kind": "pad_down", "button": "rb"}])
            held = client.request("screen").get("focused")
            client, _ = reconnect(client, endpoint)
            send(client, tap("pad", "next"))
            if client.request("screen").get("focused") == held:
                raise Failure("The disconnected client's pad button stayed down")
            client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
            game.wait_end()
            return picture
        if device == "locked":
            check_order(client)
            send(client, reach(client, "key", LIBRARY))
            automation.find_control(client, "oa.library.games.lock")
            if any(c["name"] == PLAY and c["enabled"] for c in client.request("controls")["controls"]):
                raise Failure("--game left Play enabled")
            client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
            game.wait_end()
            return
        if device == "touch":
            drag_off(client)
        send(client, reach(client, device, LIBRARY))
        show_games(client, device)
        check_held(client, *target(client, PLAY))
        if device == "touch":
            close = automation.find_control(client, CLOSE)
            x, y, width, height = close["window_rect"]
            point = x + width // 2, y + height // 2
            send(client, [finger("down", *point), finger("up", *point)])
        else:
            send(client, tap(device, "cancel"))
        if client.request("screen").get("dialogs"):
            raise Failure("Closing Games did not return to the main menu")
        send(client, reach(client, device, LIBRARY))
        show_games(client, device)
        if device == "pad":
            send(client, tap(device, "right"))
        send(client, reach(client, device, PLAY, "down" if device == "pad" else "next"))
        # The confirmation uses the compact question buttons.
        play = automation.find_control(client, "oa.game-switch.play")
        if device == "touch":
            x, y, width, height = play["window_rect"]
            point = x + width // 2, y + height // 2
            send(client, [finger("down", *point), finger("up", *point)])
        else:
            send(client, tap(device, "right"))
            if client.request("screen").get("focused") != play["name"]:
                raise Failure(f"{device} did not reach Play in the switch question")
            send(client, tap(device, "accept"))
        automation.wait_screen(client, "main_menu")
        target(client, LIBRARY)
        actual = resting_menu(client)
        if actual != reference:
            raise Failure(f"Returned menu {actual} differs from a fresh TA launch {reference}")
        if not automation.RUNNER and endpoint["pid"] != game.process.pid:
            raise Failure("The TA process changed during the switch")
        client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
        game.wait_end()
        if device == "key" and not any("oa_choose_game totala-play" in line for line in game.lines):
            raise Failure("Missing first-start chooser")
        if not any("Archives mounted: 16" in line for line in game.lines):
            raise Failure("Kingdoms did not mount its archives after Play")
        if not any("OA screen oa_library" in line for line in game.lines):
            raise Failure("Kingdoms did not open the Library before returning")
        print(f"{device}: TA to Kingdoms to TA, pid {endpoint['pid']}, fresh menu {actual}")

    except Exception:
        game.take_output()
        print(f"{device}: {game.lines[-20:]}", file=sys.stderr)
        raise
    finally:
        if client:
            client.close()
        game.stop()


def unattended(args, root):
    """A start with no profile on a dummy display must not mount a player's copy."""
    environment = dict(os.environ, HOME=str(root), XDG_DATA_HOME=str(root / "data"),
                       XDG_CONFIG_HOME=str(root / "config"), SDL_VIDEO_DRIVER="dummy",
                       SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software")
    # The cloud wait check requires the interactive copy path. Without it
    # the game must refuse, without a picker or a read of the local copy.
    run = subprocess.run([*automation.RUNNER, str(args.native), "--skip-intro", "--mute",
                          "--data-dir", str(root / "data"), "--check-icloud-wait"],
                         cwd=root, env=environment, text=True,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    if run.returncode != 1 or "--check-icloud-wait draws in a window" not in run.stdout:
        raise Failure(f"An unattended start took the interactive path: {run.stdout[-1000:]}")

    # --list-content never starts video. With no driver or CI hint the
    # frame limit alone still makes this an unattended start. It must
    # ask for a folder, without trying to compose the player's copy.
    for key in ("CI", "SDL_VIDEO_DRIVER", "SDL_VIDEODRIVER", "OA_GAME_DIR"):
        environment.pop(key, None)
    listing = subprocess.run([*automation.RUNNER, str(args.native), "--skip-intro", "--mute",
                              "--game", "totala", "--data-dir", str(root / "data"), "--frames", "1",
                              "--list-content", "--json", "--content", "totala"],
                             cwd=root, env=environment, text=True, stdin=subprocess.DEVNULL,
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    if listing.returncode != 1 or "nobody can answer the folder dialog" not in listing.stdout:
        raise Failure(f"Unattended listing read the managed copy: {listing.stdout[-1000:]}")


def ta_launches(args, root):
    """TA's catalogue and invitations override the previous game for one start."""
    prefs = root / "preferences.conf"
    prefs.write_text(native_offline.preferences_text() +
                     '"open-annihilation.last-game" "kingdoms"\n', encoding="utf-8")
    env = dict(os.environ, HOME=str(root), XDG_DATA_HOME=str(root / "data"),
               XDG_CONFIG_HOME=str(root / "config"), SDL_VIDEO_DRIVER="dummy",
               SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software")

    def start(folder, *options):
        return subprocess.run([*automation.RUNNER, str(args.native), "--skip-intro", "--mute",
                               "--game-dir", str(folder), "--preferences-file", str(prefs),
                               *options], cwd=root, env=env, text=True, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, timeout=120)

    # A missing folder stops TA before any connection. Kingdoms would
    # reject the invitation itself before looking for the folder.
    run = start(root / "absent", "--join", "127.0.0.1", "--frames", "1")
    if run.returncode != 1 or "game directory does not exist" not in run.stdout:
        raise Failure(f"The invitation did not start TA: {run.stdout[-1000:]}")
    run = start(args.game_dir, "--list-content", "--json")
    records = [json.loads(line) for line in run.stdout.splitlines()
               if line.startswith("{") and '"maps"' in line]
    if run.returncode or len(records) != 1 or not records[0]["maps"]:
        raise Failure(f"TA content listing failed after Kingdoms: {run.stdout[-1000:]}")
    if '"open-annihilation.last-game" "kingdoms"' not in prefs.read_text(encoding="utf-8"):
        raise Failure("Listing TA content changed the player's last game")

    # When the remembered Kingdoms folder is missing, the picker
    # still lets the player enter TA without touching the missing folder.
    env.pop("OA_KINGDOMS_GAME_DIR")
    # A launcher can still list a partial download. Matching filenames
    # alone must not make the picker offer Play instead of Locate.
    bottles = root / "Library" / "Application Support" / "CrossOver" / "Bottles"
    incomplete = bottles / "partial" / "drive_c" / "Kingdoms"
    incomplete.mkdir(parents=True)
    (incomplete / "data.hpi").touch()
    (incomplete / "maps.hpi").touch()
    script = root / "choice.json"
    script.write_text(json.dumps({"choose": tap("key", "accept"), "steps": []}),
                      encoding="utf-8")
    run = start(args.game_dir, "--input-events", str(script), "--frames", "1")
    if run.returncode or not re.search(r"kingdoms-play \d+x44 Locate…", run.stdout):
        raise Failure(f"TA could not start from the one-install picker: {run.stdout[-1000:]}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", required=True, type=Path)
    parser.add_argument("--game-dir", required=True, type=Path)
    parser.add_argument("--scratch-root", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=args.scratch_root) as scratch:
        unattended(args, Path(scratch))
        ta_launches(args, Path(scratch))
    with tempfile.TemporaryDirectory(dir=args.scratch_root) as scratch:
        reference = check(args, Path(scratch), "fresh")
    for device in ("key", "pad", "touch", "locked"):
        with tempfile.TemporaryDirectory(dir=args.scratch_root) as scratch:
            check(args, Path(scratch), device, reference)


if __name__ == "__main__":
    main()
