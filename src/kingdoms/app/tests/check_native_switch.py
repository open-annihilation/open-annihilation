#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Operate the installed Kingdoms menus and their Games page with device events."""

import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline


KEYS = {
    "left": (80, 0x40000050),
    "right": (79, 0x4000004F),
    "accept": (40, 13),
    "cancel": (41, 27),
    "pause": (59, 0x4000003B),
}
PAD = {"left": "left", "right": "right", "accept": "a", "cancel": "b", "pause": "start"}
GAMES = "oa_settings__games"
BOX = "oa_box_game_switch"
PAUSED = GAMES + " Locked during a game. Switch games from the main menu."
LOCKED = GAMES + " The command line chose this run's game."


def tap(device, action, point=None):
    """One press and release, as given to the game's event queue."""
    if device == "touch" and point:
        x, y = point
        return [dict(kind=kind, x=x, y=y) for kind in ("finger_down", "finger_up")]
    if device == "pad":
        return [dict(kind=kind, button=PAD[action]) for kind in ("pad_down", "pad_up")]
    scan, code = KEYS[action]
    return [dict(kind=kind, scancode=scan, keycode=code) for kind in ("key_down", "key_up")]


def choose(device, direction, point):
    """Move focus and press, or tap the same control."""
    focus = [] if device == "touch" or not direction else tap(device, direction)
    return focus + tap(device, "accept", point)


def play(game, menu, device, locked):
    steps = []
    expect = []

    def step(events, screen=None):
        steps.append(dict(frame=len(steps) + 2, events=events))
        if screen:
            expect.append(screen)

    # The touch points include the margins of the 44-point hit areas,
    # outside the smaller pictures. A disabled Play must leave Games open.
    for kind, x, y in (("singleplayer", 320, 300), ("skirmish", 121, 298),
                       ("multiplayer", 518, 300)):
        pause = "f2menu" + kind
        step([dict(kind="pointer_move", x=x, y=y)] + tap(device, "pause"), pause)
        step(choose(device, "right", (392, 204) if kind == "skirmish" else (435, 247)), PAUSED)
        step(choose(device, None, (400, 230)))
        step(tap(device, "cancel", (320, 352)), pause)
        step(tap(device, "cancel", (450, 212)), menu)

    step(choose(device, "right", (590, 378)), LOCKED if locked else GAMES)
    step(choose(device, None, (400, 230)), None if locked else BOX)
    if not locked:
        step(tap(device, "cancel", (220, 292)), GAMES)
    step(tap(device, "cancel", (320, 352)), menu)
    if not locked:
        step(choose(device, "left", (6, 378)), BOX)
        step(tap(device, "cancel", (220, 292)), menu)
        step(choose(device, "left", (49, 421)), BOX)
        step(choose(device, "right", (400, 292)))

    with tempfile.TemporaryDirectory() as home:
        script = Path(home, "input.json")
        script.write_text(json.dumps(dict(menu=menu, steps=steps)), encoding="utf-8")
        preferences = Path(home, "preferences.conf")
        preferences.write_text(
            native_offline.preferences_text() + '"open-annihilation.last-game" "kingdoms"\n',
            encoding="utf-8")
        command = [game, "--skip-intro", "--mute", "--preferences-file", str(preferences),
                   "--input-events", str(script), "--frames", str(len(steps) + 2)]
        if locked:
            command.extend(["--game", "kingdoms"])
        else:
            command.append("--headless-check")
        env = dict(os.environ, HOME=home, XDG_DATA_HOME=str(Path(home) / "offline-data"),
                   XDG_CONFIG_HOME=str(Path(home) / "config"), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                   SDL_RENDER_DRIVER="software")
        run = subprocess.run(command, env=env, timeout=60, capture_output=True,
                             encoding="utf-8", errors="replace", check=False)
        actual = [line.removeprefix("OA screen ") for line in run.stdout.splitlines()
                  if line.startswith("OA screen ")]
        saved = preferences.read_text(encoding="utf-8")
        target = "kingdoms" if locked else "totala"
        if (run.returncode or expect != actual or
                f'"open-annihilation.last-game" "{target}"' not in saved):
            print(f"{menu} {device} status {run.returncode}, expected {expect}, got {actual}")
            print(run.stdout, run.stderr, saved)
            return False
        print(f"{menu} {device}: {len(actual)} screen changes, last game {target}")
        return True


def picture(game, locked):
    """Check the panel, heading and text on an actual menu frame."""
    with tempfile.TemporaryDirectory() as home:
        root = Path(home)
        action = "right" if locked else "left"
        script = root / "open.json"
        script.write_text(json.dumps({"steps": [
            {"frame": 2, "events": choose("key", action, None)}
        ]}), encoding="utf-8")
        prefs = root / "prefs"
        prefs.write_text(native_offline.preferences_text() +
                         '"open-annihilation.last-game" "kingdoms"\n', encoding="utf-8")
        shot = root / "menu.ppm"
        command = [game, "--skip-intro", "--mute", "--headless-check", "--frames", "3",
                   "--input-events", str(script), "--preferences-file", str(prefs),
                   "--snapshot", str(shot)]
        if locked:
            command.extend(["--game", "kingdoms"])
        env = dict(os.environ, HOME=home, XDG_DATA_HOME=str(Path(home) / "offline-data"),
                   XDG_CONFIG_HOME=str(Path(home) / "config"), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
        run = subprocess.run(command, env=env, cwd=root, timeout=60, capture_output=True,
                             text=True, errors="replace", check=True)
        expected = LOCKED if locked else BOX
        if "OA screen " + expected not in run.stdout:
            sys.exit(f"Missing {expected} before the snapshot")
        header = b"P6\n640 480\n255\n"
        data = shot.read_bytes()
        if not data.startswith(header) or len(data) != len(header) + 640 * 480 * 3:
            sys.exit(f"Unexpected picture of {expected}")

        def pixel(x, y):
            start = len(header) + 3 * (640 * y + x)
            return data[start:start + 3]

        background = pixel(125, 128)
        if any(pixel(x, y) != background for x, y in ((512, 128), (125, 259), (512, 259))):
            sys.exit(f"Panel missing behind {expected}")
        # Each text band must contain ink against the panel colour.
        bands = [(82, 118), (116, 142), (286, 322)] if locked else [(128, 164), (174, 232)]
        for top, bottom in bands:
            if not any(pixel(x, y) != background for y in range(top, bottom)
                       for x in range(160, 480)):
                sys.exit(f"Blank text at row {top} of {expected}")


def main():
    """Use SDL for the locked run and headless dispatch for a full switch."""
    locked = "--locked" in sys.argv
    picture(sys.argv[1], locked)
    for menu in ("mainmenu1", "mainmenu"):
        for device in ("key", "pad", "touch"):
            if not play(sys.argv[1], menu, device, locked):
                return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
