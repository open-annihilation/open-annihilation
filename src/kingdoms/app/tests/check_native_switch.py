#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Operate the installed Kingdoms menus and their Games page with device events."""

import contextlib
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline
from native_offline import quiet_environment
from check_native_overlay import BOOKS, Shown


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

    # With no battle on, F2 and a pad's Start open no battle menu, wherever the pointer is.
    for x, y in ((320, 300), (121, 298), (518, 300)):
        step([dict(kind="pointer_move", x=x, y=y)] + tap(device, "pause"))
        step([])
    # The touch points are the corners of the icons, and the points just
    # outside them, which press nothing.

    # The pad's focus walks the menu's own controls, then the marks, so from
    # none the last mark is one step back and the Library two.
    if device == "pad":
        step(tap(device, "left"))
        step(choose(device, "left", None), LOCKED if locked else GAMES)
    if device == "touch":
        for point in [(36, 444)] + [(x, 36) for x in range(576, 580)]:
            step(tap(device, "accept", point))
    if device != "pad":
        step(choose(device, "right", (520, 12)), LOCKED if locked else GAMES)
    if locked:
        step(choose(device, None, (505, 150)))
    step(tap(device, "cancel", (520, 382)), menu)
    # Closing a dialog restores the mark that opened it.
    step(choose(device, "right", (627, 59)), "oa_settings")
    step(tap(device, "cancel", (454, 377)), menu)
    step(choose(device, "left", (567, 59)), LOCKED if locked else GAMES)
    step(tap(device, "cancel", (520, 382)), menu)
    if not locked:
        # The same button opens Games again, and Play there starts the other game.
        step(tap(device, "space" if device == "key" else "accept", (544, 36)), GAMES)
        # Games' first action is Total Annihilation's Play.
        step(choose(device, "tab" if device == "key" else "right", (505, 150)), "oa_game-switch")
        step(choose(device, "right", (480, 288)))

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
        env = quiet_environment(**native_offline.folders_in(home, "offline-data"))
        run = subprocess.run(command, env=env, timeout=60, capture_output=True,
                             encoding="utf-8", errors="replace", check=False)
        actual = [line.removeprefix("OA screen ") for line in run.stdout.splitlines()
                  if line.startswith("OA screen ")]
        buttons = [line for line in run.stdout.splitlines() if line.startswith("OA button ")]
        marks = ["OA button oa.library Library / Games 520,12 48x48",
                 "OA button oa.settings Open Annihilation settings 580,12 48x48"]
        if buttons != marks:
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
        script = root / "open.json"
        script.write_text(json.dumps({"steps": [
            {"frame": 2, "events": choose("key", "tab", None)}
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
        env = dict(os.environ, **native_offline.folders_in(home, "offline-data"),
                   SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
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


def choose_demo(game, archive, size):
    """Use the Active tile to play the installed demo, checking the remembered edition."""
    with tempfile.TemporaryDirectory() as home:
        root = Path(home)
        folder = root / "Open Annihilation" / "Games" / "kingdoms-demo"
        folder.mkdir(parents=True)
        shutil.copyfile(archive, folder / "demo.hpi")
        prefs = root / "prefs"
        picture = root / "active.ppm"
        script = root / "active.json"
        steps = [BOOKS]
        env = dict(os.environ, **native_offline.folders_in(root, "offline-data"),
                   SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", OA_NOTE_LIBRARY="1")
        for control in ("library.tab.active", "library.active.change", "library.base.kingdoms-demo",
                        "library.base.use", "game-switch.play", None):
            prefs.write_text(native_offline.preferences_text() +
                             '"open-annihilation.last-game" "kingdoms"\n', encoding="utf-8")
            script.write_text(json.dumps({"steps": [
                {"frame": frame, "events": events} for frame, events in enumerate(steps, 2)
            ]}), encoding="utf-8")
            run = subprocess.run(
                [game, "--skip-intro", "--mute", "--frames", str(len(steps) + 3),
                 "--resolution", size, "--preferences-file", prefs, "--input-events", script,
                 "--snapshot", picture], env=env, timeout=60, capture_output=True, text=True,
                check=True)
            if control:
                steps.append(Shown(size, run.stdout, picture.read_bytes()).press(control))
            elif ('text "v2.0 Demo"' not in run.stdout or
                  '"open-annihilation.last-game" "kingdoms-demo"' not in prefs.read_text()):
                sys.exit(f"{size}: Active did not start and remember the demo\n{run.stdout}")


def play_demo(game, archive):
    """Switch editions without leaving Kingdoms, then start the saved edition again."""
    with tempfile.TemporaryDirectory() as home:
        root = Path(home)
        folder = root / "Open Annihilation" / "Games" / "kingdoms-demo"
        folder.mkdir(parents=True)
        shutil.copyfile(archive, folder / "demo.hpi")
        script = root / "demo.json"
        script.write_text(json.dumps({"steps": [
            {"frame": 2, "events": tap("touch", "accept", (544, 36))},
            {"frame": 3, "events": tap("touch", "accept", (505, 326))},
            {"frame": 4, "events": choose("key", "right", None)},
        ]}), encoding="utf-8")
        prefs = root / "prefs"
        prefs.write_text(native_offline.preferences_text() +
                         '"open-annihilation.last-game" "kingdoms"\n', encoding="utf-8")
        command = [game, "--skip-intro", "--mute", "--headless-check", "--frames", "5",
                   "--preferences-file", str(prefs)]
        env = dict(os.environ, **native_offline.folders_in(root, "offline-data"),
                   SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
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


def discover(game):
    """The first automatic start records its folder, and a later one skips the notice."""
    with tempfile.TemporaryDirectory() as home:
        root = Path(home)
        config = root / "config"
        heroic = config / "heroic" / "gog_store"
        heroic.mkdir(parents=True)
        install = os.environ["OA_KINGDOMS_GAME_DIR"]
        (heroic / "installed.json").write_text(json.dumps({"installed": [{"install_path": install}]}))
        script = root / "events.json"
        # Enter presses OK on the folder prompt. Escape leaves it open.
        script.write_text(json.dumps({"steps": [{"frame": 1, "events": tap("key", "accept")}]}))
        profile = root / "preferences.conf"
        profile.write_text(native_offline.preferences_text())
        env = dict(os.environ, HOME=home, XDG_DATA_HOME=str(root / "offline-data"),
                   XDG_CONFIG_HOME=str(config), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
        for key in ("OA_GAME_DIR", "OA_KINGDOMS_GAME_DIR"):
            env.pop(key, None)
        for first in (True, False):
            run = subprocess.run([game, "--skip-intro", "--mute", "--headless-check",
                                  "--preferences-file", str(profile), "--frames", "3",
                                  "--input-events", str(script)], cwd=root, env=env, timeout=90,
                                 capture_output=True, text=True)
            if (run.returncode or
                    ("OA screen mainmenu1" in run.stdout) != first or
                    install not in profile.read_text()):
                raise RuntimeError(f"automatic discovery, first={first}: {run.stdout} {run.stderr}")


def saved_settings(game):
    """Accept on one launch, cancel a change on the next and enter battle on a third."""
    from battle_steps import check, click, key

    command = [game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute"]
    gear = click(604, 36)
    controls = click(135, 121)
    graphics = click(135, 166)
    tab = tap("key", "tab")
    right = tap("key", "right")
    left = tap("key", "left")
    # Tab from the section entry to the first Graphics row.
    renderer = graphics + tab
    # Adjust both volumes, and silence the music and spoken acknowledgements.
    sound = click(135, 182) + tab + right + tab + left + tab + left + tab + left
    # The renderer and the unit limit are choices both games share, so neither may
    # change here.
    other = '"open-annihilation.unit-limit" "1000"'
    shared = '"open-annihilation.renderer" "software"'
    # An earlier version kept this choice for Kingdoms alone. The first start moves it.
    old = '"kingdoms.graphics.scaling" "whole"'
    with tempfile.TemporaryDirectory() as home:
        prefs = Path(home, "preferences.conf")
        prefs.write_text(native_offline.preferences_text() + "\n".join((other, shared, old, "")),
                         encoding="utf-8")
        # Shift+Tab starts at the gear. Space opens it, then focuses a control
        # without accepting. Page Down reveals the order switch.
        shift_down, shift_up = key(1073742049, 225)
        back_tab = [shift_down] + tap("key", "tab") + [shift_up]
        space = tap("key", "space")
        page_down = key(1073741902, 78)
        page_up = key(1073741899, 75)
        check(command, "keyboard navigation in Controls",
              [back_tab, space, controls, space, page_down, page_up, controls + tab * 4 + left,
               click(518, 377)],
              None, "OA screen oa_settings", "OA screen mainmenu1", preferences_file=prefs)
        check(command, "accept controls and graphics",
              [click(553, 434), tap("key", "cancel"), gear, sound, renderer + right, click(518, 377)],
              None, "Options page interfaceoptions", "Options cancelled",
              "OA screen oa_settings", "OA screen mainmenu1",
              preferences_file=prefs)
        # The room's Options button opens the game's own dialog. Turn the music
        # on there and cancel: the choices saved above must stay.
        check(command, "discard a different music choice in the battle room",
              [click(121, 298), click(500, 434), click(275, 125), click(269, 201),
               tap("key", "cancel"), tap("key", "cancel")],
              None, "Options page interfaceoptions", "Options page musicoptions", "Options cancelled",
              "OA screen battlemenusingle", "OA screen mainmenu1",
              preferences_file=prefs)
        check(command, "start with saved renderer", [click(121, 298), click(563, 432)],
              None, "Renderer: hardware-2d (", preferences_file=prefs)
        saved = prefs.read_text(encoding="utf-8").splitlines()
        if old in saved:
            sys.exit(f"The old menu scaling was not moved in {saved}")
        for item in (other, '"open-annihilation.menu-scaling" "whole-steps"',
                     r'"InterfaceOptions\\UseLeftClickIface" "0"',
                     '"open-annihilation.renderer" "hardware-2d"',
                     r'"SoundOptions\\SoundVolume" "33"', r'"MusicOptions\\MusicVolume" "63"',
                     r'"MusicOptions\\MusicOn" "0"', r'"SoundOptions\\SpeechFXOn" "0"'):
            if item not in saved:
                sys.exit(f"Missing {item} after restart in {saved}")


def paused_options(command):
    """The pause menu's Options is the game's own dialog, and its OA icon is Settings."""
    from battle_steps import check, click, key

    battle = [click(121, 298), click(563, 432)]
    pause = key(1073741882, 58)
    options = click(88, 204)
    # The dialog stands in the middle of the battlefield, beside the side panel.
    music = click(211, 101)
    lower = click(219, 199)
    accept = click(436, 344)
    cancel = tap("key", "cancel")
    settings = click(76, 278)
    aside = [dict(kind="pointer_move", x=5, y=5)]
    # The pictures show the battle behind the page, so every run plays the same one.
    command = [*command, "--seed", "7"]
    with tempfile.TemporaryDirectory() as home:
        prefs = Path(home, "preferences.conf")
        prefs.write_text(native_offline.preferences_text() +
                         json.dumps(r"MusicOptions\MusicVolume") + ' "127"\n', encoding="utf-8")

        def volume():
            name = json.dumps(r"MusicOptions\MusicVolume")
            for line in prefs.read_text(encoding="utf-8").splitlines():
                if line.startswith(name):
                    return int(line.removeprefix(name).strip().strip('"'))
            sys.exit("No music volume was saved")

        pictures = {}

        def page(name, *before):
            taken = []
            check(command, name, [*battle, pause, *before, options, music, aside, []], None,
                  "Options page musicoptions", snapshot=True, pictures=taken,
                  preferences_file=prefs)
            pictures[name] = taken[0]

        page("music page before the change")
        report = check(command, "options from the pause menu",
                       [*battle, pause, options, music, lower, lower, cancel,
                        options, music, lower, lower, accept, settings, cancel, cancel, None],
                       None, preferences_file=prefs,
                       ordered=("F2Menu at ", "Options page interfaceoptions",
                                "Options page musicoptions", "Options cancelled",
                                "Options page interfaceoptions", "Options page musicoptions",
                                "Options saved", "OA screen oa_settings", "OA screen f2menuskirmish",
                                "F2Menu closed at tick 1."))
        if report.count("OA screen oa_settings") != 1:
            sys.exit(f"Options opened Settings\n{report}")
        changed = volume()
        if not 0 < changed < 127:
            sys.exit(f"The pause menu's Options saved a music volume of {changed}")
        page("music page after the change")
        if pictures["music page before the change"] == pictures["music page after the change"]:
            sys.exit("The music page does not show the volume chosen in the pause menu")
        # Shown again in the same battle, the page keeps it.
        prefs.write_text(prefs.read_text(encoding="utf-8").replace(
            json.dumps(r"MusicOptions\MusicVolume") + f' "{changed}"',
            json.dumps(r"MusicOptions\MusicVolume") + ' "127"'), encoding="utf-8")
        page("music page again in the battle", options, music, lower, lower, accept)
        if pictures["music page again in the battle"] != pictures["music page after the change"]:
            sys.exit("The paused battle did not keep the music volume")
        if volume() != changed:
            sys.exit("The same two presses saved another volume")
    print(f"The pause menu's Options changes the music volume to {changed} and keeps it")


def skirmish(game):
    """Open the connection screen before and after running a local battle."""
    def click(x, y):
        return [dict(kind=kind, x=x, y=y) for kind in ("pointer_move", "button_down", "button_up")]

    from battle_steps import check, darien_steps, key, leave_battle, scrolled

    command = [game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute"]
    enter = click(121, 298)
    opponent = click(518, 300)
    previous = click(78, 432)
    cancel = tap("key", "cancel")
    launch = click(563, 432)
    # The seat controls share a name. Each must change only its own commander.
    check(command, "choose both sides", [enter, click(231, 70), click(231, 93), launch],
          None, "Seat 0 (local, TAR)", "Seat 1 (computer, VER)", "Skirmish battle at tick 1,")
    # The full installation has 55 built-in maps, ending with Yaviza. A notch turns three rows,
    # which brings the first package to the last of the five rows shown.
    pick_package = [scrolled(263, 305, -17), click(263, 374)]
    package = "Terrain: Adamantine Gate, 192x192 cells"
    # The room keeps the played map. One key back crosses the package boundary.
    check(command, "map package from setup",
          [enter, *pick_package, launch, *leave_battle(), enter, key(1073741906, 82), launch],
          None, ordered=(package, "Terrain file: kmap/Adamantine Gate.tnt,", "Skirmish battle at tick 1,",
                         "OA screen battlemenusingle", "Terrain: Yaviza, 384x384 cells"))
    # A wheel turn moves the list under it by three rows and keeps the chosen map.
    turned = [enter, scrolled(263, 305, -2), scrolled(263, 305, 1), scrolled(45, 45, -1)]
    check(command, "wheel over maps", [*turned, launch], None, "Terrain: Abnar's Terrace, 288x224 cells")
    check(command, "map under the wheel", [*turned, click(263, 308), launch],
          None, "Terrain: Berms Of Glyn, 320x320 cells")
    door, player, ok, start = darien_steps()
    over_books = scrolled(368, 236, -1)
    check(command, "wheel over campaigns", [door, player, over_books, ok, start, key(13, 40)],
          None, "Book of Darien, chapter 1: All Hell Broken Loose", "Terrain: takmission01_mt.ota,")
    # The fifth row is the last one visible at first. Page Down followed by Up
    # must reach it even though the sixth row starts the next page.
    page_down = key(1073741902, 78)
    page_up = key(1073741899, 75)
    home = key(1073741898, 74)
    end = key(1073741901, 77)
    up = key(1073741906, 82)
    check(command, "page through maps", [enter, page_down, up, launch, *leave_battle(), enter, end, home, launch],
          None, "Terrain: Berms Of Glyn, 320x320 cells", "Terrain: Abnar's Terrace, 288x224 cells")
    # A press on a row leaves the keyboard with the name. Tab passes it to the campaigns.
    tab = tap("key", "tab")
    check(command, "page to last book", [door, player, click(368, 215), tab, page_down, ok, start, key(13, 40)],
          None, "The Iron Plague, chapter 1: Blood and Gold", "Terrain: takx01_dh.ota,")
    check(command, "page to first book", [door, player, click(368, 236), tab, page_up, ok, start, key(13, 40)],
          None, "Terrain: takmission01_mt.ota,")
    pause = key(1073741882, 58)
    leave = click(256, 204)
    main_menu = click(256, 200)
    # Eleven pages of five rows pass the 55 built-in maps and reach Adamantine Gate. Move one
    # farther with Down and come back to it with Up after playing the next package.
    down = key(1073741905, 81)
    pages = 11
    check(command, "map package by keyboard",
          [enter, page_down * pages, down, launch, *leave_battle(), enter,
           up, launch],
          None, ordered=("Terrain: Aibel's Seaport, 288x288 cells", package))
    check(command, "cancel exit and return to main menu",
          [enter, click(563, 432), pause, leave, click(175, 264), pause, leave, main_menu, opponent],
          None, "F2Menu closed at tick 1.", "OA screen mainmenu1", "OA screen selectgame")
    check(command, "leave the campaign battle",
          [*darien_steps(), key(13, 40), pause, leave, main_menu, enter],
          None, "Campaign battle at tick 0,", "OA screen mainmenu1", "OA screen battlemenusingle")
    restart = click(325, 200)
    chapter = key(13, 40)
    for name, begin, resume, facts in (
        ("skirmish", [enter, click(231, 70), click(231, 93), *pick_package, launch],
         [], (package, "Seat 0 (local, TAR)", "Seat 1 (computer, VER)",
              "Skirmish battle at tick 1,")),
        ("campaign", [*darien_steps(), chapter], [chapter],
         ("Terrain: takmission01_mt.ota,", "Aims at 1,46 opened at tick 0.", "Campaign battle at tick 0,")),
    ):
        report = check(command, f"restart {name}", [*begin, pause, leave, restart, *resume],
                       None, "F2Menu closed at tick 1.")
        before, after = report.split("F2Menu closed at tick 1.", 1)
        for fact in facts:
            if fact not in before or fact not in after:
                sys.exit(f"Restart lost {fact!r} in {name}\n{report}")
    # The dialog owns Escape and the pause menu retains the battle until Resume.
    # Sound and the renderer stay on the shared pages. Save and Load are in the
    # menu, so these presses hit the rows instead of walking them with Tab.
    settings = click(76, 278)
    sound, graphics = click(135, 182), click(135, 166)
    with tempfile.TemporaryDirectory() as home:
        prefs = Path(home, "preferences.conf")
        # The campaign chooser saves the player and book. Start with the same
        # favourites so Cancel can still be checked against the entire file.
        favourites = {r"GameOptions\FavoriteUser": "Walk",
                      r"GameOptions\FavoriteCampaign": "book of darien.tdf"}
        check(command, "change sound and renderer from the battle menu",
              [enter, click(563, 432), pause, settings, sound, click(400, 174), graphics,
               click(362, 205), click(518, 377), leave, restart],
              None, "OA screen oa_settings", "OA screen f2menuskirmish",
              "F2Menu closed at tick 1.", "Renderer: hardware-2d (",
              preferences=favourites, preferences_file=prefs)
        saved = prefs.read_text(encoding="utf-8")
        if r'"SoundOptions\\SoundVolume" "56"' not in saved:
            sys.exit(f"Missing accepted effects volume in {saved}")
        check(command, "cancel settings during a chapter",
              [*darien_steps(), chapter, pause, settings, sound, click(260, 174), cancel, cancel,
               pause, leave, main_menu],
              None, "OA screen oa_settings", "OA screen f2menusingleplayer",
              "F2Menu closed at tick 1.", "F2Menu closed at tick 2.", "OA screen mainmenu1",
              preferences_file=prefs)
        if prefs.read_text(encoding="utf-8") != saved:
            sys.exit("Cancelled campaign edits changed the saved settings")
    paused_options(command)
    # The battle menu's Exit leaves a live battle for the main menu. Open the
    # setup from there and check that network play is still reachable after
    # teardown.
    steps = [opponent, previous, opponent, cancel,
             enter, previous, enter, click(563, 432), *leave_battle(),
             opponent, cancel, enter]
    with tempfile.TemporaryDirectory() as home:
        root = Path(home)
        script = root / "battle.json"
        script.write_text(json.dumps({"steps": [
            dict(frame=frame, events=events) for frame, events in enumerate(steps, 2)
        ]}), encoding="utf-8")
        shot = root / "battle.ppm"
        prefs = root / "prefs"
        prefs.write_text(native_offline.preferences_text(), encoding="utf-8")
        command = [game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check",
                   "--frames", str(len(steps) + 1), "--input-events", str(script),
                   "--preferences-file", str(prefs), "--snapshot", str(shot)]
        env = dict(os.environ, **native_offline.folders_in(root, "offline-data"),
                   SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
        run = subprocess.run(command, env=env, cwd=root, timeout=90, capture_output=True,
                             text=True, errors="replace")
        setup = "battlemenusingle"
        screens = [line.removeprefix("OA screen ") for line in run.stdout.splitlines()
                   if line.startswith("OA screen ")]
        connection = ["selectgame", "mainmenu1"]
        leaving = ["f2menuskirmish", "singleplayerexitmenu", "mainmenu1"]
        expected = connection * 2 + [setup, "mainmenu1", setup] + leaving + connection + [setup]
        if (run.returncode or screens != expected or
                run.stdout.count("Skirmish battle at tick 1, visible units 1.") != 1 or
                run.stdout.count("Terrain: Abnar's Terrace, 288x224 cells") != 1 or
                "Seat 0 (local, ARA)" not in run.stdout or "Seat 1 (computer, TAR)" not in run.stdout):
            sys.exit(f"Skirmish setup failed ({run.returncode})\n{run.stdout}{run.stderr}")

        header = b"P6\n640 480\n255\n"
        data = shot.read_bytes()
        if not data.startswith(header) or len(data) != len(header) + 640 * 480 * 3:
            sys.exit("Unexpected skirmish picture")
        # The headings, rule fields and button centres use five bits per channel.
        for x, y, width, height, expected in (
                (60, 30, 315, 20, "9172c2e651c50741200bdf53b1f5db61c96af2ee1065c3dd099dc8e929d1dbe1"),
                (403, 30, 178, 20, "8d8d52bfa7332b2df7532ff0c790c570420d7d1ff662c71acdce7934af81a2fc"),
                (210, 244, 167, 20, "e1f52c1bf2a6d4576400302aea128806e0012122dd15c868b3b47ba16d21b826"),
                (413, 61, 131, 20, "2f6e53caf70dd896ef931e59f175b9f6dbda0667c99f042e4ea3a36c8f2ee560"),
                (558, 65, 13, 13, "9e7a339957c5e0e4e1bcc7d61618207a813c81c6613f4027e2ddebfea074f2c8"),
                (558, 87, 13, 13, "f33f4243d4c746f4936e8bae6caca4cdf7a23a8ab5bb3acda76f360b43104b77"),
                (551, 418, 25, 26, "08216cb28ffa8795aa182d292e2aaba7ae25321ec15b8359aec6a2f9613f4fa2"),
                (66, 418, 25, 26, "dc8ba1197154d646da5333b266f2247d9b120e60f57b7afccd68cbce07b8fd00"),
                (486, 419, 25, 26, "2ff2f2863e93db94c7be3bc86b9c0569bfb3818127a7cf56f8d427f30e514465"),
                (129, 419, 25, 26, "3465b4e2d35d85ec856ca6c6463364fd96fa7af01ed57f1d2dee64528bdd16a6")):
            pixels = bytearray()
            for row in range(y, y + height):
                start = len(header) + 3 * (640 * row + x)
                pixels.extend(c >> 3 for c in data[start:start + width * 3])
            actual = hashlib.sha256(pixels).hexdigest()
            if actual != expected:
                sys.exit(f"Skirmish rectangle at {x},{y} has digest {actual}, expected {expected}")


def dialog_steps():
    """The events that open Settings from the main menu and from a battle's menu."""
    from battle_steps import click, key

    # Settings lists Controller once a controller has been used.
    gear = [tap("pad", "right"), click(604, 36)]
    battle = [tap("pad", "right"), click(121, 298), click(563, 432), key(1073741882, 58),
              click(76, 278)]
    return gear, battle


def one_dialog(game):
    """Settings from the main menu and from a battle differ only in what lies behind them."""
    from battle_steps import check, click, scrolled

    command = [game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute"]
    # The pointer ends outside the dialog, since each screen draws its own.
    aside = [dict(kind="pointer_move", x=5, y=5)]
    # Controls and Language lead to the Library from the main menu alone.
    language = click(153, 242)
    interface = click(153, 223)
    size_list = [interface, scrolled(400, 250, -4), click(338, 287)]
    shown = {}
    for page, steps in (("interface page", [interface]), ("size list", size_list)):
        for entry, opening in zip(("mainmenu1", "f2menuskirmish"), dialog_steps()):
            taken = []
            check(command, f"{page} from {entry}", [*opening, *steps, aside, []],
                  None, "OA screen oa_settings", snapshot=True, pictures=taken)
            header = b"P6\n640 480\n255\n"
            if not taken or not taken[0].startswith(header):
                sys.exit(f"No 640x480 picture of {page} from {entry}")
            pixels = taken[0][len(header):]
            # What lies behind shows at the dialog's rounded corners.
            corner = 8
            rows = []
            for y in range(78, 402):
                inset = corner if y < 78 + corner or y >= 402 - corner else 0
                rows.append(pixels[3 * (640 * y + 80 + inset):3 * (640 * y + 560 - inset)])
            shown[page, entry] = b"".join(rows), pixels
        menu, battle = (shown[page, entry] for entry in ("mainmenu1", "f2menuskirmish"))
        if menu[0] != battle[0]:
            sys.exit(f"The dialog's {page} differ between the main menu and a battle")
        if menu[1] == battle[1]:
            sys.exit(f"Both pictures of {page} show the same screen behind the dialog")
    if shown["interface page", "mainmenu1"][0] == shown["size list", "mainmenu1"][0]:
        sys.exit("The list of interface sizes did not open")
    # The dialog's own words follow the language too, so its Controls page
    # reads differently when Settings opens again.
    gear, accept = dialog_steps()[0], click(518, 377)
    again = {}
    for chosen, steps in (("no change", []), ("German", [click(338, 205), click(277, 260)])):
        taken = []
        check(command, f"Settings again after {chosen}",
              [*gear, language, *steps, accept, click(604, 36), click(135, 121), aside, []],
              None, "OA screen oa_settings", snapshot=True, pictures=taken)
        again[chosen] = taken[0]
    if again["no change"] == again["German"]:
        sys.exit("Settings kept its words after a change of language")
    print("Settings is one dialog from mainmenu1 and f2menuskirmish")


def kingdoms_keys(game):
    """Settings' Controls card offers the key editor, and Games Kingdoms' own page."""
    from battle_steps import check, click, scrolled

    command = [game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute"]
    gear = dialog_steps()[0]
    controls = click(135, 121)
    aside = [dict(kind="pointer_move", x=5, y=5)]
    taken = []
    check(command, "Settings Controls with Kingdoms keys", [*gear, controls, aside, []],
          None, "OA screen oa_settings", snapshot=True, pictures=taken)
    header = b"P6\n640 480\n255\n"
    if not taken or not taken[0].startswith(header):
        sys.exit("No 640x480 picture of Settings Controls")
    # The card's words in the picture: where the layout applies and the
    # button's caption, hashed as a region of the snapshot.
    from check_native_start import region_digest

    box = (270, 195, 280, 55)
    digest = region_digest(taken[0], 640, *box)
    expected = "a8d4c826e44fbce2b8f4a02c0d9247a1486235569711638143806da9b79718ab"
    if digest != expected:
        sys.exit(f"Settings Controls card at {box} has digest {digest}, expected {expected}")
    check(command, "Edit keys from Settings", [*gear, controls, click(497, 214), []],
          None, ordered=["OA screen oa_settings", "OA screen oa_key-editor"])
    # The controller adds a section, and Games stays the last but one.
    check(command, "Kingdoms key bindings from Settings",
          [*gear, scrolled(153, 229, -9), click(153, 317),
           scrolled(400, 229, -30), click(510, 251), []],
          None, ordered=["OA screen oa_settings", "OA screen oa_key-editor"])
    print("Settings offers the key editor, and opens it on Kingdoms' own keys")


@contextlib.contextmanager
def driven_run(command, root, env, what, during=None):
    """A run that ends in Total Annihilation's main menu, with its endpoint and its output so far.

    A check that fails, and a run that does not end well once it is told to
    quit, end the script with what the run printed.
    """
    import threading
    import time

    import check_native_automation as automation

    fark = root / "automation.json"
    process = subprocess.Popen([*command, "--fark", "--fark-file", str(fark)], cwd=root, env=env,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                               encoding="utf-8", errors="replace")
    lines = []
    reader = threading.Thread(target=lambda: lines.extend(process.stdout), daemon=True)
    reader.start()
    client = None
    try:
        deadline = time.monotonic() + 90
        while not fark.is_file():
            if process.poll() is not None or time.monotonic() > deadline:
                raise automation.AutomationFailure("Total Annihilation did not start")
            time.sleep(0.05)
        endpoint = json.loads(fark.read_text(encoding="utf-8"))
        client = automation.Client(endpoint["address"])
        client.sock.settimeout(60)
        if not client.request("hello", versions=[1], client="settings",
                              token=endpoint["token"]).get("ok"):
            raise automation.AutomationFailure("The endpoint refused the check")
        if during is not None:
            during(client)
        while client.request("screen").get("screen") != "main_menu":
            if time.monotonic() > deadline:
                raise automation.AutomationFailure("Total Annihilation showed no main menu")
            time.sleep(0.05)
        yield client, lines
        client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
        if process.wait(timeout=60):
            raise automation.AutomationFailure(f"The run ended with {process.returncode}")
    except Exception as problem:
        process.kill()
        process.wait()
        reader.join(timeout=5)
        sys.exit(f"{what}: {problem}\n{''.join(lines)[-4000:]}")
    finally:
        if client is not None:
            client.close()


def turn_pad_left(client):
    """Turns Controller's Left-handed row on, found by name and scrolled into view."""
    import check_native_automation as automation

    name = "oa.settings.pad-left-handed.on"
    deadline = time.monotonic() + 30
    while True:
        controls = client.request("controls").get("controls", [])
        if any(control.get("name") == name for control in controls):
            break
        if time.monotonic() > deadline:
            raise automation.AutomationFailure(f"{name} was not listed")
        time.sleep(0.05)
    for _ in range(80):
        controls = {control.get("name"): control for control in
                    client.request("controls").get("controls", [])}
        control = controls.get(name)
        if control is not None and control.get("visible"):
            break
        bar = controls.get("oa.settings.scroll-bar")
        if control is None or bar is None:
            raise automation.AutomationFailure(f"{name} has no section to scroll")
        left, top, width, height = control["rect"]
        _, bar_top, _, bar_height = bar["rect"]
        direction = 1 if top and top < bar_top else -1
        answer = client.request(
            "input",
            events=[{"kind": "wheel", "dx": 0, "dy": direction,
                     "x": left + width // 2, "y": bar_top + bar_height // 2}])
        if not answer.get("ok"):
            raise automation.AutomationFailure(f"the wheel towards {name} was answered {answer}")
    else:
        raise automation.AutomationFailure(f"{name} never came into view")
    left, top, width, height = control["rect"]
    answer = client.request(
        "input", events=automation.click_events(left + width // 2, top + height // 2))
    if not answer.get("ok"):
        raise automation.AutomationFailure(f"the click on {name} was answered {answer}")


def shared_choices(game):
    """Choose a language on both menus, then find it and the left hand in Total Annihilation."""
    import check_native_automation as automation
    import check_native_automation_settings as ta_settings
    from battle_steps import click

    gear, battle = dialog_steps()

    def choose_language(y):
        return [click(153, 242), click(338, 205), click(277, y), click(518, 377)]

    # Controller stays open while the endpoint finds Left-handed by name.
    hold = [[]] * 800
    over_battle = [dict(kind="pointer_move", x=121, y=298)]
    steps = [*gear, click(153, 159), *hold, *choose_language(292), over_battle, [],
             *battle[1:], *choose_language(260), click(256, 204), click(256, 200), over_battle, [],
             click(544, 36), click(505, 150), choose("key", "right", None)]
    expected = ["OA screen oa_settings", "Interface language french", "Help line: Escarmouche",
                "OA screen f2menuskirmish", "OA screen oa_settings", "Interface language german",
                "OA screen mainmenu1", "Help line: Gefecht spielen", "OA screen oa_library"]
    with tempfile.TemporaryDirectory() as home:
        root = Path(home)
        script = root / "input.json"
        script.write_text(json.dumps({"steps": [
            dict(frame=frame, events=events) for frame, events in enumerate(steps, 2) if events
        ]}), encoding="utf-8")
        prefs = root / "preferences.conf"
        prefs.write_text(native_offline.preferences_text() +
                         '"open-annihilation.last-game" "kingdoms"\n', encoding="utf-8")
        env = quiet_environment(**native_offline.folders_in(root, "offline-data"))
        command = [game, "--game-dir", env["OA_GAME_DIR"], "--skip-intro", "--mute",
                   "--resolution", "640x480", "--preferences-file", str(prefs),
                   "--input-events", str(script)]
        with driven_run(command, root, env, "Shared choices", during=turn_pad_left) as (client, lines):
            report = "".join(lines)
            place = 0
            for fact in expected:
                place = report.find(fact, place)
                if place < 0:
                    raise automation.AutomationFailure(f"Missing {fact!r} in its place")
                place += len(fact)
            # Total Annihilation lists Controller on the same rule.
            used = client.request("input", expect_screen="main_menu",
                                  events=[dict(kind=kind, button="lb")
                                          for kind in ("pad_down", "pad_up")])
            if not used.get("ok"):
                raise automation.AutomationFailure(f"The controller was refused: {used}")
            ta_settings.click(client, "oa.settings-button")
            ta_settings.wait_control(client, "oa.settings.nav.language")
            ta_settings.click(client, "oa.settings.nav.language")
            ta_settings.wait_control(client, "oa.settings.language",
                                     lambda control: control.get("text") == "Deutsch")
            ta_settings.click(client, "oa.settings.nav.controller")
            ta_settings.wait_control(client, "oa.settings.pad-left-handed.on",
                                     lambda control: control.get("checked"))
        saved = prefs.read_text(encoding="utf-8")
        for item in ('"open-annihilation.language" "de"', '"open-annihilation.pad-left-handed" "1"'):
            if item not in saved.splitlines():
                sys.exit(f"Missing {item} in {saved}")
        if "open-annihilation.kingdoms." in saved:
            sys.exit(f"Kingdoms kept a setting of its own in {saved}")
    print("Both menus change language, and Total Annihilation shows the same choices")


def fresh_home(home):
    """An environment whose home and settings are new, with no display or sound card."""
    root = Path(home)
    env = quiet_environment(**native_offline.folders_in(root, "offline-data"))
    prefs = root / "preferences.conf"
    prefs.write_text(native_offline.preferences_text(), encoding="utf-8")
    return root, env, prefs


def in_order(report, facts, what):
    """Find each fact after the one before it."""
    place = 0
    for fact in facts:
        found = report.find(fact, place)
        if found < 0:
            sys.exit(f"{what}: missing {fact!r} in its place\n{report[-6000:]}")
        place = found + len(fact)


def setup_picture(path, what):
    """A setup picture was written, and is not one flat colour."""
    data = path.read_bytes() if path.is_file() else b""
    if not data.startswith(b"\x89PNG") or len(data) < 10000:
        sys.exit(f"{what}: no picture of the setup in {path}")


SETUP_GAMES = "\nOA setup game "
# The focus is on the first tick once a place is added. Copy the game is nine
# stops on, and the copying step opens on Continue.
SETUP_COPY_KEYS = tap("key", "tab") * 9 + tap("key", "accept") + tap("key", "accept")


def first_start(game):
    """With no game found, the setup offers both. What is ticked and located is what plays."""
    folders = {name: os.environ[key] for name, key in
               (("totala", "OA_GAME_DIR"), ("kingdoms", "OA_KINGDOMS_GAME_DIR"))}
    tab, press, back = (tap("key", name) for name in ("tab", "accept", "cancel"))
    # The language step opens on the language in use, and Return goes on with it.
    # The game step opens on the first game's tick, with its ways after it.
    language = press
    locate = press + tab + press
    both = dict(events=language + locate + tab * 3 + locate + tab * 5 + press,
                locate=[folders["totala"], folders["kingdoms"]])
    alone = dict(events=language + tab + locate + tab * 5 + press, locate=[folders["kingdoms"]])
    # Named on the command line, Kingdoms is the only game offered, and Locate has the focus.
    named = dict(events=language + press + tab * 5 + press, locate=[folders["kingdoms"]])
    for what, setup in (("both", both), ("Kingdoms", alone), ("--game kingdoms", named)):
        with tempfile.TemporaryDirectory() as home:
            root, env, prefs = fresh_home(home)
            for key in ("OA_GAME_DIR", "OA_KINGDOMS_GAME_DIR"):
                env.pop(key, None)
            shot = root / "setup.png"
            script = root / "input.json"
            wanted = dict(setup=dict(setup, snapshot=str(shot)))
            command = [game, "--skip-intro", "--mute", "--preferences-file", str(prefs),
                       "--user-folder", str(root / "player"), "--input-events", str(script)]
            if what == "both":
                wanted["choose"] = back
            else:
                command += ["--frames", "5"]
                wanted["steps"] = [dict(frame=2, events=tap("touch", "accept", (544, 36))),
                                   dict(frame=3, events=back)]
            if setup is named:
                # A frame limit would make the run one nobody watches, which is never asked.
                command[-2:] = ["--game", "kingdoms"]
                wanted["steps"] = [dict(frame=2, events=[
                    dict(kind=kind, x=87, y=432) for kind in ("finger_down", "finger_up")])]
            script.write_text(json.dumps(wanted), encoding="utf-8")
            run = subprocess.run(command, cwd=root, env=env, timeout=90, capture_output=True,
                                 text=True, encoding="utf-8", errors="replace")
            report = run.stdout + run.stderr
            saved = prefs.read_text(encoding="utf-8")
            if run.returncode:
                sys.exit(f"First start, {what}: status {run.returncode}\n{report[-6000:]}")
            facts = ["OA setup language 1 of 4\n", "OA setup game 2 of 4",
                     SETUP_GAMES + "totala not-now", SETUP_GAMES + "kingdoms not-now"]
            if what == "both":
                facts += [SETUP_GAMES + "totala locate ready", SETUP_GAMES + "kingdoms locate ready",
                          "oa_choose_game totala-play", " Found Found\n"]
                kept = list(folders.values())
            else:
                facts += [SETUP_GAMES + "totala not-now",
                          SETUP_GAMES + "kingdoms locate ready", "The main menu is ready.",
                          "OA screen " + GAMES, "OA screen mainmenu1"]
                kept = [folders["kingdoms"], '"open-annihilation.last-game" "kingdoms"']
            if setup is named:
                facts = ["OA setup language 1 of 4\n", "OA setup game 2 of 4",
                         SETUP_GAMES + "kingdoms locate ready", "The main menu is ready.",
                         "Exit was clicked: the game ends."]
                # The command line's game is not remembered as the last one played.
                kept = [folders["kingdoms"]]
                if SETUP_GAMES + "totala" in report:
                    sys.exit(f"First start, {what}: Total Annihilation was offered too")
            in_order(report, facts, f"First start, {what}")
            setup_picture(shot, f"First start, {what}")
            for item in kept:
                if item not in saved:
                    sys.exit(f"First start, {what}: {item} was not kept in {saved}")
            if what != "both" and (folders["totala"] in saved or
                                   "open-annihilation.first-run" in saved):
                sys.exit(f"Setting up Kingdoms alone changed Total Annihilation's setup: {saved}")

    # Over Kingdoms' main menu the setup goes on: its own title, nothing to go
    # back to and the pointer it began with.
    with tempfile.TemporaryDirectory() as home:
        root, env, prefs = fresh_home(home)
        for key in ("OA_GAME_DIR", "OA_KINGDOMS_GAME_DIR"):
            env.pop(key, None)
        env.update(OA_NOTE_LIBRARY="1", OA_KINGDOMS_POINTER_CURSOR="1")
        script = root / "input.json"
        script.write_text(json.dumps(dict(setup=alone, steps=[
            dict(frame=6, events=[dict(kind="pointer_move", x=300, y=200)]),
        ])), encoding="utf-8")
        run = subprocess.run([game, "--skip-intro", "--mute", "--first-run", "--preferences-file",
                              str(prefs), "--user-folder", str(root / "player"),
                              "--input-events", str(script), "--frames", "10"],
                             cwd=root, env=env, timeout=90, capture_output=True, text=True,
                             encoding="utf-8", errors="replace")
        report = run.stdout + run.stderr
        if run.returncode:
            sys.exit(f"The setup over Kingdoms' menu: status {run.returncode}\n{report[-6000:]}")
        in_order(report, ["first-run: showing step online",
                          "System pointer shown, the default cursor"],
                 "The setup over Kingdoms' menu")
        in_order(report, ["Dialog value first-run.online.skip Quit\n", "Dialog line Setup\n",
                          "Dialog line ONLINE FEATURES\n"],
                 "The setup over Kingdoms' menu")

    # Total Annihilation alone plays the folder that was located.
    with tempfile.TemporaryDirectory() as home:
        root, env, prefs = fresh_home(home)
        for key in ("OA_GAME_DIR", "OA_KINGDOMS_GAME_DIR"):
            env.pop(key, None)
        script = root / "input.json"
        script.write_text(json.dumps(dict(setup=dict(
            events=language + locate + tab * 6 + press, locate=[folders["totala"]]
        ))), encoding="utf-8")
        command = [game, "--skip-intro", "--mute", "--resolution", "640x480", "--preferences-file",
                   str(prefs), "--user-folder", str(root / "player"), "--input-events", str(script)]
        with driven_run(command, root, env, "First start, Total Annihilation") as (_, lines):
            in_order("".join(lines), [SETUP_GAMES + "totala locate ready"],
                     "First start, Total Annihilation")
        saved = prefs.read_text(encoding="utf-8")
        for item in ("open-annihilation.game-directory", "open-annihilation.setup-folder"):
            if f'"{item}" "{folders["totala"]}"' not in saved:
                sys.exit(f"First start, Total Annihilation: {item} was not kept in {saved}")
    print("The first start sets up both games, or one alone")


def link_or_copy(file, place):
    """The file at another place, without its bytes where the volume allows."""
    try:
        os.link(file, place)
    except OSError:
        shutil.copyfile(file, place)


def small_kingdoms(root):
    """A Kingdoms install without its films and music, so a copy of it is quick."""
    installed = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    small = root / "Total Annihilation Kingdoms"
    small.mkdir()
    for file in installed.iterdir():
        if file.is_file() and not file.is_symlink():
            link_or_copy(file, small / file.name)
    return small


def was_copied(report, player, source, what, place="Total Annihilation Kingdoms"):
    """The copying step showed each part, all matched, and the copy holds the game's files."""
    in_order(report, [f"OA setup copied {place}: All files match",
                      "OA setup part kingdoms: All files match",
                      "OA setup part iron-plague: All files match",
                      "OA setup part kingdoms-online: All files match"], what)
    copied = {file.name for file in (player / "Kingdoms").iterdir()}
    for name in ("data.hpi", "terrain.hpi", "IPData.hpi", "boneyards.hpi"):
        if name not in copied or ((player / "Kingdoms" / name).stat().st_size !=
                                  (source / name).stat().st_size):
            sys.exit(f"{what}: {name} was not copied whole")
    if "KINGDOMS.icd" in copied or "Kingdoms.exe" in copied:
        sys.exit(f"{what}: a program was copied")
    if (player / "Kingdoms.incoming").exists():
        sys.exit(f"{what}: the copy left its own folder behind")


def copy_kingdoms(game):
    """Kingdoms is copied and checked on the setup's own steps, from a folder.

    With OA_KINGDOMS_DISK_IMAGE, from GOG's disk image too.
    """
    copy_kingdoms_from(game, None)
    image = os.environ.get("OA_KINGDOMS_DISK_IMAGE")
    if image:
        copy_kingdoms_from(game, Path(image))
    print("Kingdoms is copied and checked on the setup's own steps")


def copy_kingdoms_from(game, image):
    """A first start that copies Kingdoms from a folder, or from the disk image in one."""
    tab, press = tap("key", "tab"), tap("key", "accept")
    with tempfile.TemporaryDirectory(dir=os.getcwd()) as home:
        root, env, prefs = fresh_home(home)
        for key in ("OA_GAME_DIR", "OA_KINGDOMS_GAME_DIR"):
            env.pop(key, None)
        source, player, script = small_kingdoms(root), root / "player", root / "input.json"
        chosen = source
        if image:
            chosen = root / "disc"
            chosen.mkdir()
            link_or_copy(image, chosen / image.name)
        # The language in use; Kingdoms' tick; its second way; Choose where to copy from;
        # then Copy the game, and Continue once the copy is checked.
        events = (press + tab + press + tab * 2 + press + tab * 2 + press)
        script.write_text(json.dumps(dict(
            setup=dict(events=events + SETUP_COPY_KEYS, locate=[str(chosen)],
                       snapshot=str(root / "setup.png")),
            steps=[dict(frame=2, events=tap("touch", "accept", (544, 36))),
                   dict(frame=3, events=tap("key", "cancel"))]
        )), encoding="utf-8")
        run = subprocess.run([game, "--skip-intro", "--mute", "--preferences-file", str(prefs),
                              "--user-folder", str(player), "--input-events", str(script),
                              "--frames", "5"], cwd=root, env=env, timeout=120,
                             capture_output=True, text=True, encoding="utf-8", errors="replace")
        report = run.stdout + run.stderr
        if run.returncode:
            sys.exit(f"First start, a copy: status {run.returncode}\n{report[-6000:]}")
        in_order(report, ["OA setup game 2 of 4", SETUP_GAMES + "kingdoms copy",
                          SETUP_GAMES + "kingdoms copy ready", "OA setup copying 2 of 4",
                          "The main menu is ready.", "OA screen mainmenu1"], "First start, a copy")
        if "Game files" in report or "game-files" in report:
            sys.exit(f"First start, a copy: Game files opened\n{report[-6000:]}")
        was_copied(report, player, source, "First start, a copy",
                   image.name if image else chosen.name)
        setup_picture(root / "setup.png", "First start, a copy")


def install_copies(game):
    """Install copies either game over the other, on the same two steps."""
    import time

    import check_native_automation as automation
    import check_native_automation_settings as ta_settings

    tab, press = tap("key", "tab"), tap("key", "accept")
    # The second way; the button that asks for a place, two stops on; then, from the place, Copy the game.
    # A press of the pointer opened the setup, so the first Tab only shows the focus. Back
    # takes no press here, and Tab passes over it.
    copies = tab * 2 + press + tab * 2 + press + tab * 3 + press

    # Kingdoms over Total Annihilation. The copying step opens on Continue, and
    # Tab comes round to Cancel; it goes back to the game once the copy is made.
    with tempfile.TemporaryDirectory(dir=os.getcwd()) as home:
        root, env, prefs = fresh_home(home)
        env.pop("OA_KINGDOMS_GAME_DIR", None)
        with prefs.open("a", encoding="utf-8") as stored:
            stored.write('"open-annihilation.last-game" "totala"\n'
                         f'"open-annihilation.game-directory" "{env["OA_GAME_DIR"]}"\n'
                         f'"open-annihilation.setup-folder" "{env["OA_GAME_DIR"]}"\n')
        source, player, script = small_kingdoms(root), root / "player", root / "input.json"
        script.write_text(json.dumps(dict(setup=dict(
            events=copies + tab + press, locate=[str(source)], snapshot=str(root / "setup.png")
        ))), encoding="utf-8")
        command = [game, "--skip-intro", "--mute", "--resolution", "640x480",
                   "--preferences-file", str(prefs), "--user-folder", str(player),
                   "--input-events", str(script)]
        with driven_run(command, root, env, "Install copies Kingdoms") as (client, lines):
            ta_settings.click(client, "oa.button")
            ta_settings.wait_control(client, "oa.library.games.kingdoms.locate")
            ta_settings.click(client, "oa.library.games.kingdoms.locate")
            ta_settings.wait_control(client, "oa.library.games.totala.state")
            deadline = time.monotonic() + 10
            while "OA setup copied" not in "".join(lines) and time.monotonic() < deadline:
                time.sleep(0.05)
            in_order("".join(lines), ["OA setup game 1 of 2", SETUP_GAMES + "kingdoms copy ready",
                                      "OA setup copying 2 of 2"], "Install copies Kingdoms")
            was_copied("".join(lines), player, source, "Install copies Kingdoms")
            ta_settings.click(client, "oa.library.close")
            ta_settings.back_on_main_menu(client)
        setup_picture(root / "setup.png", "Install copies Kingdoms")

    # Total Annihilation over Kingdoms, which then plays the copy.
    with tempfile.TemporaryDirectory(dir=os.getcwd()) as home:
        root, env, prefs = fresh_home(home)
        installed = Path(env.pop("OA_GAME_DIR"))
        source, player, script = root / "Total Annihilation", root / "player", root / "input.json"
        source.mkdir()
        for name in ("totala1.hpi", "totala2.hpi", "rev31.gp3"):
            link_or_copy(installed / name, source / name)
        (source / "Data").mkdir()
        for film in (installed / "Data").iterdir():
            if film.name.lower() in ("1.zrb", "2.zrb", "5.zrb"):
                link_or_copy(film, source / "Data" / film.name)
        with prefs.open("a", encoding="utf-8") as stored:
            stored.write('"open-annihilation.last-game" "kingdoms"\n')
        script.write_text(json.dumps(dict(
            setup=dict(events=copies + press, locate=[str(source)]),
            steps=[dict(frame=2, events=tap("touch", "accept", (544, 36))),
                   dict(frame=3, events=tap("touch", "accept", (505, 150)))]
        )), encoding="utf-8")
        command = [game, "--game-dir", env["OA_KINGDOMS_GAME_DIR"], "--skip-intro", "--mute",
                   "--resolution", "640x480", "--preferences-file", str(prefs),
                   "--user-folder", str(player), "--input-events", str(script)]
        with driven_run(command, root, env, "Install copies Total Annihilation") as (_, lines):
            in_order("".join(lines), ["OA setup game 1 of 2", SETUP_GAMES + "totala copy ready",
                                      "OA setup copying 2 of 2", "OA setup copied Total Annihilation: All files match",
                                      "OA setup part totala: All files match"], "Install copies Total Annihilation")
            if not (player / "Games" / "totala" / "totala1.hpi").is_file():
                sys.exit("Install copies Total Annihilation: the game was not copied")
    print("Install copies either game over the other on the same steps")


def install_from_switcher(game):
    """Install asks for one game's files alone, and Cancel leaves the running game as it was."""
    import check_native_automation as automation
    import check_native_automation_settings as ta_settings

    def asked(report, wanted, other, what):
        if ("\nOA setup game 1 of 2" + SETUP_GAMES + wanted not in report or
                SETUP_GAMES + other in report or "OA setup language" in report or
                "OA setup online" in report or "OA setup buttons" in report):
            sys.exit(f"{what} did not ask for {wanted} alone\n{report[-6000:]}")

    # Total Annihilation is missing. The steps after Cancel reach the same menu.
    with tempfile.TemporaryDirectory() as home:
        root, env, prefs = fresh_home(home)
        env.pop("OA_GAME_DIR", None)
        with prefs.open("a", encoding="utf-8") as stored:
            stored.write('"open-annihilation.last-game" "kingdoms"\n')
        shot = root / "setup.png"
        script = root / "input.json"
        steps = [tap("touch", "accept", (544, 36)), tap("touch", "accept", (505, 150)),
                 tap("key", "cancel"), tap("touch", "accept", (604, 36)), tap("key", "cancel")]
        script.write_text(json.dumps(dict(
            setup=dict(events=tap("key", "cancel"), snapshot=str(shot)),
            steps=[dict(frame=frame, events=events) for frame, events in enumerate(steps, 2)]
        )), encoding="utf-8")
        run = subprocess.run([game, "--skip-intro", "--mute", "--preferences-file", str(prefs),
                              "--user-folder", str(root / "player"), "--input-events", str(script),
                              "--frames", str(len(steps) + 3)], cwd=root, env=env, timeout=90,
                             capture_output=True, text=True, encoding="utf-8", errors="replace")
        report = run.stdout + run.stderr
        if run.returncode:
            sys.exit(f"Install over Kingdoms: status {run.returncode}\n{report[-6000:]}")
        asked(run.stdout, "totala", "kingdoms", "Install over Kingdoms")
        in_order(run.stdout, ["OA screen " + GAMES, "OA setup game 1 of 2", "OA screen mainmenu1",
                              "OA screen oa_settings", "OA screen mainmenu1"],
                 "Install over Kingdoms")
        setup_picture(shot, "Install over Kingdoms")
        if "open-annihilation.setup-folder" in prefs.read_text(encoding="utf-8"):
            sys.exit("Cancel kept a folder")

    # Kingdoms is missing. Total Annihilation plays its own copy by then.
    with tempfile.TemporaryDirectory() as home:
        root, env, prefs = fresh_home(home)
        env.pop("OA_KINGDOMS_GAME_DIR", None)
        with prefs.open("a", encoding="utf-8") as stored:
            stored.write('"open-annihilation.last-game" "totala"\n'
                         f'"open-annihilation.game-directory" "{env["OA_GAME_DIR"]}"\n')
        shot = root / "setup.png"
        script = root / "input.json"
        script.write_text(json.dumps(dict(
            setup=dict(events=tap("key", "cancel"), snapshot=str(shot))
        )), encoding="utf-8")
        player = root / "player"
        command = [game, "--skip-intro", "--mute", "--resolution", "640x480",
                   "--preferences-file", str(prefs), "--user-folder", str(player),
                   "--input-events", str(script)]
        with driven_run(command, root, env, "Install over Total Annihilation") as (client, lines):
            if not (player / "Games" / "totala" / ".oa-content").is_file():
                raise automation.AutomationFailure("Total Annihilation made no copy of its own")
            ta_settings.click(client, "oa.button")
            ta_settings.wait_control(client, "oa.library.games.kingdoms.locate")
            ta_settings.click(client, "oa.library.games.kingdoms.locate")
            # The setup has the window until Cancel, so this answer comes after it.
            row = ta_settings.wait_control(client, "oa.library.games.totala.state")
            if "Playing" not in row.get("text", ""):
                raise automation.AutomationFailure(f"The running game changed: {row}")
            ta_settings.click(client, "oa.library.close")
            ta_settings.back_on_main_menu(client)
            if client.request("screen").get("screen") != "main_menu":
                raise automation.AutomationFailure("Total Annihilation left its main menu")
            asked("".join(lines), "kingdoms", "totala", "Install over Total Annihilation")
        setup_picture(shot, "Install over Total Annihilation")

    # Kingdoms is named on the command line. The game located is played all the same.
    with tempfile.TemporaryDirectory() as home:
        root, env, prefs = fresh_home(home)
        located = env.pop("OA_GAME_DIR")
        with prefs.open("a", encoding="utf-8") as stored:
            stored.write('"open-annihilation.last-game" "kingdoms"\n')
        script = root / "input.json"
        tab, press = tap("key", "tab"), tap("key", "accept")
        script.write_text(json.dumps(dict(
            setup=dict(events=press + tab * 4 + press, locate=[located]),
            steps=[dict(frame=2, events=tap("touch", "accept", (544, 36))),
                   dict(frame=3, events=tap("touch", "accept", (505, 150)))]
        )), encoding="utf-8")
        command = [game, "--game-dir", env["OA_KINGDOMS_GAME_DIR"], "--skip-intro", "--mute",
                   "--resolution", "640x480", "--preferences-file", str(prefs),
                   "--user-folder", str(root / "player"), "--input-events", str(script)]
        with driven_run(command, root, env, "Install, then play") as (_, lines):
            asked("".join(lines), "totala", "kingdoms", "Install, then play")
    print("Install asks for the missing game alone, Cancel keeps the running one, and Next plays it")


def added_game_keeps_answers(game):
    """Total Annihilation is added to Kingdoms. Next in both welcomes changes no answer."""
    import check_native_automation as automation
    import check_native_automation_settings as ta_settings

    kept = ['"open-annihilation.language" "system"',
            '"open-annihilation.install-id.coreprime" "off"',
            '"open-annihilation.update-check" "when-asked"',
            '"open-annihilation.content-updates" "never"']
    names = [line.split(" ")[0] for line in kept]
    with tempfile.TemporaryDirectory() as home:
        root, env, prefs = fresh_home(home)
        located = env.pop("OA_GAME_DIR")
        header = native_offline.preferences_text().splitlines()[0]
        prefs.write_text("\n".join([header, *kept, '"open-annihilation.last-game" "kingdoms"\n']),
                         encoding="utf-8")
        script = root / "input.json"
        tab, press = tap("key", "tab"), tap("key", "accept")
        # Each step of Kingdoms' welcome opens on its choice, and Return goes on.
        steps = [press] * 3 + [tap("touch", "accept", (544, 36)), tap("touch", "accept", (505, 150))]
        script.write_text(json.dumps(dict(
            setup=dict(events=press + tab * 4 + press, locate=[located]),
            steps=[dict(frame=frame, events=events) for frame, events in enumerate(steps, 5)]
        )), encoding="utf-8")
        command = [game, "--game-dir", env["OA_KINGDOMS_GAME_DIR"], "--skip-intro", "--mute",
                   "--first-run", "--resolution", "640x480", "--preferences-file", str(prefs),
                   "--user-folder", str(root / "player"), "--input-events", str(script)]
        with driven_run(command, root, env, "An added game") as (client, lines):
            # The step opens with the focus on the choice that is made.
            choice = ta_settings.wait_control(client, "oa.first-run.online.not-now")
            if not choice.get("focused"):
                raise automation.AutomationFailure(f"The step did not open on Not now: {choice}")
            ta_settings.click(client, "oa.first-run.online.next")
            ta_settings.wait_control(client, "oa.first-run.buttons.start")
            in_order("".join(lines), ["first-run: showing step language",
                                      "first-run: showing step online",
                                      "first-run: showing step buttons", "OA setup game 1 of 2",
                                      "first-run: showing step online",
                                      "first-run: showing step buttons"], "An added game")
        saved = prefs.read_text(encoding="utf-8").splitlines()
        left = [line for line in saved if line.split(" ")[0] in names]
        if sorted(left) != sorted(kept):
            sys.exit(f"An added game: Next stored {left} over {kept}")
    print("A game that is added keeps the answers the first one's player gave")


def main():
    """Use SDL for the locked run and headless dispatch for a full switch."""
    locked = "--locked" in sys.argv
    if locked and sys.platform.startswith("linux"):
        discover(sys.argv[1])
    picture(sys.argv[1], locked)
    if locked:
        skirmish(sys.argv[1])
        saved_settings(sys.argv[1])
        one_dialog(sys.argv[1])
        kingdoms_keys(sys.argv[1])
    else:
        first_start(sys.argv[1])
        copy_kingdoms(sys.argv[1])
        install_copies(sys.argv[1])
        install_from_switcher(sys.argv[1])
        added_game_keeps_answers(sys.argv[1])
        shared_choices(sys.argv[1])
    demo = os.environ.get("OA_KINGDOMS_DEMO_DIR")
    if not locked and demo and (Path(demo) / "demo.hpi").is_file():
        play_demo(sys.argv[1], Path(demo) / "demo.hpi")
        for size in ("640x480", "1920x1080"):
            choose_demo(sys.argv[1], Path(demo) / "demo.hpi", size)
    for menu in ("mainmenu1", "mainmenu"):
        for device in ("key", "pad", "touch"):
            if not play(sys.argv[1], menu, device, locked):
                return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
