#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Operate the installed Kingdoms menus and their Games page with device events."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline


KEYS = {
    "tab": (43, 9),
    "space": (44, 32),
    "left": (80, 0x40000050),
    "right": (79, 0x4000004F),
    "accept": (40, 13),
    "cancel": (41, 27),
    "pause": (59, 0x4000003B),
}
PAD = {"left": "left", "right": "right", "accept": "a", "cancel": "b", "pause": "start"}
GAMES = "oa_library"
PAUSED = GAMES + " Switch games from the main menu."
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
        step(choose(device, None, (505, 150)))
        step(tap(device, "cancel", (520, 382)), pause)
        step(tap(device, "cancel", (450, 212)), menu)

    # With no switch the books come first. Otherwise move past the arrows.
    if not locked and device != "touch":
        step(tap(device, "tab" if device == "key" else "right"))
    if device == "touch":
        for point in [(6, y) for y in range(380, 384)] + [(x, 82) for x in range(586, 590)]:
            step(tap(device, "accept", point))
    step(choose(device, "right", (542, 60)), LOCKED if locked else GAMES)
    if locked:
        step(choose(device, None, (505, 150)))
    step(tap(device, "cancel", (520, 382)), menu)
    # Closing a dialog restores the mark that opened it.
    step(choose(device, "right", (633, 103)), "oa_settings")
    step(tap(device, "cancel", (454, 377)), menu)
    step(choose(device, "left", (585, 103)), LOCKED if locked else GAMES)
    step(tap(device, "cancel", (520, 382)), menu)
    if not locked:
        step(choose(device, "left", (6, 384)), "oa_confirm_switch")
        step(tap(device, "cancel", (414, 289)), menu)
        step(tap(device, "space" if device == "key" else "accept", (49, 427)),
             "oa_confirm_switch")
        step(choose(device, "right", (478, 289)))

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
            switched = Path(home, "switched.ppm")
            command.extend(["--headless-check", "--snapshot", str(switched)])
        env = dict(os.environ, HOME=home, XDG_DATA_HOME=str(Path(home) / "offline-data"),
                   XDG_CONFIG_HOME=str(Path(home) / "config"), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                   SDL_RENDER_DRIVER="software")
        run = subprocess.run(command, env=env, timeout=60, capture_output=True,
                             encoding="utf-8", errors="replace", check=False)
        actual = [line.removeprefix("OA screen ") for line in run.stdout.splitlines()
                  if line.startswith("OA screen ")]
        buttons = [line for line in run.stdout.splitlines() if line.startswith("OA button ")]
        marks = ["OA button oa.game-switch Play Total Annihilation 6,384 44x44",
                 "OA button oa.library Library / Games 542,60 44x44",
                 "OA button oa.settings Open Annihilation settings 590,60 44x44"]
        if buttons != (marks[1:] if locked else marks):
            print(f"{menu} {device}: unexpected menu controls {buttons}")
            return False
        saved = preferences.read_text(encoding="utf-8")
        target = "kingdoms" if locked else "totala"
        if (run.returncode or expect != actual or
                f'"open-annihilation.last-game" "{target}"' not in saved):
            print(f"{menu} {device} status {run.returncode}, expected {expect}, got {actual}")
            print(run.stdout, run.stderr, saved)
            return False
        if not locked:
            fresh = Path(home, "fresh.ppm")
            subprocess.run([game, "--skip-intro", "--mute", "--headless-check",
                            "--preferences-file", str(preferences), "--frames", str(len(steps) + 2),
                            "--game-dir", env["OA_GAME_DIR"], "--snapshot", str(fresh)],
                           env=env, timeout=60, capture_output=True, check=True)
            if switched.read_bytes() != fresh.read_bytes():
                print(f"{menu} {device}: switched menu differs from a fresh start")
                return False
        print(f"{menu} {device}: {len(actual)} screen changes, last game {target}")
        return True


def picture(game, locked):
    """Check the panel, heading and text on an actual menu frame."""
    with tempfile.TemporaryDirectory() as home:
        root = Path(home)
        focus = [] if locked else tap("key", "tab")
        script = root / "open.json"
        script.write_text(json.dumps({"steps": [
            {"frame": 2, "events": focus + choose("key", "tab", None)}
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
        expected = LOCKED if locked else GAMES
        if "OA screen " + expected not in run.stdout:
            sys.exit(f"Missing {expected} before the snapshot")
        header = b"P6\n640 480\n255\n"
        data = shot.read_bytes()
        if not data.startswith(header) or len(data) != len(header) + 640 * 480 * 3:
            sys.exit(f"Unexpected picture of {expected}")

        def pixel(x, y):
            start = len(header) + 3 * (640 * y + x)
            return data[start:start + 3]

        # Each title must have ink distinct from the row behind it.
        for top in (125, 185, 245, 305):
            if len({pixel(x, y) for y in range(top, top + 40) for x in range(195, 455)}) < 4:
                sys.exit(f"Blank game row near {top} of {expected}")


def play_demo(game, archive):
    """Switch editions without leaving Kingdoms, then start the saved edition again."""
    with tempfile.TemporaryDirectory() as home:
        root = Path(home)
        folder = root / "Open Annihilation" / "Games" / "kingdoms-demo"
        folder.mkdir(parents=True)
        shutil.copyfile(archive, folder / "demo.hpi")
        script = root / "demo.json"
        script.write_text(json.dumps({"steps": [
            {"frame": 2, "events": tap("touch", "accept", (564, 82))},
            {"frame": 3, "events": tap("touch", "accept", (505, 326))},
        ]}), encoding="utf-8")
        prefs = root / "prefs"
        prefs.write_text(native_offline.preferences_text() +
                         '"open-annihilation.last-game" "kingdoms"\n', encoding="utf-8")
        command = [game, "--skip-intro", "--mute", "--headless-check", "--frames", "5",
                   "--preferences-file", str(prefs)]
        env = dict(os.environ, HOME=home, XDG_DATA_HOME=str(root / "offline-data"),
                   XDG_CONFIG_HOME=str(root / "config"), SDL_VIDEO_DRIVER="dummy",
                   SDL_AUDIO_DRIVER="dummy")
        switched = root / "switched.ppm"
        fresh = root / "fresh.ppm"
        result = subprocess.run([*command, "--input-events", str(script), "--snapshot", str(switched)],
                                env=env, timeout=60, capture_output=True, text=True, check=True)
        if ("OA screen oa_library" not in result.stdout or 'text "v2.0 Demo"' not in result.stdout or
                '"open-annihilation.last-game" "kingdoms-demo"' not in prefs.read_text(encoding="utf-8")):
            sys.exit("Library did not start and remember the Kingdoms demo")
        subprocess.run([*command, "--snapshot", str(fresh)], env=env, timeout=60,
                       capture_output=True, check=True)
        if switched.read_bytes() != fresh.read_bytes():
            sys.exit("Switched Kingdoms demo differs from a fresh start")


def main():
    """Use SDL for the locked run and headless dispatch for a full switch."""
    locked = "--locked" in sys.argv
    picture(sys.argv[1], locked)
    demo = os.environ.get("OA_KINGDOMS_DEMO_DIR")
    if not locked and demo and (Path(demo) / "demo.hpi").is_file():
        play_demo(sys.argv[1], Path(demo) / "demo.hpi")
    for menu in ("mainmenu1", "mainmenu"):
        for device in ("key", "pad", "touch"):
            if not play(sys.argv[1], menu, device, locked):
                return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
