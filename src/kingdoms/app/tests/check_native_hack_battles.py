#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Standard hacks and limits that change what a unit does with its orders, in made-up battles.

Each battle is played without the hack and with it, by the same presses.

- guard (orders.ground-guards-aircraft): a swordsman is told to guard a flying
  builder, which then leaves. Off he takes no order; on he walks after it.
- patrol (orders.con-patrol-guard-options, orders.patrol-reclaim-thresholds): a
  builder patrols beside a damaged cage and a rock while the king spends mana.
  Off it repairs the cage. Told to look for features alone, or to save mana, it
  does not. Saving mana and free to clear, it clears the rock.
- fire (orders.weapons-free-while-busy): the king builds a tower in sight of an
  enemy cage. Off the cage takes no hit until the tower stands; on he fires at
  it, and the tower rises as fast.
- early (orders.factory-prequeue): a keep half built is clicked and asked for two
  swordsmen and a rally point. Off the click passes it over; on it trains both
  once it is finished, and sends them there.
- menu (limits.build-list-entries): a keep whose menu holds an archer and a
  swordsman is asked for one of each. Told to keep one entry, its menu has no
  second button, and it has one order.
"""

from concurrent.futures import ThreadPoolExecutor
import re
import sys

from battle_steps import click
from check_native_command_orders import CASTLES, FAR_ZOMBIE, REST, letter
from staged_battle import MISSION, play_staged

PROFILE = """oamod: 1
id: hack-battles
name: Hack Battles
version: "1"
requires: {{base: tak-30bb, catalogue: 1}}
author: {{name: unknown}}
packaging: {{revision: 1, date: 2026-12-31, packager: Open Annihilation}}
hacks: {{{hacks}}}
limits: {{{limits}}}
"""
CIRCLE = ("maps/inner circle.tnt", (28, 164), "aramon", "aramon", "taros")
CIRCLE_ZOMBIE = ("TARZOM", 160, 30, 2, 0)
# Half of each map's ground height under its battle, by which the ground is drawn higher.
LIFT = {CASTLES: 100, CIRCLE: 31}
CELL = 16 << 16
OPTIONS = "orders.con-patrol-guard-options"
SAVING = "orders.patrol-reclaim-thresholds: {mana-percent: 100}"
CLEAR_ALONE = (f"{OPTIONS}: {{patrol-hold-position: reclaim-only, patrol-maneuver: reclaim-only, "
               "patrol-roam: reclaim-only}")
CAGE_HEALTH = 4608
TOWER_HEALTH = 4700


def at(where, x, z):
    """Where a map cell is drawn. The battle opens on its first starting place."""
    start_x, start_z = where[1]
    return round((x - start_x) * 16) + 256, round((z - start_z) * 16) + 216 - LIFT[where]


def battle(program, where, units, ticks, presses, hacks="", moves=(), builds=(), limits=""):
    """Plays one battle and returns its report."""
    terrain, start, kingdom, side, foe = where
    files = {}
    if hacks or limits:
        files["oamod.yaml"] = PROFILE.format(hacks=hacks, limits=limits).encode("ascii")
    if builds:
        names = sorted({unit[0] for unit in units} | set(builds))
        files[f"missions/{MISSION}.tdf"] = "".join(
            f"[{name}]\r\n{{\r\n}}\r\n" for name in names).encode("ascii")
    script = {"play_past_end": True, "moves": list(moves),
              "battle": [{"tick": tick + 1, "events": [*events, REST]} for tick, events in presses]}
    reports = []
    play_staged(*program, terrain, units, start, kingdom, side, foe, ticks, script, files=files,
                reports=reports)
    return reports[0]


def final(report, name):
    """A type's units at the end: their cells, health and orders."""
    found = re.findall(rf"^FINAL slot \d+ {name} \S+ XYZ (-?\d+),-?\d+,(-?\d+) facing \d+ "
                       r"health (\d+) seat 0(?: orders (\S+))?", report, re.M | re.I)
    return [(int(x) / CELL, int(z) / CELL, int(health), orders) for x, z, health, orders in found]


def enemy_health(report, name):
    found = re.search(rf"^FINAL slot \d+ {name} .* health (\d+) seat 1", report, re.M)
    return int(found[1]) if found else 0


def require(scene, facts, reports):
    """Ends the check when a fact does not hold, with the battles' reports."""
    wrong = [fact for fact, holds in facts.items() if not holds]
    if wrong:
        sys.exit(f"{scene}: not so: {'; '.join(wrong)}\n" + "\n".join(reports))
    return f"{scene}: {'; '.join(facts)}"


def guard(program):
    units = (("ARASWORD", 28, 228, 1, 180), ("ARAFLY", 32, 228, 1, 180), FAR_ZOMBIE)
    presses = [(40, click(*at(CASTLES, 28, 228))),
               (80, letter("g") + click(*at(CASTLES, 32, 228)))]
    leaves = [dict(tick=150, slot=98, x=44, z=238)]
    off, on = (battle(program, CASTLES, units, 900, presses, hacks, leaves)
               for hacks in ("", "orders.ground-guards-aircraft: true"))
    follow = "ORDER slot 162 Follow_Ground"
    (stayed_x, _z, _health, _orders), = final(off, "ARASWORD")
    (walked_x, _z, _health, orders), = final(on, "ARASWORD")
    return require("guard", {
        "off he takes no order and stays": follow not in off and stayed_x == 28,
        "on he follows the flyer away": follow in on and walked_x > 34 and orders == "Follow_Ground",
    }, [off, on])


def patrol(program):
    units = (("ARABUILD", 30, 172, 1, 180), ("TARCAGE", 35, 170, 1, 180, 40),
             ("ARAKING", 22, 166, 1, 180), CIRCLE_ZOMBIE)
    presses = [(40, click(*at(CIRCLE, 30, 172))),
               (200, letter("p") + click(*at(CIRCLE, 33, 174))),
               # The rock takes an order to clear it only while it is there.
               (1100, letter("c") + click(*at(CIRCLE, 30, 179.4)))]
    spends = [dict(tick=10, slot=186, x=26, z=164, build="ARAAT")]
    # On its own the cage heals by some hundred points.
    reports = {name: battle(program, CIRCLE, units, 1200, presses, hacks, spends, ("ARAAT",))
               for name, hacks in (("off", ""), ("clear alone", CLEAR_ALONE), ("saving", SAVING),
                                   ("saving and clearing", f"{SAVING}, {OPTIONS}: true"))}
    repaired = {name: final(report, "TARCAGE")[0][2] > CAGE_HEALTH * 0.9
                for name, report in reports.items()}
    cleared = {name: "ORDER slot 162 Reclaim" not in report for name, report in reports.items()}
    return require("patrol", {
        "off it repairs and clears nothing": repaired["off"] and not cleared["off"],
        "clearing alone it does not repair": not repaired["clear alone"],
        "saving mana it does not repair": not repaired["saving"] and not cleared["saving"],
        "saving mana and free to clear it clears the rock":
            cleared["saving and clearing"] and not repaired["saving and clearing"],
    }, reports.values())


def fire(program):
    units = (("ARAKING", 22, 166, 1, 180), ("TARCAGE", 14, 168, 2, 0), CIRCLE_ZOMBIE)
    builds = [dict(tick=10, slot=162, x=26, z=164, build="ARAAT")]
    off, on = (battle(program, CIRCLE, units, 300, (), hacks, builds, ("ARAAT",))
               for hacks in ("", "orders.weapons-free-while-busy: true"))
    towers = [final(report, "ARAAT")[0][2] for report in (off, on)]
    return require("fire", {
        "off the cage is whole": enemy_health(off, "TARCAGE") == CAGE_HEALTH,
        "on the king hits it": enemy_health(on, "TARCAGE") < CAGE_HEALTH / 2,
        "the tower rises as fast": towers[0] == towers[1] < TOWER_HEALTH,
    }, [off, on])


def early(program):
    units = (("ARAKING", 22, 238, 1, 180), FAR_ZOMBIE)
    swordsman = click(32, 405)
    presses = [(400, click(*at(CASTLES, 17, 241))), (420, swordsman), (430, swordsman),
               (440, letter("m") + click(*at(CASTLES, 30, 240)))]
    builds = [dict(tick=10, slot=162, x=16, z=240, build="ARAKEEP")]
    off, on = (battle(program, CASTLES, units, 5000, presses, hacks, builds, ("ARAKEEP", "ARASWORD"))
               for hacks in ("", "orders.factory-prequeue: true"))
    trained = final(on, "ARASWORD")
    return require("early", {
        "off the keep is passed over":
            "Selected local units: 1." not in off and not final(off, "ARASWORD"),
        "on it trains both": len(trained) == 2,
        "and sends them to the rally point":
            all(abs(x - 30) < 6 and abs(z - 240) < 6 for x, z, _health, _orders in trained),
    }, [off, on])


def menu(program):
    units = (("ARAKING", 22, 238, 1, 180), ("ARAKEEP", 16, 240, 1, 0), FAR_ZOMBIE)
    presses = [(20, click(*at(CASTLES, 17, 241))), (40, click(32, 405)), (60, click(96, 405))]
    whole, short = (
        battle(program, CASTLES, units, 100, presses, builds=("ARAARCH", "ARASWORD"), limits=limits)
        for limits in ("", "build-list-entries: 1"))
    (_x, _z, _health, both), = final(whole, "ARAKEEP")
    (_x, _z, _health, one), = final(short, "ARAKEEP")
    return require("menu", {
        "off both buttons give the keep an order": both == "BuildingBuild,BuildingBuild",
        "with one entry the first alone does": one == "BuildingBuild",
    }, [whole, short])


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_hack_battles.py OA-TOOL GAME")
    program = sys.argv[1:]
    scenes = (guard, patrol, fire, early, menu)
    with ThreadPoolExecutor(len(scenes)) as pool:
        for said in pool.map(lambda scene: scene(program), scenes):
            print(said)


if __name__ == "__main__":
    main()
