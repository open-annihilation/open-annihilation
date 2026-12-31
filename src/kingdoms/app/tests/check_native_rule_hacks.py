#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The standard hacks that change the rules of a Kingdoms battle.

- baseline: a mod turns every such hack on at its baseline preset. The battle is
  the unmodified game's, tick for tick, by the digest its own check expects.
- network: a mod turns every one on at its defaults. Two games of one match, each
  with a computer player, end with the same units of all four players.
- base: the host offers a prebuilt base in a battle and both players take theirs.
  Both games end with the same buildings of both.
- orders: a mod turns on the hacks that change what a unit does with its orders.
  Each player asks a half-built keep for a builder and sets it to repeat. The host
  then has a tower built where trained units stand, and the guest's units patrol.
  Both games end with the same units of both.
"""

from pathlib import Path
import re
import runpy
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[3] / "tools"))
import kingdoms_lan
from battle_steps import click, key, secondary, typed
from check_native_command_orders import drag, letter
from check_native_skirmish import installed_key_bytes

ENTER = (13, 40)
PROFILE = """oamod: 1
id: rule-hacks
name: Rule Hacks
version: "1"
requires: {base: tak-30bb, catalogue: 1}
author: {name: unknown}
packaging: {revision: 1, date: 2026-12-31, packager: Open Annihilation}
hacks:
"""
# The hacks with a baseline preset, then those that are only on or off.
WITH_BASELINE = (
    "repair.rate", "repair.speed", "repair.healtime-self-heal", "veterancy.model",
    "ai.attack-wave-size", "ai.patrol-group-size", "ai.income-multipliers", "ai.builder-withhold-threshold",
    "console.atm-amount", "weapons.projectile-pool", "air.off-map-targets", "weapons.stacked-aircraft-damage",
)  # fmt: skip
SWITCHES = (
    "repair.heal-per-second", "ai.commander-keeps-orders-when-damaged", "sharing.give-commands",
    "economy.stats-exclude-shared-income", "sharing.structure-gift-rate-limit",
    "air.guard-respects-hold-position", "units.airborne-wrecks-fall", "weapons.retarget-out-of-range",
)  # fmt: skip
ORDERS = (
    "orders.factory-prequeue: true", "orders.factory-repeat: true", "orders.build-site-kickout: true",
    "orders.weapons-free-while-busy: true", "orders.ground-guards-aircraft: true",
    "orders.con-patrol-guard-options: true", "orders.patrol-reclaim-thresholds: {mana-percent: 100}",
)  # fmt: skip
# What each player clicks after a tick, with the king in the middle of the field.
KING, KEEP, KEEP_SITE, OPEN_GROUND = (256, 185), (352, 405), (144, 185), (330, 90)
BUILDER, KING_AT_KEEP, TOWER, TRAINED = (352, 405), (232, 200), (224, 405), (24, 330)
# A counted match draws no Repeat box to click, so the player's key table gives E to Repeat.
REPEAT_KEY = rb"(LOWER_E\s*=)\s*;", rb"\1 UnitCommand FactoryRepeat;"
GUEST_SITE = (400, 185)
ORDER_TICKS = 5000
TICKS = 2400
# A unit's slot, name, place and health. Each machine turns a new building its own way.
UNIT = re.compile(r"^FINAL slot (\d+ \S+) \S+ (XYZ \S+) facing \d+ (health \d+)$", re.M)


def mod(folder, lines):
    """Write a mod whose profile holds these hacks and return the option that plays it."""
    folder.mkdir()
    (folder / "oamod.yaml").write_text(PROFILE + "".join(f"  {line}\n" for line in lines), encoding="utf-8")
    return ["--mod-dir", str(folder)]


def run(script, *arguments):
    """Run a neighbouring check as its own program would run."""
    sys.argv = [script, *arguments]
    runpy.run_path(str(HERE / script), run_name="__main__")


def say(tick, line):
    """The keys that say a line in a battle from this tick on."""
    return [dict(tick=tick + at, events=events)
            for at, events in ((0, key(*ENTER)), (2, typed(line)), (4, key(*ENTER)))]


def keep(site):
    """A keep asked for, and early orders for it once it is half built."""
    return ((60, click(*KING)), (64, click(*KEEP)), (68, click(*site)),
            (760, secondary(*OPEN_GROUND)), (764, click(*site)), (768, letter("e")), (772, click(*BUILDER)))


PRESSES = (
    (*keep(KEEP_SITE), (4000, secondary(*OPEN_GROUND)), (4004, click(*KING_AT_KEEP)), (4008, click(*TOWER)),
     (4012, click(*TRAINED))),
    (*keep(GUEST_SITE), (4000, drag(2, 2, 508, 378)), (4004, letter("p") + click(*OPEN_GROUND))),
)


def base(command, scratch):
    """Both players of a battle have their base built."""
    chosen = mod(scratch / "mod", ["setup.recorder-prebuilt-base: true"])
    texts, _logs = kingdoms_lan.play(
        [*command, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check", *chosen], scratch,
        lambda folder, _name: ["--user-folder", str(folder / "user"), "--seed", "7", "--match-ticks", "300"],
        battle=(say(80, ".base") + say(110, ".dobase"), say(130, ".dobase")))
    host, guest = (sorted(UNIT.findall(text)) for text in texts)
    for text in texts:
        if len(re.findall(r"^Base of [1-5] buildings for seat \d", text, re.M)) != 1:
            sys.exit(f"a player had no base\n{texts[0]}\n{texts[1]}")
    if host != guest or len(host) < 4:
        sys.exit(f"the battles disagree\n{host}\n{guest}")
    print(f"prebuilt bases: {len(host)} units, the same on both machines")


def orders(command, scratch):
    """Both players give early, repeated and crowded orders, and end with the same units."""
    chosen = mod(scratch / "mod", ORDERS)
    player = scratch / "player"
    (player / "keys").mkdir(parents=True)
    (player / "keys" / "Keys.tdf").write_bytes(re.sub(*REPEAT_KEY, installed_key_bytes()))
    presses = [[dict(tick=tick, events=events) for tick, events in player] for player in PRESSES]
    texts, _logs = kingdoms_lan.play(
        [*command, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check", *chosen], scratch,
        lambda _folder, _name: ["--user-folder", str(player), "--seed", "7", "--match-ticks", str(ORDER_TICKS)],
        battle=presses)
    names = [sorted(re.findall(r"^FINAL slot (\d+) (\S+) ", text, re.M)) for text in texts]
    seats = [range(1, 151), range(151, 301)]
    counts = [{name: sum(kind == name and int(slot) in seat for slot, kind in names[0])
               for name in ("ARAKEEP", "ARABUILD", "ARAAT")} for seat in seats]
    if (names[0] != names[1] or sum(count["ARAAT"] for count in counts) != 1 or
            any(count["ARAKEEP"] != 1 or count["ARABUILD"] < 2 for count in counts)):
        sys.exit(f"the battles are not as expected: {counts}\n{texts[0]}\n{texts[1]}")
    print(f"orders: {len(names[0])} units, the same on both machines; each player's: {counts}")


def main():
    scene, *command = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix="oa-rule-hacks-") as folder:
        scratch = Path(folder)
        if scene == "baseline":
            chosen = mod(scratch / "mod", [f"{hack}: {{preset: baseline}}" for hack in WITH_BASELINE])
            run("check_native_battle.py", *command, *chosen)
        elif scene == "network":
            chosen = mod(scratch / "mod", [f"{hack}: true" for hack in WITH_BASELINE + SWITCHES])
            run("check_native_lan_computers.py", "--scratch", str(scratch / "match"), "--ticks", str(TICKS),
                "--", *command, *chosen)
        elif scene == "base":
            base(command, scratch)
        elif scene == "orders":
            orders(command, scratch)
        else:
            sys.exit("usage: check_native_rule_hacks.py baseline|network|base|orders GAME...")


if __name__ == "__main__":
    main()
