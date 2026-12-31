#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The standard hacks that lay buildings and moves, off and on, in Kingdoms.

- row, grid, ring: with a tower armed and the line key held, clicks give a
  queued order for each building laid. Off, the same keys and clicks place one.
- factory: a keep that repeats trains a second builder from one press; one that
  is paused trains none, and goes on when Pause is off.
- snap: a lodestone asked for beside a sacred stone lands on it.
- kickout: a builder leaves the site of a tower.
- drawn: a line drawn with Alt held sends each unit to its own place on it.
- keys: the wheel sets how far apart a row stands, and the key that puts off the
  snap is the one the player's own layout names.
- load: a keep half built, with orders and Repeat on, is saved and loaded. It
  trains the same units as the battle that was never loaded.

`--pictures FOLDER` keeps each scene's last picture there.
"""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import sys
import tempfile

from battle_steps import check, click, key, scrolled, secondary
from check_native_key_layouts import CTRL, LAYOUT, held, letter, put_layout
from check_native_skirmish import fixed_start

PROFILE = """oamod: 1
id: order-hacks
name: Order Hacks
version: "1"
requires: {{base: tak-30bb, catalogue: 1}}
author: {{name: unknown}}
packaging: {{revision: 1, date: 2026-12-31, packager: Open Annihilation}}
hacks: {{{hacks}}}
"""
LINE_DOWN, LINE_UP = ([event] for event in key(120, 27))
ALT_DOWN, ALT_UP = ([event] for event in key(1073742050, 226))
KING = (256, 185)
TOWER, KEEP = (224, 405), (352, 405)
KEEP_SITE = (144, 185)
BUILDER = (352, 405)
LODESTONE, BESIDE_STONE, SCROLL_FRAMES = (160, 405), (185, 215), 60
REPEAT, PAUSE = (22, 374), (64, 374)
# Where the king and the first builder the keep trains stand then.
KING_AT_KEEP, FIRST_BUILDER = (232, 200), (24, 330)
MOVE_BUTTON = (544, 168)
SNAP = {"ui.click-snap": "{mex-default: 4, mex-max: 4}"}
KEEP_TICKS, BUILDER_TICKS = 2400, 1100
KICKOUT_TICKS, WALK_TICKS = 700, 300
# When the keep stands half built, and where a right click lets the king go.
EARLY_TICKS, OPEN_GROUND = 700, (330, 90)
ORDERED = re.compile(r"^Laid (\d+) of (\d+) buildings\.$", re.M)
PLACED = re.compile(r"^ORDER slot \d+ MobileBuild target ", re.M)
TRAINED = re.compile(r"^Construction slot \d+ ARABUILD ", re.M)
TOWER_BEGUN = re.compile(r"^Construction slot \d+ ARAAT ", re.M)
SENT = re.compile(r"^Drew a move for (\d+) units\.$", re.M)


def move(x, y):
    return [{"kind": "pointer_move", "x": x, "y": y}]


def played(command, name, steps, hacks, keep=None, keys=None, **options):
    """Play the steps under a profile with these hacks on, and return the report and picture.

    `keys` gives commands other keys, in a layout of the player's own.
    """
    pictures = []
    with tempfile.TemporaryDirectory(prefix="oa-order-hacks-") as folder:
        extra = []
        if hacks:
            mod = Path(folder) / "mod"
            mod.mkdir()
            on = ", ".join(f"{hack}: {value}" for hack, value in hacks.items())
            (mod / "oamod.yaml").write_text(PROFILE.format(hacks=on), encoding="utf-8")
            extra = ["--mod-dir", str(mod)]
        if keys:
            put_layout(Path(folder) / "Keys", "keys-moved", keys)
            extra += ["--user-folder", folder]
            options["preferences"] = {LAYOUT: "keys-moved"}
        report = check(command, name, steps, None, snapshot=True, pictures=pictures, extra=extra,
                       timeout=600, **options)
    if keep:
        (keep / (name.replace(", ", "-").replace(" ", "-") + ".ppm")).write_bytes(pictures[0])
    return report, pictures[0]


def king():
    return fixed_start() + [click(*KING), None, None]


def armed():
    """The king selected and a tower waiting for its site."""
    return king() + [click(*TOWER), None]


def laid(name, report):
    found = [tuple(map(int, pair)) for pair in ORDERED.findall(report)]
    if len(found) != 1 or found[0][0] < 3:
        sys.exit(f"{name}: a row of buildings was not ordered, but {found}\n{report}")
    print(f"{name}: {found[0][0]} of {found[0][1]} buildings ordered")


def tools(command, keep):
    """A row, a grid and a ring; the picture shows each before the click that gives it."""
    build = {"ui.build-tools": "true", "ui.grid-build": "true"}
    start, end = (70, 90), (420, 130)
    corner = (330, 330)
    scenes = {
        "row": armed() + [LINE_DOWN, move(*start), click(*start), move(*end), None, None],
        "grid": armed() + [LINE_DOWN, ALT_DOWN, move(*start), click(*start), move(*corner), None,
                           None],
        "ring": armed() + [LINE_DOWN, move(*KING), None, None],
    }
    ends = {"row": end, "grid": corner, "ring": KING}
    for name, steps in scenes.items():
        played(command, f"{name}, shown", steps, build, keep)
        report, _ = played(command, f"{name}, given", steps + [click(*ends[name]), None, None], build,
                           keep)
        laid(name, report)
        report, _ = played(command, f"{name}, off", steps + [click(*ends[name]), None], None, keep)
        if ORDERED.search(report):
            sys.exit(f"{name}: a row was laid without the hack\n{report}")


def keep_built():
    """A keep the king built, selected."""
    return king() + [click(*KEEP), None, click(*KEEP_SITE), None] + [None] * KEEP_TICKS + [
        click(*KEEP_SITE), None, None]


def factory(command, keep):
    """One builder asked of a keep: Repeat trains more of them, and Pause none until it is off."""
    repeat = {"orders.factory-repeat": "true"}
    one, more = [click(*BUILDER)] + [None] * BUILDER_TICKS, [None] * BUILDER_TICKS
    trained = {}
    for name, steps, hacks in (
            ("one", one + more, None),
            ("repeated", [click(*REPEAT), None] + one + more, repeat),
            ("paused", [click(*PAUSE), None] + one + more, repeat),
            ("resumed", [click(*PAUSE), None] + one + [click(*PAUSE), None] + more, repeat)):
        report, _ = played(command, "factory, " + name, keep_built() + steps, hacks, keep)
        trained[name] = len(TRAINED.findall(report))
        print(f"factory, {name}: {trained[name]} units finished")
    if not (trained["repeated"] > trained["one"] == trained["resumed"] > trained["paused"]):
        sys.exit(f"factory: the controls did not steer the keep: {trained}")


def beside_stone():
    """The king about to place a lodestone beside a sacred stone."""
    scroll = [key(1073741905, 81)[0]]
    return king() + [scroll] + [None] * SCROLL_FRAMES + [
        [key(1073741905, 81)[1]], click(*LODESTONE), None, move(*BESIDE_STONE), None, None]


def snapped(command, keep):
    """A lodestone asked for beside a sacred stone: it lands on the stone only with the hack."""
    steps = beside_stone()
    for name, hacks, builds in (("off", None, False), ("on", SNAP, True)):
        played(command, f"snap, {name}, shown", steps, hacks, keep)
        report, _ = played(command, f"snap, {name}, given", steps + [click(*BESIDE_STONE), None],
                           hacks, keep)
        if bool(PLACED.search(report)) != builds:
            sys.exit(f"snap, {name}: the lodestone's order is not as expected\n{report}")
        print(f"snap, {name}: {'ordered on the stone' if builds else 'refused beside it'}")


def builder_trained():
    """The keep's first builder has walked out of it."""
    return keep_built() + [click(*BUILDER)] + [None] * BUILDER_TICKS


def kickout(command, keep):
    """The king is asked for a tower where a builder stands: with the hack the builder makes room."""
    asked = builder_trained() + [click(*KING_AT_KEEP), None, click(*TOWER), None,
                                 move(*FIRST_BUILDER), None, None]
    built = [click(*FIRST_BUILDER)] + [None] * KICKOUT_TICKS
    for name, hacks in (("off", None), ("on", {"orders.build-site-kickout": "true"})):
        played(command, f"kickout, {name}, shown", asked, hacks, keep)
        report, _ = played(command, f"kickout, {name}, given", asked + built, hacks, keep)
        begun = bool(TOWER_BEGUN.search(report))
        print(f"kickout, {name}: the tower was {'begun' if begun else 'not begun'}")
        if begun != bool(hacks):
            sys.exit(f"kickout, {name}: not as expected\n{report}")


def drawn(command, keep):
    """The king and a builder spread along a line drawn with Alt held."""
    button = dict(zip(("down", "up"), click(0, 0)[1:]))
    boxed = [move(4, 40), [button["down"]], move(300, 200), move(420, 372), [button["up"]], None]
    line = [click(*MOVE_BUTTON), None, [*move(300, 60), *ALT_DOWN], None, [button["down"]],
            move(330, 100), move(330, 180), move(330, 300), None, None]
    steps = builder_trained() + boxed + line
    formation = {"ui.move-formations": "true"}
    played(command, "drawn, shown", steps, formation, keep)
    ended = steps + [[button["up"]], ALT_UP] + [None] * WALK_TICKS
    report, _ = played(command, "drawn, given", ended, formation, keep)
    if SENT.findall(report) != ["2"]:
        sys.exit(f"drawn: the line did not send the two units\n{report}")
    print("drawn: the line sent 2 units")
    report, _ = played(command, "drawn, off", ended, None, keep)
    if SENT.search(report):
        sys.exit(f"drawn: a line sent units without the hack\n{report}")


def moved_keys(command, keep):
    """The wheel over a row being laid, and the snap put off by a key of the player's choice."""
    build = {"ui.build-tools": "true"}
    start, end = (70, 90), (420, 130)
    row = armed() + [LINE_DOWN, move(*start), click(*start), move(*end), None]
    counts = []
    for name, notches in (("close", ()), ("apart", (1, 1)), ("close again", (1, 1, -1, -1))):
        turned = [step for notch in notches for step in (scrolled(*end, notch), None)]
        report, _ = played(command, f"wheel, {name}", row + turned + [click(*end), None, None], build,
                           keep)
        counts.append(tuple(map(int, ORDERED.findall(report)[0])))
    print(f"wheel: {', '.join(f'{ordered} of {laid}' for ordered, laid in counts)} buildings")
    if not counts[0][1] == counts[2][1] > counts[1][1] > 1:
        sys.exit("wheel: it did not set the buildings apart and back")

    j_down, j_up = ([event] for event in letter("j"))
    for name, keys, (down, up), builds in (
            ("Alt", None, (ALT_DOWN, ALT_UP), False),
            ("Alt, when J has its place", {"build.snap-override": "J"}, (ALT_DOWN, ALT_UP), True),
            ("J, in Alt's place", {"build.snap-override": "J"}, (j_down, j_up), False)):
        steps = beside_stone() + [down, move(*BESIDE_STONE), click(*BESIDE_STONE), None, up, None]
        report, _ = played(command, f"held, {name}", steps, SNAP, keep, keys)
        if bool(PLACED.search(report)) != builds:
            sys.exit(f"held, {name}: the lodestone's order is not as expected\n{report}")
        print(f"held, {name}: {'the snap stays' if builds else 'the snap is put off'}")


def loaded(command, keep):
    """A half-built keep with a builder ordered and Repeat on, saved, loaded and played on."""
    on = {"orders.factory-prequeue": "true", "orders.factory-repeat": "true",
          "orders.build-site-kickout": "true", "orders.weapons-free-while-busy": "true",
          "orders.ground-guards-aircraft": "true", "orders.con-patrol-guard-options": "true",
          "orders.patrol-reclaim-thresholds": "{mana-percent: 100}"}
    asked = king() + [click(*KEEP), None, click(*KEEP_SITE), None] + [None] * EARLY_TICKS + [
        secondary(*OPEN_GROUND), None, click(*KEEP_SITE), None, click(*REPEAT), None,
        click(*BUILDER), None]
    save = [held(letter("s"), CTRL), letter("f"), key(13, 40), None]
    load = [held(letter("l"), CTRL), key(13, 40)] + [None] * 4
    after = [None] * (KEEP_TICKS + 3 * BUILDER_TICKS)
    units = {}
    for name, steps, facts in (
            ("never loaded", asked + save + after, ("Saved battle to ",)),
            ("loaded", asked + save + load + after, ("Saved battle to ", "Restored chapter at tick "))):
        report, _ = played(command, f"load, {name}", steps, on, keep, ordered=facts)
        units[name] = len(TRAINED.findall(report))
        print(f"load, {name}: {units[name]} units trained")
    if units["loaded"] != units["never loaded"] or units["loaded"] < 2:
        sys.exit(f"load: the keep does not go on as it did\n{report}")


def main():
    arguments = sys.argv[1:]
    keep = None
    if "--pictures" in arguments:
        at = arguments.index("--pictures")
        keep = Path(arguments[at + 1])
        del arguments[at:at + 2]
    name, *command = arguments
    scenes = {"tools": tools, "factory": factory, "snap": snapped, "kickout": kickout,
              "drawn": drawn, "keys": moved_keys, "load": loaded}
    if name not in scenes:
        sys.exit(f"usage: check_native_order_hacks.py {'|'.join(scenes)} [--pictures FOLDER] GAME...")
    scenes[name](command, keep)


if __name__ == "__main__":
    main()
