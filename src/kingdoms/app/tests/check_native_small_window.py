#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Require Kingdoms' menus, boxes and battle whole in a window smaller than their canvas.

Each window is opened by --resolution or at the size the player last dragged
it to. Its pictures are held to those of a 640x480 window, scaled to fit: a
menu cut at an edge, or drawn elsewhere, differs. Every press is made in the
window's own pixels at the place a control is drawn, so a pointer that is
taken anywhere else opens nothing.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from typing import NamedTuple

from check_native_overlay import F1, OK, SHORTCUT, Shown, native_offline

CANVAS = (640, 480)
# The main menu's controls, on its own canvas: Options at the bottom, OA's
# gear at the top, Play the Machine in the middle and the setup's Play.
OPTIONS = (553, 434)
GEAR = (604, 36)
MACHINE = (121, 298)
PLAY = (563, 432)
# The most the two pictures' channels may differ on the whole. The smaller one
# leaves out rows and columns, which a menu cut at its edges goes far past.
NEAR = 14


class Window(NamedTuple):
    """One window, and whether the player left it at its size."""

    size: tuple
    dragged: bool = False

    @property
    def fit(self):
        """Where the canvas lies: its left and top edge and its scale."""
        scale = min(self.size[0] / CANVAS[0], self.size[1] / CANVAS[1])
        return ((self.size[0] - CANVAS[0] * scale) / 2, (self.size[1] - CANVAS[1] * scale) / 2,
                scale)

    @property
    def name(self):
        """The window in words."""
        return f"{self.size[0]}x{self.size[1]}" + (" dragged" if self.dragged else "")


WHOLE = Window(CANVAS)
WINDOWS = (Window((852, 393)), Window((600, 340)), Window((852, 393), True),
           Window((500, 700), True), Window((480, 324), True))


def press(window, point):
    """A click in the window's pixels where a point of the canvas is drawn."""
    left, top, scale = window.fit
    at = {"x": int(left + (point[0] + 0.5) * scale), "y": int(top + (point[1] + 0.5) * scale),
          "space": "window"}
    return [{"kind": kind, **at} for kind in ("pointer_move", "button_down", "button_up")]


def play(command, keep, window, what, steps, interface="automatic"):
    """Runs the steps, one a frame, and returns what the window showed."""
    name = f"{window.name}, {what}"
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        inputs = home / "events.json"
        inputs.write_text(json.dumps({"steps": [
            {"frame": frame, "events": events} for frame, events in enumerate(steps, 2) if events
        ]}), encoding="utf-8")
        width, height = window.size
        stored = native_offline.preferences_text()
        stored += f'"open-annihilation.interface-size" "{interface}"\n'
        size = ["--resolution", f"{width}x{height}"]
        if window.dragged:
            size = []
            stored += ('"open-annihilation.window-place" '
                       f'"window {width}x{height} at 40,30 on 0,0,1024,768"\n')
        preferences = home / "preferences.conf"
        preferences.write_text(stored, encoding="utf-8")
        picture = home / "window.ppm"
        environment = dict(
            os.environ, HOME=folder, CFFIXED_USER_HOME=folder, XDG_DATA_HOME=str(home / "data"),
            XDG_CONFIG_HOME=str(home / "config"), SDL_VIDEO_DRIVER="dummy",
            SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software", OA_NOTE_LIBRARY="1")
        run = subprocess.run(
            [*command, *size, "--preferences-file", preferences, "--input-events", inputs,
             "--frames", str(len(steps) + 3), "--snapshot", picture],
            env=environment, capture_output=True, text=True, errors="replace", timeout=120,
            check=False)
        if run.returncode or not picture.is_file():
            sys.exit(f"{name}: exit status {run.returncode}\n{run.stdout}{run.stderr}")
        drawn = picture.read_bytes()
    if keep:
        (keep / (re.sub(r"[^\w]+", "-", name) + ".ppm")).write_bytes(drawn)
    shown = Shown(name, run.stdout, drawn)
    if shown.size != window.size:
        shown.fail(f"the window is {shown.size}, not {window.size}")
    return shown


def pixel(shown, x, y):
    """One pixel of a picture."""
    at = 3 * (y * shown.size[0] + x)
    return shown.pixels[at:at + 3]


def require_whole(window, small, whole):
    """The small window shows all of the whole one's picture, and black beside it."""
    left, top, scale = window.fit
    apart = count = 0
    for y in range(0, window.size[1], 3):
        for x in range(0, window.size[0], 3):
            across, down = (x + 0.5 - left) / scale, (y + 0.5 - top) / scale
            drawn = pixel(small, x, y)
            if 1 <= across < CANVAS[0] - 1 and 1 <= down < CANVAS[1] - 1:
                wanted = pixel(whole, int(across), int(down))
                apart += sum(abs(a - b) for a, b in zip(drawn, wanted)) / 3
                count += 1
            elif (across < -2 or down < -2 or across > CANVAS[0] + 2 or down > CANVAS[1] + 2) \
                    and any(drawn):
                small.fail(f"something is drawn beside the menu at {x},{y}")
    print(f"{small.name}: {apart / count:.1f} levels from the whole picture")
    if apart / count > NEAR:
        small.fail(f"the picture is {apart / count:.1f} levels from the whole one")


def check_window(command, keep, window, whole):
    """The menu, Options, the setup, OA's Settings and a battle in one window."""
    def run(what, *steps):
        return play(command, keep, window, what, steps)

    require_whole(window, run("menu"), whole["menu"])
    require_whole(window, run("options", press(window, OPTIONS)), whole["options"])
    require_whole(window, run("setup", press(window, MACHINE)), whole["setup"])
    settings = run("settings", press(window, GEAR))
    if settings.screens[-1:] != ["oa_settings"]:
        settings.fail(f"the gear opened {settings.screens}")
    x, y, width, height = settings.place(OK)
    if x < 0 or y < 0 or x + width > window.size[0] or y + height > window.size[1]:
        settings.fail(f"OK lies outside the window at {settings.place(OK)}")
    closed = run("settings closed", press(window, GEAR), settings.press(OK))
    if closed.screens[-1:] != ["mainmenu1"]:
        closed.fail(f"OK did not close Settings: {closed.screens}")
    skirmish = [press(window, MACHINE), press(window, PLAY)]
    run("battle", *skirmish, None, None)
    menu = run("battle menu", *skirmish, None, F1)
    if menu.screens[-1:] != ["f2menuskirmish"]:
        menu.fail(f"the battle's menu did not open: {menu.screens}")
    over = run("battle settings", *skirmish, None, F1, SHORTCUT)
    if over.screens[-1:] != ["oa_settings"]:
        over.fail(f"Settings did not open over the battle: {over.screens}")


def main():
    """Checks every window, each in its own thread."""
    reader = argparse.ArgumentParser(description=__doc__)
    reader.add_argument("--keep", type=Path, help="a folder for the windows' pictures")
    reader.add_argument("command", nargs="+", help="the game and its arguments, after --")
    options = reader.parse_args()
    if options.keep:
        options.keep.mkdir(parents=True, exist_ok=True)
    whole = {what: play(options.command, options.keep, WHOLE, what, steps) for what, steps in (
        ("menu", []), ("options", [press(WHOLE, OPTIONS)]), ("setup", [press(WHOLE, MACHINE)]))}
    with ThreadPoolExecutor(max_workers=4) as pool:
        checks = [pool.submit(check_window, options.command, options.keep, window, whole)
                  for window in WINDOWS]
        for check in checks:
            check.result()


if __name__ == "__main__":
    main()
