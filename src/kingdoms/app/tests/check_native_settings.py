#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Work Settings over Kingdoms' menus and battles, as a player does.

The first check turns an installed graphics pack off and on.

Every run has a window on the dummy display and is driven by input events
alone: a skirmish is started, Settings is opened over the battle with its
shortcut, Graphics is shown and scrolled to its end, where the heading
Graphics packs has one switch for each installed pack that is for Kingdoms.

Without a pack, or with a pack for the other game alone, Graphics has no such
heading. A pack for Kingdoms has a row with its name and version, On. A press
turns it Off, and OK stores 0 under the pack's own key and nothing else of the
pack. The next start shows the row Off; a press and OK store 1. The row is
worked in each renderer, and locked in none.

The switch is worked over a battle with a lodestone, which the player built by
clicks and saved, and which the pack gives a model of. With the pack On the
picture shows the pack's colours over the lodestone. When OK has closed
Settings with the pack Off and Escape the battle's menu, the lodestone and the
ground about it are what the same battle shows with no pack installed; On
brings the pack's colours back in that battle. A pack left Off is still out of
the picture after a restart.

With --surface the check is of Settings itself, in windows of 800x600 and
1600x1200 and on a display of twice the density. It opens over the main menu,
a battle's own menu, a battle's exit panel and the menu a player looks at
before a game. In each, Cancel puts a changed setting back, OK keeps it, and
the key editor, opened from Controls or at Kingdoms' own keys from Games,
stands over Settings.
Interface size sets the dialog's size. HUD scaling, Text size and the modern
fonts, which the other game keeps in the same preferences and Kingdoms has no
row for, leave it alone.

With --rows the check is of what the rows say and do: the game's files over
Game Content's buttons, the rows Kingdoms leaves out, the Classic look in the
game's own fonts, a language that shows as it is chosen, and a phone's window,
which Settings fills over a battle.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import closing
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from battle_steps import check, click, key, leave_battle, native_offline
from check_native_campaign import scroll
from check_native_display import GRAPHICS, RENDERER_KEY, RENDERERS, SIZE_KEY, Player, environment, write_steps
import check_native_fark as fark
from check_native_overlay import CAPITALS, CONTROL, ESCAPE, F1, GEAR, OK, SHORTCUT, SKIRMISH, WINDOWS, Shown
from check_native_pack_models import BODY_POINTS, CENTRE, PACK, nearest_block, square, write_pack

HEADING = "Dialog line GRAPHICS PACKS"
ROW = "settings.graphics-pack-1"
SECOND = "settings.graphics-pack-2"
KEY = '"open-annihilation.graphics-pack.{}"'
# The wheel over the open section, turned past the end of Graphics.
TO_THE_END = [{"kind": "pointer_move", "x": 392, "y": 240}] + [{"kind": "wheel", "dx": 0, "dy": -1}] * 160
# A pack of one picture. The games' line is left out for a pack of the base game.
MANIFEST = """oagfx: 1
id: {id}
name: {name}
version: "{version}"
author:
  name: The Open Annihilation Authors
licence: Original work.
{games}assets:
  - original: panel
    file: panel.rgba
    role: texture
    format: rgba8
    width: 1
    height: 1
"""
FOR_KINGDOMS = "supportedGames: [kingdoms]\n"

# Aramon's lodestone: its pieces, as the game's files name them, and the model
# the pack gives it, the two squares check_native_pack_models.py holds above it.
LODESTONE = {"aralode": (("ara_gpoly", "aralode", "aralode_off"), (square(-CENTRE), square(CENTRE)))}
ENTER = key(13, 40)
LETTER = key(102, 9)
PAUSE = key(1073741896, 72)
SAVE = [CONTROL[0], *key(115, 22), CONTROL[1]]
LOAD = [CONTROL[0], *key(108, 15), CONTROL[1]]
# A skirmish from the menu with fixed starts, the king chosen by a click, his
# lodestone's button, eight cells down the map and the sacred site there.
SITE = (144, 265)
BUILD = [None, click(121, 298), click(564, 137), click(563, 432), None, click(256, 185), None, None,
         click(160, 406), scroll(81, 8), None, click(*SITE)]
# The lodestone is finished well before this many ticks have passed.
BUILT = 1000
LODESTONE_SLOT = 131
# The part of the picture compared, from where the lodestone stands: its west
# half and the ground there, which the pack's square covers. The king stands
# to the east and moves as he waits.
WEST = (-32, -44, -8, 20)


def install(user, pack, name, version, games):
    """Puts a pack into the player's Graphics folder."""
    folder = user / "Graphics" / pack
    folder.mkdir(parents=True)
    (folder / "oagfx.yaml").write_text(
        MANIFEST.format(id=pack, name=name, version=version, games=games), encoding="utf-8")
    (folder / "panel.rgba").write_bytes(bytes((40, 80, 120, 255)))


def lodestone_save(game):
    """Builds a lodestone by clicks, saves the battle with its keys and returns the saved file."""
    with tempfile.TemporaryDirectory() as folder:
        user = Path(folder) / "user"
        user.mkdir()
        check([game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute", "--seed", "7"],
              "lodestone built", [*BUILD, *[None] * BUILT, SAVE, LETTER, ENTER, None], None,
              f"Construction slot {LODESTONE_SLOT} ARALODE ", "Saved battle to ", extra=("--user-folder", str(user)))
        return (user / "Saves" / "f.tak").read_bytes()


class Battle:
    """One player's folder, and Settings' Graphics packs over a battle in it.

    With `save` the battle is the saved one, loaded with its keys and paused
    at once: a lodestone turns its stone as time passes, and a window keeps
    the clock's time, so only a battle that stands still looks the same
    however long a frame took.
    """

    def __init__(self, game, folder, keep, name, *stored, capable=(), save=None):
        self.player = Player(game, folder, keep, name, *stored)
        self.user = self.player.home / "user"
        self.user.mkdir()
        self.arguments = ("--user-folder", str(self.user), *capable)
        opened = self.player.play("open", [GEAR], *self.arguments)
        self.accept = opened.press(OK)
        self.battle = [*SKIRMISH, None]
        if save:
            (self.user / "Saves").mkdir()
            (self.user / "Saves" / "f.tak").write_bytes(save)
            self.battle += [LOAD, ENTER, PAUSE, None]
        self.settings = [SHORTCUT, opened.press(GRAPHICS), TO_THE_END]
        self.steps = [*self.battle, F1, *self.settings]

    def view(self, what, *more):
        """Plays steps in the battle and returns the picture of it that follows the last of them."""
        # Loading can take a tick before Pause. Only a picture drawn before
        # that tick has a model list. The saved view still puts the lodestone
        # on the site clicked in BUILD.
        player = self.player
        name = f"{player.name}, {what}"
        with tempfile.TemporaryDirectory(dir=player.home) as work:
            game = fark.automation.Game(
                player.game, os.environ["OA_KINGDOMS_GAME_DIR"], Path(work),
                ["--game", "kingdoms", "--preferences-file", player.preferences, *self.arguments,
                 "--input-events", write_steps(player.home, self.battle)],
                profile=False, keeps_data=False, variables=environment(player.home))
            try:
                with closing(fark.connect(game)) as client:
                    live = fark.Player(client, game)
                    paused = live.until("paused save", lambda s: s["screen"] == "battle"
                                        and client.ask("match")["paused"])
                    for events in more:
                        if events:
                            client.ask("input", events=events)
                    end = live.reach("battle", [])
                    (width, height), pixels = fark.presented(client)
                    if end["tick"] != paused["tick"] or not client.ask("match")["paused"]:
                        sys.exit(f"{name}: the battle did not stay paused")
                    client.ask("quit")
                    game.wait_end()
            finally:
                game.stop()
        picture = f"P6\n{width} {height}\n255\n".encode() + pixels
        if player.keep:
            (player.keep / (re.sub(r"[^\w]+", "-", name) + ".ppm")).write_bytes(picture)
        shown = Shown(name, "\n".join(game.lines), picture)
        if not re.search(r"Restored chapter at tick .*?Paused at tick ", shown.report, re.S):
            shown.fail("the saved battle was not loaded and paused")
        return shown

    def play(self, what, *more):
        """Opens Graphics over a battle at its end, plays more steps, and returns the last dialog."""
        shown = self.player.play(what, [*self.steps, *more, None], *self.arguments)
        if "f2menuskirmish" not in shown.screens:
            shown.fail(f"Settings was not opened over a battle: {shown.screens}")
        shown.last = shown.report.rsplit("Dialog oa_settings", 1)[-1]
        return shown

    def stored(self, pack):
        """The stored switch of a pack, or None."""
        return self.player.stored(KEY.format(pack))

    def pack_lines(self):
        """Every stored line that names a graphics pack."""
        text = self.player.preferences.read_text(encoding="utf-8")
        return [line for line in text.splitlines() if "graphics-pack." in line]


def check_lists(game, keep):
    """No heading without a pack for Kingdoms; one row for each that is."""
    with tempfile.TemporaryDirectory() as folder:
        battle = Battle(game, folder, keep, "packs listed")
        bare = battle.play("no pack")
        if HEADING in bare.report or ROW in bare.controls:
            bare.fail("Graphics packs shows with no pack installed")
        install(battle.user, "base-only", "Base only", "3.0", "")
        other = battle.play("the other game's pack")
        if HEADING in other.report or ROW in other.controls:
            other.fail("a pack for the other game alone has a row")
        install(battle.user, "stone-keep", "Stone Keep", "2.1", FOR_KINGDOMS)
        one = battle.play("one pack")
        for line in (HEADING, "Dialog line Stone Keep", "Dialog line Version 2.1"):
            if line not in one.last:
                one.fail(f"Graphics does not show {line!r}")
        if "Base only" in one.report or SECOND in one.controls:
            one.fail("the other game's pack has a row beside this game's")
        if one.values.get(ROW) != "On":
            one.fail(f"the row starts {one.values.get(ROW)}, not On")
        if not 100 < one.place(ROW)[1] < one.place(OK)[1] - 20:
            one.fail(f"the row is out of view at {one.place(ROW)}")
        install(battle.user, "ice-keep", "Ice Keep", "0.4", "supportedGames: [totala, kingdoms]\n")
        two = battle.play("two packs")
        if SECOND not in two.controls or "Dialog line Ice Keep" not in two.last:
            two.fail("the second pack for Kingdoms has no row")
        if battle.pack_lines():
            two.fail(f"looking stored {battle.pack_lines()}")
        print(f"{one.name}: {one.place(ROW)}; {two.name}: {two.place(SECOND)}")


def lodestone(shown, at):
    """What a battle's picture shows over the lodestone and beside it, west of the king who stands by it."""
    x, y = at
    left, top, right, bottom = WEST
    width = shown.size[0]
    return [shown.pixels[3 * (row * width + x + left):3 * (row * width + x + right)]
            for row in range(y + top, y + bottom)]


def require_model(shown, at):
    """The picture shows the pack's colours over the lodestone."""
    x, y = at
    for across, down, block in BODY_POINTS:
        at = 3 * ((y + down) * shown.size[0] + x + across)
        colour = tuple(shown.pixels[at:at + 3])
        if nearest_block(colour) != block:
            shown.fail(f"{colour} over the lodestone is not block {block} of the pack's picture")


def require_original(shown, bare, at):
    """The lodestone and the ground beside it are what the battle shows with no pack installed."""
    if lodestone(shown, at) != lodestone(bare, at):
        shown.fail("the lodestone is not the one drawn with no pack installed")


def check_switch(game, keep, save, word):
    """The switch over a battle with a lodestone, in one renderer: the row, the choice kept and the picture."""
    capable = ("--force-capable",) if word == "full-3d" else ()
    with tempfile.TemporaryDirectory() as folder:
        battle = Battle(game, folder, keep, f"switch in {word}", f'{RENDERER_KEY} "{word}"',
                        capable=capable, save=save)
        bare = battle.view("no pack")
        write_pack(battle.user, LODESTONE)
        drawn = battle.view("pack on")
        lines = re.findall(r"^Renderer: (\S+) \(", drawn.report, re.M)
        if set(lines) != {word}:
            drawn.fail(f"the battle names {lines}, not {word}")
        require_model(drawn, SITE)
        page = battle.play("row")
        if page.values.get(ROW) != "On":
            page.fail(f"the row starts {page.values.get(ROW)}, not On")
        press = page.press(ROW + ".off")
        # A press alone changes the row and stores nothing.
        off = battle.play("off", press)
        if off.values.get(ROW) != "Off" or battle.pack_lines():
            off.fail(f"a press shows {off.values.get(ROW)} and stores {battle.pack_lines()}")
        # OK goes back to the battle's menu and Escape to the battle.
        closed = battle.view("off and OK", F1, *battle.settings, press, battle.accept, ESCAPE)
        if closed.screens[-3:] != ["oa_settings", "f2menuskirmish", "battlemenusingle"]:
            closed.fail(f"OK and Escape did not go back to the battle: {closed.screens}")
        if battle.stored(PACK) != "0" or len(battle.pack_lines()) != 1:
            closed.fail(f"OK stored {battle.pack_lines()}")
        require_original(closed, bare, SITE)
        # The next start reads the choice, and draws by it.
        again = battle.play("next start")
        if again.values.get(ROW) != "Off":
            again.fail(f"after a restart the row is {again.values.get(ROW)}, not Off")
        require_original(battle.view("next start's battle"), bare, SITE)
        # That battle starts without the pack, and OK brings the model back into it.
        back = battle.view("on and OK", F1, *battle.settings, again.press(ROW + ".on"), battle.accept,
                           ESCAPE)
        if battle.stored(PACK) != "1" or len(battle.pack_lines()) != 1:
            back.fail(f"the pack turned on stored {battle.pack_lines()}")
        require_model(back, SITE)
        last = battle.play("on again")
        if last.values.get(ROW) != "On":
            last.fail(f"the pack turned on shows {last.values.get(ROW)}")
        print(f"{page.name}: off stored 0 and drew the game's lodestone, kept by the next start; "
              "on stored 1 and drew the pack's")


CANCEL = "settings.cancel"
INTERFACE = "settings.nav.user-interface"
CONTROLS = "settings.nav.controls"
# The key layout card's button that opens the key editor.
EDITOR = "settings.key-layout.edit"
GAMES = "settings.nav.games"
KEYS = "settings.games.keys.change"
FRAME = "settings.window-frame"
FRAME_KEY = '"open-annihilation.window-frame"'
FONTS_ON = '"open-annihilation.modern-fonts" "1"'
FONTS_OFF = '"open-annihilation.modern-fonts" "0"'
# The menu's picture without a window, and the battle's at first.
PLAIN = (640, 480)


def places(size):
    """The ways to Settings: the steps before, the step that opens it and the menu under it."""
    leave = leave_battle((size[0] - PLAIN[0]) // 2, (size[1] - PLAIN[1]) // 2)
    battle = [*SKIRMISH, None]
    return {
        "main menu": ([], GEAR, "mainmenu1"),
        "battle menu": ([*battle, F1], SHORTCUT, "f2menuskirmish"),
        "exit panel": ([*battle, *leave[:2]], SHORTCUT, "singleplayerexitmenu"),
    }


def require_settings(shown, over, changed):
    """Settings shows over the menu named, with Window frame as given."""
    if shown.screens[-1] != "oa_settings" or [*shown.screens[-2:-1], over][0] != over:
        shown.fail(f"Settings does not show over {over}: {shown.screens}")
    word = "Always shown" if changed else "Hidden in play"
    if shown.values.get(FRAME) != word:
        shown.fail(f"Window frame is {shown.values.get(FRAME)}, not {word}")


def check_place(game, keep, window, where, *arguments):
    """One way to Settings: Cancel, both ways to the key editor and OK, each after a changed setting."""
    size = PLAIN if arguments else window.pixels
    before, opening, over = places(size)[where]
    with tempfile.TemporaryDirectory() as folder:
        name = f"{window.name}, {where}" + ("".join(arguments).replace("--", ", ") if arguments else "")
        player = Player(game, folder, keep, name, FONTS_ON,
                        f'{SIZE_KEY} "{window.points[0]}x{window.points[1]}"')

        def run(what, *steps):
            if arguments:
                # Without a window the picture is the game's own space.
                steps = [[{part: value for part, value in event.items() if part != "space"}
                          for event in step] if isinstance(step, list) else step for step in steps]
            return player.play(what, [*before, opening, *steps, None], *arguments)

        opened = run("opened")
        page = run("page", opened.press(INTERFACE))
        require_settings(page, over, False)
        change = [page.press(INTERFACE), page.press(FRAME + ".always-shown")]
        changed = run("changed", *change)
        require_settings(changed, over, True)
        if player.stored(FRAME_KEY) is not None:
            page.fail("a press alone stored the choice")
        back = [opening, page.press(INTERFACE)]
        put_back = run("Cancel", *change, changed.press(CANCEL), *back)
        if put_back.screens[-3:] != ["oa_settings", over, "oa_settings"]:
            put_back.fail(f"Cancel did not go back to {over}: {put_back.screens}")
        require_settings(put_back, over, False)
        changed_controls = run("Controls", *change, changed.press(CONTROLS))
        editor = run("key editor", *change, changed.press(CONTROLS), changed_controls.press(EDITOR))
        if editor.screens[-2:] != ["oa_settings", "oa_key-editor"]:
            editor.fail(f"Edit keys did not open the key editor over Settings: {editor.screens}")
        # Games is one of the last sections, which may be out of view.
        down = [*change, changed.press(CONTROLS)[:1] + [{"kind": "wheel", "dx": 0, "dy": -1}] * 40]
        # The button is near the page's end.
        games = [*down, run("sections", *down).press(GAMES),
                 changed.press(CANCEL)[:1] + [{"kind": "wheel", "dx": 0, "dy": -1}] * 80]
        keys = run("Kingdoms' own keys", *games, run("Games", *games).press(KEYS))
        if keys.screens[-2:] != ["oa_settings", "oa_key-editor"]:
            keys.fail(f"Games did not open the key editor over Settings: {keys.screens}")
        if player.stored(FRAME_KEY) is not None:
            keys.fail("Cancel or the key editor kept the choice")
        kept = run("OK", *change, changed.press(OK), opening, changed.press(INTERFACE))
        require_settings(kept, over, True)
        if player.stored(FRAME_KEY) != "always-shown":
            kept.fail(f"OK stored {player.stored(FRAME_KEY)}, not always-shown")
        require_settings(run("next start", changed.press(INTERFACE)), over, True)
        print(f"{name}: Cancel and both ways to the key editor kept nothing, OK kept the choice")


def check_scales(game, keep, window):
    """Interface size sets the dialog's scale; HUD scaling and Text size leave it."""
    cases = {
        "as it starts": ((), window.scale, window.scale),
        "Interface size 100%": (("interface-size", "100"), 100, 100),
        "HUD scaling off": (("hud-scaling", "0"), window.scale, window.scale),
        "Text size 150%": (("text-size", "150"), window.scale, window.scale),
    }
    if window.scale == 150:
        # The other game takes 150% away with its modern fonts, and Kingdoms does not.
        cases["Interface size 150% without modern fonts"] = (("interface-size", "150"), 150, 150)
    if window.pixels[1] >= 1200:
        cases["Interface size 200%"] = (("interface-size", "200"), 200, 200)
    ways = places(window.pixels)
    for what, (setting, *scales) in cases.items():
        with tempfile.TemporaryDirectory() as folder:
            stored = ['"open-annihilation.{}" "{}"'.format(*setting)] if setting else []
            fonts = FONTS_OFF if "without modern fonts" in what else FONTS_ON
            player = Player(game, folder, keep, f"{window.name}, {what}", fonts,
                            f'{SIZE_KEY} "{window.points[0]}x{window.points[1]}"', *stored)
            for where, scale in zip(("main menu", "battle menu"), scales):
                before, opening, _ = ways[where]
                shown = player.play(where, [*before, opening, None])
                name, *drawn = shown.dialogs[-1][:4]
                tall = shown.capitals(OK)
                print(f"{shown.name}: {name} at {drawn[2]}%, capitals {tall} pixels high")
                if name != "oa_settings" or int(drawn[2]) != scale or tall != CAPITALS[scale]:
                    shown.fail(f"Settings is not drawn at {scale}%, {CAPITALS[scale]} pixels high")


def check_surface(game, keep, window):
    """Every way to Settings in one window, and its scales."""
    ways = [(check_place, where) for where in places(window.pixels)]
    ways.append((check_scales,))
    if window is WINDOWS[0]:
        ways.append((check_place, "main menu", "--headless-check"))
    with ThreadPoolExecutor(max_workers=2) as pool:
        parts = [pool.submit(part, game, keep, window, *more) for part, *more in ways]
    return [part.exception() for part in parts if part.exception()]


def surface_windows(options):
    """Checks each window in a process of its own, as the display's density is the process's."""
    keep = ["--keep", options.keep] if options.keep else []
    runs = [subprocess.Popen([sys.executable, __file__, *keep, "--window", window.name, options.game],
                             env=dict(os.environ, OA_PIXEL_DENSITY=str(window.density)))
            for window in WINDOWS]
    return [f"{window.name} failed" for window, run in zip(WINDOWS, runs) if run.wait()]


CONTENT = "settings.nav.game-content"
LANGUAGE = "settings.nav.language"
LIST = "settings.language"
LOOK_KEY = '"open-annihilation.ui.look"'
# The sections, and of each some rows Kingdoms has and some it leaves out.
SECTIONS = {
    CONTROLS: (("wheel-zoom", "left-click-orders"), ()),
    "settings.nav.accessibility": (("always-show-focus",), ()),
    GRAPHICS: (("renderer", "graphics-card", "anti-aliasing", "unlocked-camera"), ("nanolathe-lighting",)),
    INTERFACE: (("menu-scaling", "interface-size", "look"), ("play-any-game",)),
    LANGUAGE: (("language",), ()),
    "settings.nav.engine-limits": (("unit-limit",), ("path-search", "enhanced-mode")),
    "settings.nav.updates": (("update-check",), ()),
    "settings.nav.developer": (("developer-mode", "frame-stats", "update-channel", "kit-gallery.show",
                                "active-only", "restore-profile-values"), ()),
}


def last_dialog(shown):
    """The report of the last dialog a run showed."""
    return shown.report.rsplit("Dialog oa_settings", 1)[-1]


def check_renderer_line(game, keep):
    """Before any battle the line under Renderer describes the renderer chosen."""
    status = RENDERERS["full-3d"][1]
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "renderer's line", f'{RENDERER_KEY} "full-3d"')
        opened = player.play("open", [GEAR], "--force-capable")
        page = player.play("stored", [GEAR, opened.press(GRAPHICS)], "--force-capable")
        two = player.play("Hardware 2D", [GEAR, opened.press(GRAPHICS),
                                         page.press("settings.renderer.hardware-2d")], "--force-capable")
        back = player.play("Full 3D", [GEAR, opened.press(GRAPHICS),
                                      page.press("settings.renderer.hardware-2d"),
                                      page.press("settings.renderer.full-3d")], "--force-capable")
        for shown in (page, back):
            if f"Dialog line {status}" not in last_dialog(shown):
                shown.fail(f"Full 3D's line is not {status!r}")
        if "Dialog line Hardware 2D" not in last_dialog(two):
            two.fail("Hardware 2D's line does not name it")
        print(f"{page.name}: {status}")


def check_content(game, keep):
    """Game Content lists Kingdoms' files over its three buttons, and none of the other game's."""
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "Game Content", f'{SIZE_KEY} "800x600"')
        opened = player.play("open", [GEAR])
        # The check of the copy has nothing to read, and is done in a few frames.
        page = player.play("page", [GEAR, opened.press(CONTENT), *[None] * 30])
        last = last_dialog(page)
        for name in ("Total Annihilation: Kingdoms", "Iron Plague"):
            if f"Dialog line {name}\n" not in last:
                page.fail(f"Game Content does not list {name}")
        for name in ("Core Contingency", "Battle Tactics"):
            if name in last:
                page.fail(f"Game Content lists {name}, the other game's")
        # Nothing is copied. Both are where the game was found, and the demo is nowhere.
        if last.count(" · Installed · not checked\n") != 2 or last.count("Not added") != 1 or "Checking" in last:
            page.fail("Game Content does not say that Kingdoms and Iron Plague are installed")
        buttons = [page.place("settings.content-" + word)[1]
                   for word in ("check.check-again", "copy.copy-again", "open.open-folder")]
        if buttons != sorted(buttons):
            page.fail(f"the buttons are at {buttons}")
        print(f"{page.name}: Kingdoms' files over the buttons at {buttons}")
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "Game Content, copied", f'{SIZE_KEY} "800x600"')
        # The game's archives where the setup copies them.
        copied = player.home / "user" / "Kingdoms"
        copied.mkdir(parents=True)
        for archive in Path(os.environ["OA_KINGDOMS_GAME_DIR"]).iterdir():
            if archive.suffix.lower() == ".hpi" and not archive.name.startswith("IP"):
                native_offline.bring_in(archive, copied / archive.name)
        user = ("--user-folder", str(player.home / "user"))
        page = player.play("page", [GEAR, opened.press(CONTENT), *[None] * 600], *user)
        last = last_dialog(page)
        if "All files match" not in last or last.count("Not added") != 1:
            page.fail("the game's copy is not listed as it is")
        print(f"{page.name}: All files match")


def inks(shown, control):
    """How many colours a button's caption and face are drawn in."""
    x, y, width, height = shown.place(control)
    inset = height // 5
    colours = set()
    for row in range(y + inset, y + height - inset):
        start = 3 * (row * shown.size[0] + x + inset)
        line = shown.pixels[start:start + 3 * (width - 2 * inset)]
        colours |= {line[at:at + 3] for at in range(0, len(line), 3)}
    return len(colours)


def check_look(game, keep):
    """Classic writes in the game's own fonts, which have no soft edges."""
    colours = {}
    for word in ("modern", "classic"):
        with tempfile.TemporaryDirectory() as folder:
            player = Player(game, folder, keep, f"{word} look", f'{SIZE_KEY} "800x600"', f'{LOOK_KEY} "{word}"')
            shown = player.play("open", [GEAR])
            colours[word] = inks(shown, CANCEL)
    if colours["classic"] != 2 or colours["modern"] < 8:
        sys.exit(f"the letters of Cancel and its face have {colours} colours, not two in the Classic look")
    print(f"looks: Cancel is drawn in {colours}")


def check_language(game, keep):
    """A language chosen in the list shows at once, over the menu and over a battle."""
    for where, before in (("menu", [GEAR]), ("battle", [*SKIRMISH, None, F1, SHORTCUT])):
        with tempfile.TemporaryDirectory() as folder:
            player = Player(game, folder, keep, f"language over the {where}", f'{SIZE_KEY} "800x600"')
            opened = player.play("open", before)
            page = [*before, opened.press(LANGUAGE)]
            row = player.play("page", page)
            listed = [*page, row.press(LIST, 8)]
            german = player.play("list", listed).press(LIST + ".de")
            chosen = player.play("chosen", [*listed, german, None])
            if chosen.screens[-1] != "oa_settings":
                chosen.fail(f"the choice left Settings: {chosen.screens}")
            if chosen.values.get(CANCEL) != "Abbrechen":
                chosen.fail(f"after the choice Cancel says {chosen.values.get(CANCEL)}")
            if player.stored('"open-annihilation.language"') is not None:
                chosen.fail("a choice alone stored the language")
            print(f"{chosen.name}: Cancel says Abbrechen before OK")


def check_sections(game, keep):
    """Each section lists the rows Kingdoms acts on, and none that would do nothing."""
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "sections", f'{SIZE_KEY} "1600x1200"')
        opened = player.play("open", [GEAR])
        for section, (kept, gone) in SECTIONS.items():
            shown = player.play(section, [GEAR, opened.press(section)])
            controls = re.findall(r"^Dialog control settings\.(\S+) ", last_dialog(shown), re.M)
            if missing := [row for row in kept if row not in controls]:
                shown.fail(f"{section} has no {missing}")
            if idle := [row for row in gone if row in controls]:
                shown.fail(f"{section} lists {idle}, which do nothing here")
            print(f"{shown.name}: {len(controls)} controls")


def check_phone(game, keep):
    """Over a battle in a phone's window, worked with a finger, Settings fills the window."""
    width, height = 852, 393
    touch = [{"kind": kind, "x": 2, "y": 2, "space": "window"} for kind in ("finger_down", "finger_up")]
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "phone")
        finger = touch
        shown = player.play("battle", [*SKIRMISH, None, finger, SHORTCUT, None],
                            "--resolution", f"{width}x{height}")
        if shown.screens[-1] != "oa_settings":
            shown.fail(f"the shortcut opened no Settings: {shown.screens}")
        x, y, wide, high = shown.controls["settings.close-x"]
        if x + wide < width - 24 or y > 24 or min(wide, high) < 44:
            shown.fail(f"Settings leaves room round it: its close button is at {(x, y, wide, high)}")
        for name in (OK, CANCEL, LANGUAGE):
            if shown.controls[name][3] < 44:
                shown.fail(f"{name} is too low for a finger: {shown.controls[name]}")
        page = player.play("touch", [*SKIRMISH, None, finger, SHORTCUT, None,
                                      shown.press("settings.nav.touch")],
                           "--resolution", f"{width}x{height}")
        controls = re.findall(r"^Dialog control settings\.(\S+) ", last_dialog(page), re.M)
        # A phone's battle reads these: a drag, whether QUEUE and ADD stay on,
        # a vibration when a control acts, and how large the controls are drawn.
        acted = ("touch-drag", "touch-latches", "touch-haptics", "touch-control-size")
        if missing := [row for row in acted if row not in controls]:
            page.fail(f"the Touch page has no {missing}")
        print(f"{shown.name}: Settings fills the window, with the Touch rows a phone reads")


def check_focus(game, keep):
    """Always show focus lets Escape leave the marks and keeps the battle menu's keys."""
    right, up, down, tab = key(1073741903, 79), key(1073741906, 82), key(1073741905, 81), key(9, 43)
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "Always show focus", '"open-annihilation.access.always-show-focus" "1"')
        size = ("--resolution", "640x480")
        main = player.play("main menu", [right, ESCAPE, ESCAPE, ENTER, tab, tab, ENTER], *size)
        if main.size != PLAIN or main.screens != ["oa_settings"]:
            main.fail(f"Escape then two Tabs did not reach Settings: {main.screens}")
        menu = [*SKIRMISH, None, F1]
        battle = player.play("battle menu", [*menu, up, down, tab, ENTER], *size)
        if battle.size != PLAIN or "f2menuskirmish" not in battle.screens or "oa_settings" in battle.screens:
            battle.fail(f"the battle menu lost its keys: {battle.screens}")
        settings = player.play("Settings from battle", [*menu, right, ENTER], *size)
        if settings.screens[-2:] != ["f2menuskirmish", "oa_settings"]:
            settings.fail(f"Right and Enter did not open Settings: {settings.screens}")


def row_parts(options):
    """What the rows say and do, three at a time."""
    with ThreadPoolExecutor(max_workers=3) as pool:
        parts = [pool.submit(part, options.game, options.keep)
                 for part in (check_renderer_line, check_content, check_look, check_language, check_sections,
                              check_phone, check_focus)]
    return [part.exception() for part in parts if part.exception()]


def pack_parts(options):
    """The graphics packs' parts, three at a time."""
    with ThreadPoolExecutor(max_workers=3) as pool:
        save = pool.submit(lodestone_save, options.game)
        parts = [pool.submit(check_lists, options.game, options.keep)]
        parts += [pool.submit(check_switch, options.game, options.keep, save.result(), word)
                  for word in RENDERERS]
    return [part.exception() for part in parts if part.exception()]


def main():
    """Run the graphics packs' check, or Settings' own."""
    reader = argparse.ArgumentParser(description=__doc__)
    reader.add_argument("--keep", type=Path, help="a folder for the windows' pictures")
    reader.add_argument("--surface", action="store_true", help="check Settings over every menu")
    reader.add_argument("--rows", action="store_true", help="check what the rows say and do")
    reader.add_argument("--window", choices=[window.name for window in WINDOWS],
                        help="check Settings over every menu in this window alone")
    reader.add_argument("game", help="open-annihilation")
    options = reader.parse_args()
    if options.keep:
        options.keep.mkdir(parents=True, exist_ok=True)
    if options.window:
        window = next(window for window in WINDOWS if window.name == options.window)
        failures = check_surface(options.game, options.keep, window)
    elif options.rows:
        failures = row_parts(options)
    else:
        failures = surface_windows(options) if options.surface else pack_parts(options)
    if failures:
        sys.exit("\n\n".join(str(failure) for failure in failures))


if __name__ == "__main__":
    main()
