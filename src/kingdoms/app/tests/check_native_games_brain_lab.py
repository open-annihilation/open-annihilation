#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Write a brain in the two games' Brain Lab, on SDL's dummy display.

Opens a brain from the Library, starts a match, pauses, steps and runs to a
tick, inspects the unit the brain rings, types a change in the editor, saves
and reloads it in the running match and sees the drawing change, then plays
the match again to an earlier tick. With --pictures the frames go to a folder.
"""

import argparse
from pathlib import Path
import sys
import tempfile
import time

from check_native_fark import DOWN, SCALE, Failure, expect, hits, listed, pictured
from check_native_library import BRAIN as MANIFEST
from check_native_library_actions import player_session
from native_registry import disabled_registries
from resolution_proofs import write_png

BRAIN = "ring"
PANELS = "oa.brain-lab-panels."
SETUP = "oa.brain-lab."
BATTLE_STARTS = 240 * SCALE
STOP, LATER, BACK = 60, 120, 75

# The ring's colour is the first line, so one line typed under it changes
# what the brain draws. `turns` shows that a reload keeps the brain's state.
SCRIPT = """local colour = 0xff00ff

local hooks = {}
local turns = 0

function hooks.start(game, me, saved)
    if saved then
        turns = saved.turns
    end
    print("ring starts after " .. turns .. " turns")
end

function hooks.onTick(tick)
    turns = turns + 1
    local unit = me:units()[1]
    if unit then
        for radius = 40, 48 do
            brain.debug.circle({ x = unit.x, z = unit.z }, radius, colour)
        end
        brain.debug.mark(unit, "ring", colour)
    end
end

function hooks.save()
    return { turns = turns }
end

return hooks
"""
TYPED = "colour = 0x00ffff "


def magenta(red, green, blue):
    return red > 180 and green < 90 and blue > 180


def cyan(red, green, blue):
    return red < 90 and green > 180 and blue > 180


def click_at(client, point, what):
    """Click at a window pixel."""
    hits.send(client, [hits.at_window("pointer_move", point),
                       hits.at_window("button_down", point, button="left", clicks=1),
                       hits.at_window("button_up", point, button="left", clicks=1)], what)


class Lab:
    """Brain Lab as a person uses it: its buttons, its clock and its picture."""

    def __init__(self, player, name, pictures):
        self.player = player
        self.client = player.client
        self.name = name
        self.pictures = pictures

    def tick(self):
        return self.client.ask("screen")["tick"]

    def press(self, control):
        hits.click_named(self.client, PANELS + control)

    def reach(self, tick, seconds=60):
        """Wait until the match has stopped at a tick."""
        deadline = time.monotonic() + seconds * SCALE
        while (now := self.tick()) != tick:
            if time.monotonic() > deadline:
                raise Failure(f"the match is at tick {now}, not {tick}")
            time.sleep(0.05)
        time.sleep(0.3)
        expect("paused at tick", self.tick(), tick)

    def run_to(self, tick):
        self.press("run-to")
        self.client.ask("input", events=[{"kind": "text", "text": str(tick)}])
        self.press("run")
        self.reach(tick)

    def said(self, words, seconds=30):
        """Wait for a line on standard error and return it."""
        deadline = time.monotonic() + seconds * SCALE
        while True:
            self.player.game.take_output()
            for line in reversed(self.player.game.lines):
                if words in line:
                    return line
            if time.monotonic() > deadline:
                raise Failure(f"nothing said {words!r}")
            time.sleep(0.05)

    def picture(self, word):
        """The window's frame, kept in the folder asked for."""
        image, pixels = pictured(self.client)
        if self.pictures:
            write_png(self.pictures / f"{self.name}-{word}.png", image["width"], image["height"], pixels)
        return image, pixels

    def drawn(self, word, is_colour):
        """The pixels of a colour over the battlefield, as places in the window."""
        image, pixels = self.picture(word)
        width, height = image["width"], image["height"]
        controls = listed(self.client)
        top = max(control["window_rect"][1] + control["window_rect"][3]
                  for name, control in controls.items() if name.startswith(PANELS + "seat."))
        foot = controls[PANELS + "pause"]["window_rect"][1]
        left, high, across, _ = image["window_rect"]
        scale = width / across
        found = []
        for y in range(int((top - high) * scale), min(height, int((foot - high) * scale))):
            row = y * width * 3
            found += [(left + x / scale, high + y / scale) for x in range(width)
                      if is_colour(*pixels[row + x * 3:row + x * 3 + 3])]
        return found


def open_from_library(player):
    """Library, Brains, the brain, Open in Brain Lab."""
    client = player.client
    for control in ("oa.button", "oa.library.tab.brains", "oa.library.row." + BRAIN,
                    "oa.library.action.open-in-brain-lab"):
        hits.click_named(client, control)
    hits.wait_for(client, "the setup did not open", lambda rows: hits.named(rows, SETUP + "start"))


def edit(lab):
    """Type a line in the editor and save it."""
    client = lab.client
    lab.press("editor")
    controls = hits.wait_for(client, "the editor did not open",
                             lambda rows: hits.named(rows, PANELS + "editor.text"))
    x, y, width, _ = hits.named(controls, PANELS + "editor.text")["window_rect"]
    click_at(client, (x + width // 2, y + 6), "the click in the lines")
    lab.player.key(DOWN)
    client.ask("input", events=[{"kind": "text", "text": TYPED}])
    lab.picture("editor")
    lab.press("editor.save")


def walk(player, name, user, pictures):
    client = player.client
    lab = Lab(player, name, pictures)
    open_from_library(player)
    lab.picture("setup")
    hits.click_named(client, SETUP + "start")
    lab.said("brain lab: started", BATTLE_STARTS)
    hits.wait_for(client, "the panels did not open", lambda rows: hits.named(rows, PANELS + "pause"))

    lab.run_to(STOP)
    lab.press("step")
    lab.reach(STOP + 1)
    lab.press("seat.1")
    lab.picture("panels")
    # A start position low on the map would lie under the lower panels.
    lab.press("console.collapse")
    lab.press("timeline.collapse")
    time.sleep(0.5)
    ring = lab.drawn("running", magenta)
    if len(ring) < 200:
        raise Failure(f"{len(ring)} pixels of the brain's ring show")

    # The ring stands round the unit, so its middle is on it.
    middle = tuple(round(sum(place[axis] for place in ring) / len(ring)) for axis in (0, 1))
    expect("no unit inspected", PANELS + "inspector" in listed(client), False)
    click_at(client, middle, "the click on the unit")
    hits.wait_for(client, "the unit was not inspected",
                  lambda rows: hits.named(rows, PANELS + "inspector"))
    lab.picture("inspector")
    lab.press("inspector.close")

    edit(lab)
    copy = user / "Brains" / "Workbench" / BRAIN / "brain.lua"
    expect("the copy is saved", copy.read_text(encoding="utf-8").splitlines()[1].rstrip(),
           TYPED.rstrip())
    expect("the installed brain is kept",
           (user / "Brains" / BRAIN / "brain.lua").read_text(encoding="utf-8"), SCRIPT)
    lab.press("editor.close")
    hits.wait_for(client, "nothing to reload",
                  lambda rows: (hits.named(rows, PANELS + "reload") or {}).get("enabled"))
    lab.press("reload")
    lab.run_to(LATER)
    line = lab.said(f"brain lab: reload seat 1 at tick {STOP + 1}: {BRAIN}")
    expect("the brain's state was kept", "save stored" in line and "not seated" not in line, True)
    changed = lab.drawn("reloaded", cyan)
    if len(changed) < 200 or len(lab.drawn("reloaded", magenta)) > len(ring) // 10:
        raise Failure(f"the ring did not change: {len(changed)} pixels of the new colour")

    lab.run_to(BACK)
    lab.said(f"brain lab: replay to tick {BACK}")
    if len(lab.drawn("replayed", cyan)) < 200:
        raise Failure("the replay did not play the reload again")
    print(f"{name}: opened from the Library, paused, stepped, inspected, edited, reloaded and replayed")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("native", type=Path)
    parser.add_argument("--game", choices=("kingdoms", "totala"))
    parser.add_argument("--pictures", type=Path)
    args = parser.parse_args()
    if args.pictures:
        args.pictures.mkdir(parents=True, exist_ok=True)
    for name in (args.game,) if args.game else ("kingdoms", "totala"):
        with tempfile.TemporaryDirectory() as folder:
            user = Path(folder) / "user"
            brain = user / "Brains" / BRAIN
            brain.mkdir(parents=True)
            (brain / "oabrain.yaml").write_text(MANIFEST.format(id=BRAIN, games='"*"'), encoding="utf-8")
            (brain / "brain.lua").write_text(SCRIPT, encoding="utf-8")
            disabled_registries(user / "Registries.yaml")
            with player_session(args.native, Path(folder), user, "1920x1080", name) as player:
                try:
                    walk(player, name, user, args.pictures)
                except (Failure, OSError) as error:
                    player.game.take_output()
                    raise Failure(f"{name}: {error}\n" + "\n".join(player.game.lines[-15:])) from error


if __name__ == "__main__":
    try:
        main()
    except Failure as error:
        sys.exit(f"brain lab walk-through: {error}")
