#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Walk the welcome tour over Kingdoms' main menu, in small and large windows.

Each run starts with a profile that has finished Total Annihilation's welcome
and none of Kingdoms'. --first-run asks for the tour, which a run nobody
watches does not show by itself. The online features step covers the menu.
The buttons step leaves the two OA buttons as the menu draws them, darkens
the menu around them, and names both on a card. Start playing and Skip leave
a menu whose buttons work, and the next start of the same profile shows no
tour. SHOW AGAIN in Settings brings it back.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from functools import partial
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from battle_steps import click, key

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline

ENTER = key(13, 40)
ESCAPE = key(27, 41)
# The main menu's OA icons, on its own 640x480 canvas.
GEAR = click(604, 36)
BOOKS = click(544, 36)
MENU = (640, 480)
WINDOWS = ((640, 480), (1280, 960), (1920, 1080))
FORCED = ("--first-run",)
TOTALA = '"open-annihilation.first-run" "done"'
KINGDOMS = '"open-annihilation.kingdoms.first-run" "done"'
NEXT = "first-run.online.next"
SKIP = "first-run.online.skip"
TURN_ON = "first-run.online.on"
START = "first-run.buttons.start"
BACK = "first-run.buttons.back"
# The title of each button's card.
CARDS = ("Library", "Settings")
HINT = "Walk through online features and the OA buttons again."
# The drawn icon is this many points in from the button's edge, and the ring
# around it is drawn on the icon's outer points.
INSET = 10
# The menu is looked at in a strip between these many points past a button's
# edge, outside the spotlight's own margin, and keeps at most this much of
# its light.
NEAR, FAR = 5, 8
DIMMED = 0.6


class Shown:
    """What one run of the game wrote, drew and stored."""

    def __init__(self, name, report, picture, stored):
        self.name = name
        self.report = report
        self.stored = stored
        self.screens = re.findall(r"^OA screen (\S+)", report, re.M)
        self.tour = re.findall(r"^first-run: (.+)$", report, re.M)
        self.lines = re.findall(r"^Dialog line (.+)$", report, re.M)
        self.controls = {
            control: tuple(int(word) for word in place.split())
            for control, place in re.findall(r"^Dialog control (\S+) (.+)$", report, re.M)}
        self.buttons = {
            button: tuple(map(int, place)) for button, *place in re.findall(
                r"^OA button oa\.(\S+) .+ (\d+),(\d+) (\d+)x(\d+)$", report, re.M)}
        header, size, _, self.pixels = picture.split(b"\n", 3)
        if header != b"P6":
            sys.exit(f"{name}: the snapshot is not a binary PPM")
        self.size = tuple(int(word) for word in size.split())

    def fail(self, message):
        """End the check with this run's report."""
        sys.exit(f"{self.name}: {message}\n{self.report}")

    def require(self, **wanted):
        """The run's screens, tour lines or stored preferences are those given."""
        for what, value in wanted.items():
            if getattr(self, what) != value:
                self.fail(f"{what} are {getattr(self, what)}, not {value}")

    def press(self, control, from_right=None):
        """A click on a control's middle, or this many pixels in from its right."""
        if control not in self.controls:
            self.fail(f"no control {control}")
        x, y, width, height = self.controls[control]
        across = width // 2 if from_right is None else width - from_right
        at = {"x": x + across, "y": y + height // 2, "space": "window"}
        return [{"kind": kind, **at} for kind in ("pointer_move", "button_down", "button_up")]

    def in_window(self, button, points):
        """A menu button's rectangle in the window, larger by some points."""
        if button not in self.buttons:
            self.fail(f"the main menu has no {button} button")
        scale = min(self.size[0] / MENU[0], self.size[1] / MENU[1])
        across, down = ((self.size[axis] - MENU[axis] * scale) / 2 for axis in (0, 1))
        x, y, width, height = self.buttons[button]
        return tuple(round(edge) for edge in (
            across + scale * (x - points), down + scale * (y - points),
            across + scale * (x + width + points), down + scale * (y + height + points)))

    def block(self, left, top, right, bottom):
        """The pixels of a rectangle, row by row."""
        return b"".join(self.pixels[3 * (row * self.size[0] + left):3 * (row * self.size[0] + right)]
                        for row in range(top, bottom))


def profile(*lines):
    """The preferences of a player whose starts fetch nothing, with these lines."""
    return native_offline.preferences_text() + "".join(line + "\n" for line in lines)


def play(command, keep, window, name, steps, options=FORCED, stored=profile(TOTALA)):
    """Run the steps in a window, one a frame, and return what it showed."""
    size = "x".join(map(str, window))
    name = f"{size}, {name}"
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        inputs = home / "events.json"
        # The menu settles on the second frame, and the tour opens on the third.
        inputs.write_text(json.dumps({"steps": [
            {"frame": frame, "events": events} for frame, events in enumerate(steps, 5)
        ]}), encoding="utf-8")
        preferences = home / "preferences.conf"
        preferences.write_text(stored, encoding="utf-8")
        picture = home / "window.ppm"
        environment = dict(
            os.environ, HOME=folder, XDG_DATA_HOME=str(home / "data"),
            XDG_CONFIG_HOME=str(home / "config"), SDL_VIDEO_DRIVER="dummy",
            SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software", OA_NOTE_LIBRARY="1")
        run = subprocess.run(
            [*command, *options, "--resolution", size, "--preferences-file", preferences,
             "--input-events", inputs, "--frames", str(len(steps) + 7), "--snapshot", picture],
            env=environment, capture_output=True, text=True, errors="replace", timeout=120,
            check=False)
        if run.returncode or not picture.is_file():
            sys.exit(f"{name}: exit status {run.returncode}\n{run.stdout}{run.stderr}")
        drawn = picture.read_bytes()
        kept = preferences.read_text(encoding="utf-8")
    if keep:
        (keep / (re.sub(r"[^\w]+", "-", name) + ".ppm")).write_bytes(drawn)
    shown = Shown(name, run.stdout, drawn, kept)
    if shown.size != window:
        shown.fail(f"the snapshot is {shown.size}, not {window}")
    return shown


def require_marks(shown, *there, absent=()):
    """The profile holds these lines, and none of the absent ones."""
    for line in there:
        if line not in shown.stored:
            shown.fail(f"the profile has no {line}:\n{shown.stored}")
    for line in absent:
        if line in shown.stored:
            shown.fail(f"the profile has {line}:\n{shown.stored}")


def require_dimmed(shown, plain, rectangle, what):
    """The menu is drawn darker there than without the tour."""
    light, before = (sum(picture.block(*rectangle)) for picture in (shown, plain))
    if light > DIMMED * before:
        shown.fail(f"{what} keeps {light} of its light, {before} without the tour")


def require_spotlight(shown, plain):
    """Both OA buttons show as the menu draws them, and the menu is dark around them."""
    for button in ("library", "settings"):
        around = partial(plain.in_window, button)
        inside = around(-INSET)
        if shown.block(*inside) != plain.block(*inside):
            shown.fail(f"the {button} button at {inside} is not the menu's")
        left, top, right, bottom = around(0)
        near, far = around(NEAR), around(FAR)
        # The cards lie to the left and below, so the menu shows over and to the right.
        require_dimmed(shown, plain, (left, far[1], right, near[1]), f"the menu over {button}")
        require_dimmed(shown, plain, (near[2], top, far[2], bottom), f"the menu beside {button}")
        print(f"{shown.name}: {button} shows at {inside}, the menu around it is dark")
    for words in CARDS:
        if words not in shown.lines:
            shown.fail(f"no card says {words!r}")


def check_window(command, keep, window):
    """Walk the tour in one window, to a menu that works and to the next start."""
    def run(name, *steps, **start):
        return play(command, keep, window, name, steps, **start)

    plain = run("no tour", options=())
    plain.require(screens=[], tour=[])
    online = run("online features")
    online.require(screens=["oa_first_run"], tour=["showing step online"])
    for button in ("library", "settings"):
        place = plain.in_window(button, 0)
        if online.block(*place) == plain.block(*place):
            online.fail(f"the menu's {button} button still shows")
    require_marks(online, absent=[KINGDOMS])

    walk = [online.press(TURN_ON), online.press(NEXT)]
    buttons = run("buttons", *walk)
    both = ["showing step online", "showing step buttons"]
    buttons.require(screens=["oa_first_run"], tour=both)
    require_spotlight(buttons, plain)
    # The choice is stored on Next; the tour is done only at its end.
    require_marks(buttons, TOTALA, '"open-annihilation.content-updates" "automatically"',
                  '"open-annihilation.update-check" "automatically"', absent=[KINGDOMS])

    walk.append(buttons.press(START))
    played = run("start playing", *walk)
    played.require(screens=["oa_first_run", "mainmenu1"], tour=both)
    require_marks(played, TOTALA, KINGDOMS)
    # The menu is the one without a tour, and its buttons take a press.
    used = run("library", *walk, BOOKS)
    used.require(screens=["oa_first_run", "mainmenu1", "oa_library"], tour=both)
    # The next start of the profile that Start playing left.
    again = run("second start", GEAR, options=(), stored=played.stored)
    again.require(screens=["oa_settings"], tour=["not showing: done"])


def check_ways(command, keep):
    """Skip, the keys and Back, in one window."""
    window = WINDOWS[0]

    def run(name, *steps, **start):
        return play(command, keep, window, name, steps, **start)

    online = run("ways: online")
    skipped = run("ways: skip", online.press(SKIP), GEAR)
    skipped.require(screens=["oa_first_run", "mainmenu1", "oa_settings"],
                    tour=["showing step online"])
    require_marks(skipped, TOTALA, KINGDOMS, '"open-annihilation.update-check" "never"')

    # Next stores the whole choice where only part of it was stored.
    partly = run("ways: partly on", online.press(NEXT), stored="".join(
        (native_offline.preferences_text("library"), TOTALA, "\n")))
    partly.require(tour=["showing step online", "showing step buttons"])
    require_marks(partly, '"open-annihilation.content-updates" "automatically"',
                  '"open-annihilation.update-check" "automatically"')

    # Escape has nothing to go back to on the first step and ends the last.
    walk = [ESCAPE, online.press(NEXT)]
    last = run("ways: keys", *walk, ESCAPE)
    last.require(screens=["oa_first_run", "mainmenu1"],
                 tour=["showing step online", "showing step buttons"])
    require_marks(last, KINGDOMS, '"open-annihilation.content-updates" "never"')
    back = run("ways: back", *walk, last.press(BACK))
    back.require(screens=["oa_first_run"], tour=[
        "showing step online", "showing step buttons", "showing step online"])
    entered = run("ways: enter", *walk, ENTER)
    entered.require(screens=["oa_first_run", "mainmenu1"], tour=last.tour)


def check_again(command, keep):
    """SHOW AGAIN in Settings, for a player who has seen the tour."""
    def run(name, *steps, **start):
        return play(command, keep, WINDOWS[0], name, steps, **start)

    done = {"options": (), "stored": profile(TOTALA, KINGDOMS)}
    pages = run("again: settings", GEAR, **done)
    system = pages.press("settings.nav.system")
    page = run("again: system", GEAR, system, **done)
    # The row's hint names the tour's own two steps.
    if HINT not in " ".join(page.lines):
        page.fail(f"Welcome setup's hint is not {HINT!r}")
    # The row's button is at its right.
    show = page.press("settings.first-run", from_right=20)
    accepted = run("again: show", GEAR, system, show, page.press("settings.ok"), [], **done)
    accepted.require(screens=["oa_settings", "mainmenu1", "oa_first_run"],
                     tour=["not showing: done", "showing step online"])
    require_marks(accepted, TOTALA, absent=[KINGDOMS])


def main():
    """Check every window, and every way through the tour."""
    reader = argparse.ArgumentParser(description=__doc__)
    reader.add_argument("--keep", type=Path, help="a folder for the windows' pictures")
    reader.add_argument("command", nargs="+", help="the game and its arguments, after --")
    options = reader.parse_args()
    if options.keep:
        options.keep.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(max_workers=4) as pool:
        checks = [pool.submit(check_window, options.command, options.keep, window)
                  for window in WINDOWS]
        checks += [pool.submit(check, options.command, options.keep)
                   for check in (check_ways, check_again)]
        for check in checks:
            check.result()


if __name__ == "__main__":
    main()
