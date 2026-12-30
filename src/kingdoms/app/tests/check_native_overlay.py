#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Require Kingdoms' OA dialogs at the window's own pixels, over the menu and a battle.

Each window opens Settings, its language list and the Library from the main
menu and from a battle, by presses at the places the game says its controls
have (OA_NOTE_LIBRARY). The picture read back from the window must hold text
of the window's own pixel size there: the capitals of a button's caption are
measured, and grow with the dialog's scale alone, not with the menu's 640x480
picture. The Interface size preference sets that scale.
"""

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from typing import NamedTuple

from battle_steps import click, key

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline
from native_offline import quiet_environment

F1 = key(1073741882, 58)
ESCAPE = key(27, 41)
CONTROL = key(1073742048, 224)
# The main menu's OA icons and the way into a skirmish, on its own 640x480 canvas.
GEAR = click(604, 36)
BOOKS = click(544, 36)
SKIRMISH = [click(121, 298), click(563, 432)]
# Settings' key: Ctrl+, and on a Mac Cmd+, which alone opens it over a battle in play.
PRIMARY = key(1073742051, 227) if sys.platform == "darwin" else CONTROL
SHORTCUT = [PRIMARY[0], *key(44, 54), PRIMARY[1]]
OK = "settings.ok"
LANGUAGE = "settings.nav.language"
CHOICE = "settings.language"
GERMAN = "settings.language.de"
GAMES = "settings.nav.games"
LIBRARY = "settings.games.library.open"
CLOSE = "library.close"
# A row's box or link is within this part of its width, from the left.
ROW = 10
# The rows a button caption's capitals touch at each scale. A row that a
# round letter covers in part counts too.
CAPITALS = {100: 11, 150: 18, 200: 22}


class Window(NamedTuple):
    """One window and the scale its dialogs must have, as a percentage."""

    name: str
    points: tuple
    scale: int
    density: int = 1
    interface: str = "automatic"
    # The size comes from the player's stored Screen size, not --resolution.
    saved: bool = False
    german_classic: bool = False

    @property
    def pixels(self):
        """The window's size in its own pixels."""
        return tuple(side * self.density for side in self.points)


# Auto takes 150% in a window of 1200 lines while the modern fonts are on. The denser display draws the
# smaller window's arrangement with twice the pixels.
WINDOWS = (
    Window("800x600", (800, 600), 100, saved=True),
    Window("1600x1200", (1600, 1200), 150, saved=True),
    Window("800x600 at 2x", (800, 600), 200, density=2),
)
SIZES = (
    Window("1600x1200 at 100%", (1600, 1200), 100, interface="100"),
    Window("1600x1200 at 200%", (1600, 1200), 200, interface="200"),
)


class Shown:
    """What one run of the game wrote and drew."""

    def __init__(self, name, report, picture):
        self.name = name
        self.report = report
        self.screens = re.findall(r"^OA screen (\S+)", report, re.M)
        self.dialogs = re.findall(r"^Dialog (?!control )(\S+) (\d+)x(\d+) scale (\d+) at (.+)$",
                                  report, re.M)
        self.controls = {}
        for control, place in re.findall(r"^Dialog control (\S+) (.+)$", report, re.M):
            self.controls[control] = tuple(int(word) for word in place.split())
        header, size, _, self.pixels = picture.split(b"\n", 3)
        if header != b"P6":
            sys.exit(f"{name}: the snapshot is not a binary PPM")
        self.size = tuple(int(word) for word in size.split())

    def fail(self, message):
        """End the check with this run's report."""
        sys.exit(f"{self.name}: {message}\n{self.report}")

    def place(self, control):
        """A control's rectangle in the window's pixels."""
        if control not in self.controls:
            self.fail(f"no control {control}")
        return self.controls[control]

    def press(self, control, part=2):
        """A click on a control's middle, or at a smaller part of its width, in the window's pixels."""
        x, y, width, height = self.place(control)
        at = {"x": x + width // part, "y": y + height // 2, "space": "window"}
        return [{"kind": kind, **at} for kind in ("pointer_move", "button_down", "button_up")]

    def capitals(self, control):
        """The height of the caption drawn inside a button, in pixels."""
        x, y, width, height = self.place(control)
        inset = height // 5
        rows = []
        for row in range(y + inset, y + height - inset):
            start = 3 * (row * self.size[0] + x + inset)
            line = self.pixels[start:start + 3 * (width - 2 * inset)]
            rows.append([line[at:at + 3] for at in range(0, len(line), 3)])
        face = Counter(pixel for line in rows for pixel in line).most_common(1)[0][0]
        inked = [index for index, line in enumerate(rows)
                 if any(max(abs(a - b) for a, b in zip(pixel, face)) > 96 for pixel in line)]
        return inked[-1] - inked[0] + 1 if inked else 0


def play(command, keep, window, name, steps):
    """Run the steps in a window, one a frame, and return what it showed."""
    trace = name == "battle library"
    name = f"{window.name}, {name}"
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        inputs = home / "events.json"
        inputs.write_text(json.dumps({"steps": [
            {"frame": frame, "events": events} for frame, events in enumerate(steps, 2)
        ]}), encoding="utf-8")
        preferences = home / "preferences.conf"
        preferences.write_text(
            native_offline.preferences_text() + '"open-annihilation.modern-fonts" "1"\n'
            f'"open-annihilation.interface-size" "{window.interface}"\n', encoding="utf-8")
        if window.german_classic:
            with preferences.open("a", encoding="utf-8") as file:
                print('"open-annihilation.language" "de"', file=file)
                print('"open-annihilation.ui.look" "classic"', file=file)
        size = ["--resolution", "x".join(map(str, window.points))]
        if window.saved:
            size = []
            with preferences.open("a", encoding="utf-8") as file:
                print('"open-annihilation.screen-size" '
                      f'"{window.points[0]}x{window.points[1]}"', file=file)
        picture = home / "window.ppm"
        environment = quiet_environment(**native_offline.folders_in(home), OA_PIXEL_DENSITY=str(window.density),
                                        OA_NOTE_LIBRARY="1")
        if trace:
            environment["SDL_EVENT_LOGGING"] = "1"
        run = subprocess.run(
            [*command, *size, "--preferences-file", preferences, "--input-events", inputs,
             "--frames", str(len(steps) + 3), "--snapshot", picture],
            env=environment, capture_output=True, text=True, errors="replace", timeout=120,
            check=False)
        if run.returncode or not picture.is_file():
            sys.exit(f"{name}: exit status {run.returncode}\n{run.stdout}{run.stderr}")
        if trace:
            events = [line for line in run.stderr.splitlines() if "SDL_EVENT_MOUSE_BUTTON_" in line]
            for line in events[-2:]:
                print(f"{name}: {line}")
        drawn = picture.read_bytes()
    if keep:
        (keep / (re.sub(r"[^\w]+", "-", name) + ".ppm")).write_bytes(drawn)
    shown = Shown(name, run.stdout, drawn)
    if shown.size != window.pixels:
        shown.fail(f"the snapshot is {shown.size}, not {window.pixels}")
    return shown


def require_dialog(window, shown, screen, button):
    """The last dialog is the screen named, centred at the window's scale, its text at that size."""
    if not shown.screens or shown.screens[-1] != screen:
        shown.fail(f"the last screen is not {screen}: {shown.screens}")
    name, width, height, scale, place = shown.dialogs[-1]
    left, top, across, down = (int(word) for word in place.split())
    if name != screen or (int(width), int(height)) != window.pixels or int(scale) != window.scale:
        shown.fail(f"{shown.dialogs[-1]} is not {screen} on {window.pixels} at {window.scale}%")
    if left != (window.pixels[0] - across) // 2 or top != (window.pixels[1] - down) // 2:
        shown.fail(f"{screen} is not centred: {place}")
    height = shown.capitals(button)
    print(f"{shown.name}: {screen} at {place}, {scale}%, capitals {height} pixels high")
    if height == 0:
        shown.fail(f"{button} has no visible caption")
    # Classic uses the game's own lettering. The measured heights are for the modern fonts.
    wanted = CAPITALS[window.scale]
    if not window.german_classic and height != wanted:
        shown.fail(f"{button}'s capitals are {height} pixels high, not {wanted}")


def check_window(command, keep, window):
    """Open, work and close the dialogs over the main menu, then over a battle."""
    def run(name, *steps, profile=window):
        return play(command, keep, profile, name, steps)

    settings = run("settings", GEAR)
    require_dialog(window, settings, "oa_settings", OK)
    language = [settings.press(LANGUAGE)]
    page = run("language page", GEAR, *language)
    if GERMAN in page.controls:
        page.fail("the language list is open before its press")
    language.append(page.press(CHOICE, ROW))
    accept = settings.press(OK)
    battle = [*SKIRMISH, F1, SHORTCUT]

    # A press on OK closes Settings, and the Library opens from its own mark.
    books = run("library", GEAR, accept, BOOKS)
    require_dialog(window, books, "oa_library", CLOSE)
    if books.screens != ["oa_settings", "mainmenu1", "oa_library"]:
        books.fail(f"OK did not close Settings: {books.screens}")
    for name, opening in (("list", [GEAR]), ("battle list", battle)):
        opened = run(name, *opening, *language)
        require_dialog(window, opened, "oa_settings", OK)
        opened.place(GERMAN)

    # The locked folder hints wrap differently in a battle. In German Classic
    # at 150% the centre of the menu's Library button misses the battle's.
    profiles = [window]
    if window.scale == 150:
        profiles.append(window._replace(name=f"{window.name} German Classic", german_classic=True))
    for profile in profiles:
        menu = run("settings", GEAR, profile=profile) if profile.german_classic else settings
        opened = run("battle settings", *battle, profile=profile)
        require_dialog(profile, opened, "oa_settings", OK)
        if opened.place(OK) != menu.place(OK):
            opened.fail("OK lies elsewhere than over the main menu")

        def games_page(name, first, *start):
            """Find Games and its Library button over the same menu that will take the click."""
            sections = first.press(LANGUAGE)[:1] + [{"kind": "wheel", "dx": 0, "dy": -1}] * 40
            steps = [*start, sections]
            steps.append(run(f"{name} sections", *steps, profile=profile).press(GAMES))
            steps.append(first.press(OK, 6)[:1] + [{"kind": "wheel", "dx": 0, "dy": -1}] * 80)
            return steps, run(f"{name} Games", *steps, profile=profile)

        _, front = games_page("menu", menu, GEAR)
        steps, page = games_page("battle", opened, *battle, opened.press(OK), SHORTCUT)
        press = page.press(LIBRARY)
        fought = run("battle library", *steps, press, profile=profile)
        print(f"{fought.name}: {LIBRARY} menu {front.place(LIBRARY)}, battle {page.place(LIBRARY)}, "
              f"pressed ({press[0]['x']}, {press[0]['y']}), screens {fought.screens}")
        if fought.place(LIBRARY) != page.place(LIBRARY):
            fought.fail("the Library button moved between the battle probe and the press")
        if fought.screens[-4:] != ["oa_settings", "f2menuskirmish", "oa_settings", "oa_library"]:
            fought.fail(f"OK and Games did not reach the Library: {fought.screens}")
        require_dialog(profile, fought, "oa_library", CLOSE)


def main():
    """Check every window, each in its own thread."""
    reader = argparse.ArgumentParser(description=__doc__)
    reader.add_argument("--keep", type=Path, help="a folder for the windows' pictures")
    reader.add_argument("command", nargs="+", help="the game and its arguments, after --")
    options = reader.parse_args()
    if options.keep:
        options.keep.mkdir(parents=True, exist_ok=True)

    def size(window):
        """Interface size draws the same window's Settings at the size chosen."""
        require_dialog(window, play(options.command, options.keep, window, "settings", [GEAR]),
                       "oa_settings", OK)

    with ThreadPoolExecutor(max_workers=3) as pool:
        checks = [pool.submit(check_window, options.command, options.keep, window)
                  for window in WINDOWS]
        checks += [pool.submit(size, window) for window in SIZES]
        for check in checks:
            check.result()


if __name__ == "__main__":
    main()
