#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Turn an installed graphics pack off and on in Settings, as a player does.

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
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import sys
import tempfile

from battle_steps import check, click, key
from check_native_campaign import scroll
from check_native_display import GRAPHICS, RENDERER_KEY, RENDERERS, Player
from check_native_overlay import CONTROL, ESCAPE, F1, GEAR, OK, SHORTCUT, SKIRMISH
from check_native_pack_models import (BODY_POINTS, CENTRE, PACK, nearest_block, placed, square,
                                      write_pack)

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
BUILD = [None, click(121, 298), click(564, 137), click(563, 432), None, click(256, 185), None, None,
         click(160, 406), scroll(81, 8), None, click(144, 265)]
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
        shown = self.player.play(what, [*self.battle, *more], *self.arguments)
        if "Restored chapter at tick " not in shown.report or "Paused at tick " not in shown.report:
            shown.fail("the saved battle was not loaded and paused")
        # The battle that was left for the saved one starts at random, and may
        # have had another unit in the lodestone's slot.
        shown.loaded = shown.report.rsplit("Restored chapter at tick ", 1)[-1]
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


def lodestone(shown):
    """What a battle's picture shows over the lodestone and beside it, west of the king who stands by it."""
    x, y = placed(shown.loaded, LODESTONE_SLOT)[:2]
    left, top, right, bottom = WEST
    width = shown.size[0]
    return [shown.pixels[3 * (row * width + x + left):3 * (row * width + x + right)]
            for row in range(y + top, y + bottom)]


def require_model(shown):
    """The picture shows the pack's colours over the lodestone."""
    x, y = placed(shown.loaded, LODESTONE_SLOT)[:2]
    for across, down, block in BODY_POINTS:
        at = 3 * ((y + down) * shown.size[0] + x + across)
        colour = tuple(shown.pixels[at:at + 3])
        if nearest_block(colour) != block:
            shown.fail(f"{colour} over the lodestone is not block {block} of the pack's picture")


def require_original(shown, bare):
    """The lodestone and the ground beside it are what the battle shows with no pack installed."""
    if lodestone(shown) != lodestone(bare):
        shown.fail("the lodestone is not the one drawn with no pack installed")


def check_switch(game, keep, save, word):
    """The switch over a battle with a lodestone, in one renderer: the row, the choice kept and the picture."""
    capable = ("--force-capable",) if word == "full-3d" else ()
    with tempfile.TemporaryDirectory() as folder:
        battle = Battle(game, folder, keep, f"switch in {word}", f'{RENDERER_KEY} "{word}"',
                        capable=capable, save=save)
        bare = battle.view("no pack", None)
        write_pack(battle.user, LODESTONE)
        drawn = battle.view("pack on", None)
        lines = re.findall(r"^Renderer: (\S+) \(", drawn.report, re.M)
        if set(lines) != {word}:
            drawn.fail(f"the battle names {lines}, not {word}")
        require_model(drawn)
        page = battle.play("row")
        if page.values.get(ROW) != "On":
            page.fail(f"the row starts {page.values.get(ROW)}, not On")
        press = page.press(ROW + ".off")
        # A press alone changes the row and stores nothing.
        off = battle.play("off", press)
        if off.values.get(ROW) != "Off" or battle.pack_lines():
            off.fail(f"a press shows {off.values.get(ROW)} and stores {battle.pack_lines()}")
        # OK goes back to the battle's menu and Escape to the battle; the picture is taken two frames later.
        closed = battle.view("off and OK", F1, *battle.settings, press, battle.accept, ESCAPE)
        if closed.screens[-3:] != ["oa_settings", "f2menuskirmish", "battlemenusingle"]:
            closed.fail(f"OK and Escape did not go back to the battle: {closed.screens}")
        if battle.stored(PACK) != "0" or len(battle.pack_lines()) != 1:
            closed.fail(f"OK stored {battle.pack_lines()}")
        require_original(closed, bare)
        # The next start reads the choice, and draws by it.
        again = battle.play("next start")
        if again.values.get(ROW) != "Off":
            again.fail(f"after a restart the row is {again.values.get(ROW)}, not Off")
        require_original(battle.view("next start's battle", None), bare)
        # That battle starts without the pack, and OK brings the model back into it.
        back = battle.view("on and OK", F1, *battle.settings, again.press(ROW + ".on"), battle.accept,
                           ESCAPE)
        if battle.stored(PACK) != "1" or len(battle.pack_lines()) != 1:
            back.fail(f"the pack turned on stored {battle.pack_lines()}")
        require_model(back)
        last = battle.play("on again")
        if last.values.get(ROW) != "On":
            last.fail(f"the pack turned on shows {last.values.get(ROW)}")
        print(f"{page.name}: off stored 0 and drew the game's lodestone, kept by the next start; "
              "on stored 1 and drew the pack's")


def main():
    """Run every part, three at a time."""
    reader = argparse.ArgumentParser(description=__doc__)
    reader.add_argument("--keep", type=Path, help="a folder for the windows' pictures")
    reader.add_argument("game", help="open-annihilation")
    options = reader.parse_args()
    if options.keep:
        options.keep.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(max_workers=3) as pool:
        save = pool.submit(lodestone_save, options.game)
        parts = [pool.submit(check_lists, options.game, options.keep)]
        parts += [pool.submit(check_switch, options.game, options.keep, save.result(), word)
                  for word in RENDERERS]
    failures = [part.exception() for part in parts if part.exception()]
    if failures:
        sys.exit("\n\n".join(str(failure) for failure in failures))


if __name__ == "__main__":
    main()
