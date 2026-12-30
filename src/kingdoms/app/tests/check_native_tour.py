#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Walk the welcome tour over Kingdoms' main menu, in small and large windows.

Each run starts with a profile that has finished Total Annihilation's welcome
and none of Kingdoms'. The welcome is one for both games, so a start without
--first-run says that it is done and asks nothing again. --first-run asks for
the tour. The language and online features steps
cover the menu, and every step says which of three it is. The buttons step
leaves the two OA buttons as the menu draws them, darkens the menu around
them, and names both on a card. Start playing and Skip leave
a menu whose buttons work. On that first start the two pages come before the
logo film. The next start of the same profile shows no tour and plays the
film first. A language chosen on the first step is the game's from there on, and so
is a pack that a registry on 127.0.0.1 serves, once it has arrived. Until
then the language step takes no press on Next. With online features turned off
the language step says that packs stay offline. SHOW AGAIN in Settings brings
the tour back. Next on every step keeps each answer that is stored, as the
first game's welcome left it for the game that is added later.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from functools import partial
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from battle_steps import click, key

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline
from native_offline import quiet_environment
import native_pack_registry as packs

ENTER = key(13, 40)
ESCAPE = key(27, 41)
RIGHT = key(0x4000004F, 79)
LEFT = key(0x40000050, 80)
# The main menu's OA icons, on its own 640x480 canvas.
GEAR = click(604, 36)
BOOKS = click(544, 36)
MENU = (640, 480)
WINDOWS = ((640, 480), (1280, 960), (1920, 1080), (2560, 1080))
FORCED = ("--first-run",)
TOTALA = '"open-annihilation.first-run" "done"'
KINGDOMS = '"open-annihilation.kingdoms.first-run" "done"'
GERMAN_STORED = '"open-annihilation.language" "de"'
# The preferences the steps store, and a profile's first line.
ANSWERS = ("open-annihilation.language", "open-annihilation.content-updates",
           "open-annihilation.install-id.coreprime", "open-annihilation.update-check")
HEADER = native_offline.preferences_text().splitlines()[0]
CHOSEN = "first-run.language.next"
GERMAN = "first-run.language.card.de"
CHOOSE_IN_GERMAN = "Wähle deine Sprache."
ONLINE_IN_GERMAN = "Downloads und Updates"
OFFLINE = "Downloads are off, so language packs stay offline."
NEXT = "first-run.online.next"
BACK_OF_LANGUAGE = "first-run.language.back"
ONLINE_BACK = "first-run.online.back"
SKIP = "first-run.online.skip"
TURN_ON = "first-run.online.on"
NOT_NOW = "first-run.online.not-now"
START = "first-run.buttons.start"
BACK = "first-run.buttons.back"
# A pack in the game's own letters, which has none of the interface's words.
PACK, PACK_NAME = "en-XA", "Ridge English"
PACK_CARD = "first-run.language.card.en-xa"
PACK_STORED = f'"open-annihilation.language" "{PACK}"'
MANIFEST = f"""oalang: 1
tag: {PACK}
name: {PACK_NAME}
english-name: {PACK_NAME}
word: Ridge
version: "1.0"
locales: [{PACK}]
fallbacks: []
text: {{needs: game-fonts}}
requires: {{engine: ">= 0.0.1"}}
"""
# The same pack with a font of its own, which is no font: the game says so when it opens it.
FONT = "letters.ttf"
MANIFEST_WITH_FONT = MANIFEST.replace(
    "game-fonts}\n", f"modern-fonts}}\nfonts: [{{file: {FONT}, role: letters}}]\n")
FONT_OPENED = "open-annihilation: the language font "
# The title of each button's card.
CARDS = ("Library", "Settings")
HINT = "Walk through the language, online features and the OA buttons again."
LANGUAGE, ONLINE, BUTTONS = (
    "showing step " + step for step in ("language", "online", "buttons"))
FILM = "Movies\\logo.bik finished. MainMenu1.gui"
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

    def __init__(self, name, report, picture, stored, errors):
        self.name = name
        self.errors = errors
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

    def press(self, control):
        """A click on a control's middle."""
        if control not in self.controls:
            self.fail(f"no control {control}")
        x, y, width, height = self.controls[control]
        at = {"x": x + width // 2, "y": y + height // 2, "space": "window"}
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


def play(command, keep, window, name, steps, options=FORCED, stored=profile(TOTALA),
         prepare=None):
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
        if prepare:
            prepare(home)
        picture = home / "window.ppm"
        environment = quiet_environment(**native_offline.folders_in(home), OA_NOTE_LIBRARY="1")
        run = subprocess.run(
            [*command, *options, "--resolution", size, "--preferences-file", preferences,
             "--data-dir", home / "data",
             "--input-events", inputs, "--frames", str(len(steps) + 7), "--snapshot", picture],
            env=environment, capture_output=True, text=True, errors="replace", timeout=120,
            check=False)
        if run.returncode or not picture.is_file():
            sys.exit(f"{name}: exit status {run.returncode}\n{run.stdout}{run.stderr}")
        drawn = picture.read_bytes()
        kept = preferences.read_text(encoding="utf-8")
    if keep:
        (keep / (re.sub(r"[^\w]+", "-", name) + ".ppm")).write_bytes(drawn)
    shown = Shown(name, run.stdout, drawn, kept, run.stderr)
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
    # Total Annihilation's welcome was answered, and it counts here too.
    plain.require(screens=[], tour=["not showing: done"])
    language = run("language")
    language.require(screens=["oa_first_run"], tour=[LANGUAGE])
    walk = [language.press(CHOSEN)]
    online = run("online features", *walk)
    online.require(screens=["oa_first_run"], tour=[LANGUAGE, ONLINE])
    for step in (language, online):
        for button in ("library", "settings"):
            place = plain.in_window(button, 0)
            if step.block(*place) == plain.block(*place):
                step.fail(f"the menu's {button} button still shows")
        require_marks(step, absent=[KINGDOMS])

    walk += [online.press(TURN_ON), online.press(NEXT)]
    buttons = run("buttons", *walk)
    every = [LANGUAGE, ONLINE, BUTTONS]
    buttons.require(screens=["oa_first_run"], tour=every)
    require_spotlight(buttons, plain)
    # The choice is stored on Next; the tour is done only at its end.
    require_marks(buttons, TOTALA, '"open-annihilation.content-updates" "automatically"',
                  '"open-annihilation.update-check" "automatically"', absent=[KINGDOMS])

    walk.append(buttons.press(START))
    played = run("start playing", *walk)
    played.require(screens=["oa_first_run", "mainmenu1"], tour=every)
    require_marks(played, TOTALA, KINGDOMS)
    # The menu is the one without a tour, and its buttons take a press.
    used = run("library", *walk, BOOKS)
    used.require(screens=["oa_first_run", "mainmenu1", "oa_library"], tour=every)
    # The next start of the profile that Start playing left.
    again = run("second start", GEAR, options=(), stored=played.stored)
    again.require(screens=["oa_settings"], tour=["not showing: done"])
    if "showing step" in again.report:
        again.fail("a second start shows a page")


def check_ways(command, keep):
    """Skip, the keys and Back, in one window."""
    window = WINDOWS[0]

    def run(name, *steps, **start):
        return play(command, keep, window, name, steps, **start)

    language = run("ways: language")
    chosen = language.press(CHOSEN)
    online = run("ways: online", chosen)
    skipped = run("ways: skip", chosen, online.press(SKIP), GEAR)
    skipped.require(screens=["oa_first_run", "mainmenu1", "oa_settings"],
                    tour=[LANGUAGE, ONLINE])
    require_marks(skipped, TOTALA, KINGDOMS, '"open-annihilation.update-check" "never"')

    # Escape and Back have nothing to go back to on the first step, and Escape ends the last.
    walk = [ESCAPE, language.press(BACK_OF_LANGUAGE), chosen, online.press(NEXT)]
    last = run("ways: keys", *walk, ESCAPE)
    last.require(screens=["oa_first_run", "mainmenu1"],
                 tour=[LANGUAGE, ONLINE, BUTTONS])
    require_marks(last, KINGDOMS, '"open-annihilation.content-updates" "never"')
    back = run("ways: back", *walk, last.press(BACK))
    back.require(screens=["oa_first_run"], tour=[LANGUAGE, ONLINE, BUTTONS, ONLINE])
    first = run("ways: back to the language", chosen, online.press(ONLINE_BACK))
    first.require(screens=["oa_first_run"], tour=[LANGUAGE, ONLINE, LANGUAGE])
    entered = run("ways: enter", *walk, ENTER)
    entered.require(screens=["oa_first_run", "mainmenu1"], tour=last.tour)


def answers(language, content, install_id, update):
    """The lines that store these answers of the welcome; None stores none."""
    kept = zip(ANSWERS, (language, content, install_id, update))
    return [f'"{name}" "{value}"' for name, value in kept if value is not None]


# What a player may have stored before the welcome shows, none of it what a
# first start has. The pack is not installed, so the game shows English.
KEPT = (answers("de", "never", "off", "when-asked"),
        answers("system", "library", None, "when-asked"),
        answers(PACK, "library", None, "never"),
        answers("en", "never", None, "when-asked"),
        answers("de", "library", "off", "never"))


def check_kept(command, keep, stored):
    """Next on every step, over these stored answers."""
    def run(name, *steps):
        return play(command, keep, WINDOWS[0], f"kept, {name}, {' '.join(stored)}", steps,
                    stored="\n".join((HEADER, TOTALA, *stored)) + "\n")

    walk = [run("language").press(CHOSEN)]
    walk.append(run("online", *walk).press(NEXT))
    walk.append(run("buttons", *walk).press(START))
    ended = run("end", *walk)
    ended.require(screens=["oa_first_run", "mainmenu1"], tour=[LANGUAGE, ONLINE, BUTTONS])
    require_marks(ended, TOTALA, KINGDOMS)
    left = [line for line in ended.stored.splitlines()
            if line.split(" ")[0].strip('"') in ANSWERS]
    if sorted(left) != sorted(stored):
        ended.fail(f"Next stored {left} over {stored}")
    print(f"{ended.name}: Next kept every answer")


def check_language(command, keep):
    """A language chosen on the first step, on the steps after it and in the game."""
    def run(name, *steps, **start):
        return play(command, keep, WINDOWS[0], name, steps, **start)

    language = run("languages: first")
    german = [language.press(GERMAN), []]
    turned = run("languages: turned", *german)
    if CHOOSE_IN_GERMAN not in turned.lines:
        turned.fail("the step does not speak the language in its middle")
    require_marks(turned, absent=[GERMAN_STORED])
    german.append(turned.press(CHOSEN))
    online = run("languages: online", *german)
    require_marks(online, GERMAN_STORED)
    if ONLINE_IN_GERMAN not in " ".join(online.lines):
        online.fail("online features are not in the language chosen")
    # The next start has it in the middle, and shows its menu in it.
    later = run("languages: next start", stored=online.stored)
    if CHOOSE_IN_GERMAN not in later.lines:
        later.fail("the next start does not open on the language chosen")


def check_online_off(command, keep):
    """Not now on online features, and what the language step then says of packs."""
    # Content updates at the Library's opening are online features turned on.
    stored = native_offline.preferences_text(catalogue="library") + TOTALA + "\n"

    def run(name, *steps):
        return play(command, keep, WINDOWS[0], name, steps, stored=stored)

    language = run("off: language")
    walk = [language.press(CHOSEN)]
    online = run("off: online", *walk)
    walk += [online.press(NOT_NOW), online.press(NEXT)]
    buttons = run("off: buttons", *walk)
    walk += [buttons.press(BACK), online.press(ONLINE_BACK)]
    back = run("off: back to the language", *walk)
    back.require(tour=[LANGUAGE, ONLINE, BUTTONS, ONLINE, LANGUAGE])
    if OFFLINE not in " ".join(back.lines):
        back.fail("the language step does not say that downloads are off")


def check_pack(command, keep, tool):
    """A pack asked for on the first step, and Next pressed while it downloads."""
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder) / "registry"
        source = Path(folder) / PACK
        work.mkdir()
        source.mkdir()
        (source / "language.yaml").write_text(MANIFEST, encoding="utf-8")
        facts = {"english_name": PACK_NAME, "word": "Ridge", "locales": [PACK], "fallbacks": [],
                 "needs": "game-fonts", "requires": {"engine": ">= 0.0.1"}}
        registry = packs.PackRegistry(
            tool, work, [(source, "oalang", PACK_NAME, facts)], packs.language_entries(),
            registry="ridge")

        def prepare(home):
            """Adds the registry to the player's folder, which is beside the preferences."""
            registry.add_to(home / "Open Annihilation")

        def run(name, *steps):
            return play(command, keep, WINDOWS[0], name, steps,
                        options=(*FORCED, "--check-first-run"), prepare=prepare,
                        stored="".join((native_offline.preferences_text().replace(
                            '"open-annihilation.content-updates" "never"',
                            '"open-annihilation.content-updates" "automatically"'),
                            TOTALA, "\n")))

        try:
            # The cards on screen when the catalogue arrives keep their places,
            # and the pack joins behind them.
            shown = run("pack: behind the shown cards")
            if PACK_CARD in shown.controls:
                shown.fail("the pack took the place of a card on screen")
            # The Right key chooses the next card at once, however far the row of
            # cards has turned on screen, and Return takes the chosen one.
            walk = [RIGHT, RIGHT, RIGHT]
            turned = run("pack: turned to", *walk)
            if PACK_CARD not in turned.controls:
                turned.fail("the pack is not offered")
            require_marks(turned, absent=[PACK_STORED])
            # It names no game. Of the packs that name one, Kingdoms' is offered too,
            # and Total Annihilation's is not: the row of cards goes round without it.
            offered = {card for cards in range(1, 9)
                       for card in run(f"pack: {cards} cards on", *[RIGHT] * cards).controls}
            own, other = (f"first-run.language.card.{packs.LANGUAGES[game][0]}"
                          for game in ("kingdoms", "totala"))
            if own not in offered or other in offered:
                turned.fail(f"the language step offers {sorted(offered)}")
            # Next in the frame that asks for the pack comes before a byte of it, and
            # is not taken. The game then changes with nothing more pressed.
            asked = [*walk, ENTER + turned.press(CHOSEN), []]
            waited = run("pack: next while it downloads", *asked)
            waited.require(tour=[LANGUAGE])
            require_marks(waited, PACK_STORED)
            went_on = run("pack: next once it is here", *asked, turned.press(CHOSEN), [])
            went_on.require(tour=[LANGUAGE, ONLINE])
            require_marks(went_on, PACK_STORED)
        finally:
            registry.close()


def check_preview(command, keep):
    """An installed pack's font is opened once its card is in the middle, before it is taken."""
    def prepare(home):
        folder = home / "Open Annihilation" / "Languages" / PACK
        (folder / "fonts").mkdir(parents=True)
        (folder / "language.yaml").write_text(MANIFEST_WITH_FONT, encoding="utf-8")
        (folder / "fonts" / FONT).write_bytes(b"not a font")

    def run(name, *steps):
        return play(command, keep, WINDOWS[0], name, steps, prepare=prepare)

    # The row of cards goes round, and the pack's is the last.
    away = run("preview: another card", [])
    if FONT_OPENED in away.errors:
        away.fail("the font of a pack that is not shown was opened")
    shown = run("preview: the pack's card", LEFT, [], [])
    require_marks(shown, absent=[PACK_STORED])
    if PACK_CARD not in shown.controls or FONT_OPENED not in shown.errors:
        shown.fail(f"the pack's own font does not draw its preview: {shown.errors}")


def check_film(command, keep):
    """The first start's two pages come before the logo, and the next start has no page.

    The other runs of this check skip the film. These two do not.
    """
    command = [word for word in command if word != "--skip-intro"]

    def run(name, *steps, **start):
        return play(command, keep, WINDOWS[0], name, steps, **start)

    language = run("film: language")
    walk = [language.press(CHOSEN)]
    online = run("film: online", *walk)
    walk += [online.press(TURN_ON), online.press(NEXT)]
    buttons = run("film: buttons", *walk)
    played = run("film: start", *walk, buttons.press(START))
    online_at = played.report.find("first-run: " + ONLINE)
    buttons_at = played.report.find("first-run: " + BUTTONS)
    film_at = played.report.find(FILM)
    if not 0 <= online_at < buttons_at < film_at:
        played.fail("the pages do not come before the film")
    print(f"{played.name}: the pages come before the film")
    again = run("film: second start", options=(), stored=played.stored)
    if "showing step" in again.report:
        again.fail("a second start shows a page")
    film_at = again.report.find(FILM)
    gate_at = again.report.find("first-run: not showing: done")
    if film_at < 0 or gate_at < 0 or film_at > gate_at:
        again.fail("a second start does not play the film before the menu")
    print(f"{again.name}: no page, and the film is first")


def check_again(command, keep):
    """SHOW AGAIN in Settings, for a player who has seen the tour."""
    def run(name, *steps, **start):
        return play(command, keep, WINDOWS[0], name, steps, **start)

    done = {"options": (), "stored": profile(TOTALA, KINGDOMS)}
    # System is near the end of the section list, which scrolls.
    entry = run("again: settings", GEAR, **done).press("settings.nav.controls")
    to_the_end = entry[:1] + [{"kind": "wheel", "dx": 0, "dy": -9}]
    pages = run("again: the end of the sections", GEAR, to_the_end, **done)
    system = pages.press("settings.nav.system")
    page = run("again: system", GEAR, to_the_end, system, **done)
    # The row's hint names the tour's steps.
    if HINT not in " ".join(page.lines):
        page.fail(f"Welcome setup's hint is not {HINT!r}")
    show = page.press("settings.first-run")
    accepted = run("again: show", GEAR, to_the_end, system, show, page.press("settings.ok"), [], **done)
    accepted.require(screens=["oa_settings", "mainmenu1", "oa_first_run"],
                     tour=["not showing: done", LANGUAGE])
    require_marks(accepted, absent=[TOTALA, KINGDOMS])


def main():
    """Check every window, and every way through the tour."""
    reader = argparse.ArgumentParser(description=__doc__)
    reader.add_argument("--keep", type=Path, help="a folder for the windows' pictures")
    reader.add_argument("--tool", help="oa-tool, which packs and signs; no pack without it")
    reader.add_argument("command", nargs="+", help="the game and its arguments, after --")
    options = reader.parse_args()
    if options.keep:
        options.keep.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(max_workers=4) as pool:
        checks = [pool.submit(check_window, options.command, options.keep, window)
                  for window in WINDOWS]
        checks += [pool.submit(check, options.command, options.keep)
                   for check in (check_ways, check_language, check_online_off, check_preview,
                                 check_again, check_film)]
        checks += [pool.submit(check_kept, options.command, options.keep, stored)
                   for stored in KEPT]
        if options.tool:
            checks.append(pool.submit(check_pack, options.command, options.keep, options.tool))
        for check in checks:
            check.result()


if __name__ == "__main__":
    main()
