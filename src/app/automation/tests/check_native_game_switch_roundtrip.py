#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Switch between TA and Kingdoms repeatedly in one process with windows and audio.

Both starting orders run on the dummy SDL video and audio drivers without
--mute, driving the real Library Games rows with input events:
  1. TA -> Kingdoms -> TA -> Kingdoms -> TA
  2. Kingdoms -> TA -> Kingdoms -> TA
Each pass checks that the process stays the same, that every TA pass opens a
fresh sound device, that Kingdoms presents its window and opens its Library on
every pass, and that per-process start-up runs once.
"""

import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile
import threading
import time

_TOOLS = Path(__file__).resolve().parents[4] / "tools"
sys.path.insert(0, str(_TOOLS))
import native_offline  # noqa: E402
import check_native_automation as automation  # noqa: E402

Failure = automation.AutomationFailure
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))
SCALE = max(1.0, float(os.environ.get("OA_TEST_TIMEOUT_SCALE", "1")))
START_TIMEOUT = 90.0 * SCALE
STEP_TIMEOUT = 90.0 * SCALE
EXIT_TIMEOUT = 60.0 * SCALE

# Coordinates in Kingdoms' 640x480 logical frame: the Library mark on the main
# menu and Total Annihilation's Play button on the Library's Games page.
KINGDOMS_LIBRARY = (544, 36)
KINGDOMS_PLAY_TA = (505, 150)

TA_LIBRARY_BUTTON = "oa.button"
TA_GAMES_TAB = "oa.library.tab.games"
TA_PLAY_KINGDOMS = "oa.library.games.kingdoms.play"


def click_point(x, y):
    """Mouse pointer move, press and release in Kingdoms' frame space."""
    return [
        {"kind": "pointer_move", "x": x, "y": y},
        {"kind": "button_down", "x": x, "y": y},
        {"kind": "button_up", "x": x, "y": y},
    ]


def click_ta_control(client, name):
    """Clicks the centre of a live TA control in window space."""
    control = automation.find_control(client, name)
    x, y, width, height = control["window_rect"]
    if not control["visible"] or not control["enabled"]:
        raise Failure(f"{name} is not clickable: {control}")
    cx, cy = x + width // 2, y + height // 2
    answer = client.request(
        "input",
        expect_screen="main_menu",
        events=[
            {"kind": "pointer_move", "space": "window", "x": cx, "y": cy},
            {"kind": "button_down", "space": "window", "x": cx, "y": cy},
            {"kind": "button_up", "space": "window", "x": cx, "y": cy},
        ],
    )
    if not answer.get("ok"):
        raise Failure(f"click on {name} was refused: {answer}")


def switch_ta_to_kingdoms(client):
    """Opens TA's Library Games page and clicks Play on Kingdoms."""
    click_ta_control(client, TA_LIBRARY_BUTTON)
    tab = automation.find_control(client, TA_GAMES_TAB)
    if not tab.get("checked") or tab.get("text") != "Games":
        raise Failure(f"TA Library did not open on Games: {tab}")
    ta_state = automation.find_control(client, "oa.library.games.totala.state")
    tak_state = automation.find_control(client, "oa.library.games.kingdoms.state")
    if "Playing" not in ta_state.get("text", "") or "Installed" not in tak_state.get("text", ""):
        raise Failure(f"Unexpected Games rows: {ta_state} {tak_state}")
    click_ta_control(client, TA_PLAY_KINGDOMS)
    click_ta_control(client, "oa.game-switch.play")


def wait_for_screen(client, expected, timeout):
    """Waits for the automation client to report the expected screen."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        screen = client.request("screen")
        if screen.get("screen") == expected and not screen.get("dialogs"):
            return
        time.sleep(0.05)
    raise Failure(f"timed out waiting for screen {expected}")


def run_order(args, scratch, start_game, ta_switches, extra=()):
    """Runs one starting order in a single process with real windows and audio.

    `extra` is given to the game after its own arguments. Returns what it wrote.
    """
    prefs = scratch / "preferences.conf"
    prefs.write_text(
        native_offline.preferences_text() + f'"open-annihilation.last-game" "{start_game}"\n',
        encoding="utf-8",
    )
    fark_file = scratch / "automation.json"
    script = scratch / "kingdoms.json"
    script.write_text(
        json.dumps(
            {
                "steps": [
                    {"frame": 2, "events": click_point(*KINGDOMS_LIBRARY)},
                    {"frame": 3, "events": click_point(*KINGDOMS_PLAY_TA)},
                    {"frame": 4, "events": click_point(480, 288)},
                ]
            }
        ),
        encoding="utf-8",
    )
    offline_data = scratch / "offline-data"
    offline_data.mkdir(parents=True, exist_ok=True)
    env = dict(
        os.environ,
        HOME=str(scratch),
        XDG_DATA_HOME=str(offline_data),
        XDG_CONFIG_HOME=str(scratch / "config"),
        SDL_VIDEO_DRIVER="dummy",
        SDL_AUDIO_DRIVER="dummy",
        SDL_RENDER_DRIVER="software",
        OA_GAME_DIR=str(args.game_dir),
    )
    if sys.platform == "darwin":
        env["CFFIXED_USER_HOME"] = str(scratch)
    command = [
        *RUNNER,
        str(args.native),
        "--game-dir",
        str(args.game_dir),
        "--skip-intro",
        "--preferences-file",
        str(prefs),
        "--fark",
        "--fark-file",
        str(fark_file),
        "--resolution",
        "640x480",
        "--input-events",
        str(script),
        *extra,
    ]
    process = subprocess.Popen(
        command,
        cwd=scratch,
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    lines = []

    def drain():
        assert process.stdout is not None
        for line in process.stdout:
            lines.append(line.rstrip("\n"))

    reader = threading.Thread(target=drain, daemon=True)
    reader.start()
    client = None
    try:
        deadline = time.monotonic() + START_TIMEOUT
        while not fark_file.is_file() and time.monotonic() < deadline:
            if process.poll() is not None:
                reader.join(timeout=5)
                tail = "\n".join(lines[-40:])
                raise Failure(
                    f"{start_game}: process exited {process.returncode} before endpoint\n{tail}"
                )
            time.sleep(0.05)
        if not fark_file.is_file():
            raise Failure(f"{start_game}: automation endpoint file did not appear")
        endpoint = json.loads(fark_file.read_text(encoding="utf-8"))
        client = automation.Client(endpoint["address"])
        client.sock.settimeout(STEP_TIMEOUT)
        hello = client.request("hello", versions=[1], client="roundtrip", token=endpoint["token"])
        if not hello.get("ok"):
            raise Failure(f"{start_game}: hello refused: {hello}")
        if not RUNNER and endpoint["pid"] != process.pid:
            raise Failure(f"{start_game}: pid mismatch {endpoint['pid']} vs {process.pid}")

        wait_for_screen(client, "main_menu", STEP_TIMEOUT)
        for leg in range(ta_switches):
            switch_ta_to_kingdoms(client)
            wait_for_screen(client, "main_menu", STEP_TIMEOUT)
            if not RUNNER and endpoint["pid"] != process.pid:
                raise Failure(f"{start_game}: pid changed on switch {leg + 1}")

        client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
        status = process.wait(timeout=EXIT_TIMEOUT)
        reader.join(timeout=5)
        output = "\n".join(lines)
        if status != 0:
            raise Failure(f"{start_game}: process exited {status}\n{output[-3000:]}")

        expected_kingdoms = ta_switches + (1 if start_game == "kingdoms" else 0)
        expected_ta = ta_switches + 1
        mounted = output.count("Archives mounted: 16")
        libraries = output.count("OA screen oa_library")
        presented = output.count("The frame is presented in the window.")
        # A captured game (--capture-video) plays into the video's file.
        audio_opens = sum(
            output.count(f"sound output: SDL's {driver} driver plays") for driver in ("dummy", "disk")
        )
        process_starts = output.count("open-annihilation: timing: process start")
        if mounted != expected_kingdoms:
            raise Failure(
                f"{start_game}: expected {expected_kingdoms} Kingdoms mounts, got {mounted}\n"
                f"{output[-2000:]}"
            )
        if libraries != expected_kingdoms:
            raise Failure(
                f"{start_game}: expected {expected_kingdoms} Kingdoms Library openings, "
                f"got {libraries}\n{output[-2000:]}"
            )
        if presented != expected_kingdoms:
            raise Failure(
                f"{start_game}: expected {expected_kingdoms} Kingdoms window presents, "
                f"got {presented}\n{output[-2000:]}"
            )
        if audio_opens < expected_ta:
            raise Failure(
                f"{start_game}: expected at least {expected_ta} TA dummy audio opens, "
                f"got {audio_opens}\n{output[-2000:]}"
            )
        if process_starts != 1:
            raise Failure(
                f"{start_game}: expected process start timing once, got {process_starts}\n"
                f"{output[-2000:]}"
            )
        saved = prefs.read_text(encoding="utf-8")
        if '"open-annihilation.last-game" "totala"' not in saved:
            raise Failure(f"{start_game}: last-game was not saved as totala: {saved}")
        print(
            f"{start_game}: {expected_ta} TA passes, {expected_kingdoms} Kingdoms passes, "
            f"{audio_opens} audio opens, 1 process start, pid {endpoint['pid']}"
        )
        return output
    except Exception:
        if process.poll() is None:
            process.kill()
            process.wait(timeout=10)
        reader.join(timeout=5)
        if lines:
            print(f"{start_game} output tail:\n" + "\n".join(lines[-40:]), file=sys.stderr)
        raise
    finally:
        if client is not None:
            client.close()
        if process.poll() is None:
            process.kill()
            process.wait(timeout=10)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", required=True, type=Path)
    parser.add_argument("--game-dir", required=True, type=Path)
    parser.add_argument("--scratch-root", type=Path)
    args = parser.parse_args()
    if not os.environ.get("OA_KINGDOMS_GAME_DIR"):
        raise Failure("OA_KINGDOMS_GAME_DIR must be set")
    # Order 1: TA -> Kingdoms -> TA -> Kingdoms -> TA.
    with tempfile.TemporaryDirectory(dir=args.scratch_root) as scratch:
        run_order(args, Path(scratch), "totala", ta_switches=2)
    # Order 2: Kingdoms -> TA -> Kingdoms -> TA -> Kingdoms -> TA.
    with tempfile.TemporaryDirectory(dir=args.scratch_root) as scratch:
        run_order(args, Path(scratch), "kingdoms", ta_switches=2)


if __name__ == "__main__":
    main()
