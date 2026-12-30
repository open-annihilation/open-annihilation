#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that a mod's geothermal upgrade is gone once its plant has taken it in.

A mod may give each side's geothermal plant an upgrade the plant builds on its
pad. Once the build stops, the plant's script finds the finished upgrade,
carries it on the pad (attach-unit), turns into its upgraded form, armoured
and switched on, and sets the upgrade down again (drop-unit). The upgrade's
type has SelfDestructFG for its default mission, with a countdown of one, so
the upgrade destroys itself once it stands free, as in 3.1c, which gives a
unit whose orders run out its type's default mission. It must never stay
beside its plant, where it could be selected and given orders, and outlive
the plant.

A headless skirmish is staged with one plant of each side beside the local
commander, each building its upgrade, and the player's metal and energy
topped up every two seconds (ATM). Each upgrade must be finished, carried on
its plant, set down, take SelfDestructFG and be gone within five seconds of
being set down, and each plant must stand on, armoured and switched on.

--mod-dir names the mod's folder, the one that holds its oamod.yaml. Without
it, or when the folder or the plant and upgrade types are missing, the check
is skipped.
"""
from pathlib import Path
import re
import tempfile

from native_battle import play_stage
import native_check
from native_check import fail


SKIPPED = 77
SEED = 4242
# An upgrade takes some 4,400 ticks to build at its plant.
TICKS = 4800
# Ticks between two ATM cheats.
TOP_UP_TICKS = 60
# The most ticks an upgrade may stand free: BeCarried's wake, one countdown
# step and the last step's jitter, with room to spare.
GONE_TICKS = 150
# Each plant, the upgrade it builds, and where it stands from the commander
# in map pixels.
PLANTS = (("ARMGEO", "ARMGEOUP", (0, 200)), ("CORGEO", "CORGEOUP", (200, 200)))
# Unit order kinds the trace reports (Unit order table indices).
BE_CARRIED = 11
SELF_DESTRUCT_FG = 39
# Unit.state_flags bits: the plant is switched on and armoured.
ACTIVE = 0x01
ARMORED = 0x02
UNIT_LINE = re.compile(r"^stage: unit (\d+) (\S+) of player \d+ at (-?\d+),(-?\d+)$", re.M)
TRACE = re.compile(r"^tick=(\d+) slot=(\d+) type=(\d+) .*? state=0x([0-9a-f]+) .*? "
                   r"build=0x([0-9a-f]+) .*? parent=(\d+) .*? order_kind=(\d+) ", re.M)


def run(arguments, workdir, name, stage, ticks):
    result, units = play_stage(arguments.native, arguments.game_dir, workdir, name, stage, ticks,
                               "--seed", SEED, mod_dir=arguments.mod_dir, status=None)
    if result.returncode != 0:
        for plant, upgrade, _ in PLANTS:
            for missing in (plant, upgrade):
                if f"the game has no type {missing}" in result.stderr:
                    print(f"skipped: the mod has no {missing}")
                    raise SystemExit(SKIPPED)
        fail(result, f"the {name} run exited with {result.returncode}")
    return result, units


def stage_text():
    lines = ["# Geothermal plants beside the commander build their upgrades, the",
             "# player's resources topped up so that the builds never wait."]
    lines += [f"at {tick} console +atm" for tick in range(1, TICKS, TOP_UP_TICKS)]
    for index, (plant, upgrade, (dx, dz)) in enumerate(PLANTS):
        lines += [f"group plant{index}", f"unit 0 {plant} {dx} {dz}", f"queue {upgrade} 1"]
    return "\n".join(lines + ["group", ""])


def history(units_file):
    """Each slot's rows (tick, type, state, build, parent, order kind), tick by tick."""
    rows = {}
    with open(units_file, encoding="utf-8", errors="replace") as lines:
        for line in lines:
            match = TRACE.match(line)
            if not match:
                continue
            tick, slot, kind = (int(value) for value in match.groups()[:3])
            rows.setdefault(slot, []).append(
                (tick, kind, int(match.group(4), 16), int(match.group(5), 16),
                 int(match.group(6)), int(match.group(7))))
    return rows


def upgrade_story(rows, plant, last_tick):
    """What became of the upgrade a plant built, or why it went wrong.

    The upgrade is the unit that first appears carried on the plant, as its
    unfinished frame is, and keeps its type in the rows that follow.
    """
    frames = [slot for slot, slot_rows in rows.items()
              if slot != plant and slot_rows[0][4] == plant]
    if len(frames) != 1:
        return None, f"{len(frames)} frames appeared on the plant"
    slot_rows = rows[frames[0]]
    kind = slot_rows[0][1]
    own = []
    for row in slot_rows:
        if row[1] != kind:
            break
        own.append(row)
    finished = next((row[0] for row in own if row[3] == 0), None)
    if finished is None:
        return None, "the upgrade was never finished"
    carried, carried_kind = next(((row[0], row[5]) for row in own
                                  if row[0] > finished and row[4] == plant), (None, None))
    if carried is None:
        return None, f"the plant never carried the upgrade it finished on tick {finished}"
    if carried_kind != BE_CARRIED:
        return None, f"the upgrade carried on tick {carried} had order kind {carried_kind}"
    set_down = next((row[0] for row in own if row[0] > carried and row[4] == 0), None)
    if set_down is None:
        return None, f"the plant carried the upgrade from tick {carried} and never set it down"
    destructing = next((row[0] for row in own if row[0] >= set_down
                        and row[5] == SELF_DESTRUCT_FG), None)
    gone = own[-1][0] + 1 if own[-1][0] < last_tick else None
    if gone is None or gone - set_down > GONE_TICKS:
        stood = (last_tick if gone is None else gone) - set_down
        orders = sorted({row[5] for row in own if row[0] >= set_down})
        return None, (f"the upgrade stood {stood} ticks beside its plant after being set down "
                      f"on tick {set_down}, with order kinds {orders}")
    if destructing is None:
        return None, f"the upgrade was gone on tick {gone} without taking SelfDestructFG"
    return (frames[0], finished, carried, set_down, destructing, gone), None


def main():
    arguments = native_check.arguments(
        __doc__,
        mod_dir={"default": "", "help": "the mod's folder, holding its oamod.yaml"})
    if not arguments.mod_dir or not (Path(arguments.mod_dir) / "oamod.yaml").is_file():
        print(f"skipped: no mod folder at '{arguments.mod_dir}'")
        raise SystemExit(SKIPPED)
    arguments.mod_dir = Path(arguments.mod_dir).absolute()
    with tempfile.TemporaryDirectory(prefix="plant-upgrade-", dir=arguments.scratch_root) as scratch:
        workdir = Path(scratch).resolve()
        result, units = run(arguments, workdir, "plant-upgrade", stage_text(), TICKS)
        placed = [(int(slot), name) for slot, name, _, _ in UNIT_LINE.findall(result.stdout)]
        if [name for _, name in placed] != [plant for plant, _, _ in PLANTS]:
            fail(result, f"the stage placed {placed}, not the plants {PLANTS}")
        rows = history(units)
        last_tick = max(row[0] for slot_rows in rows.values() for row in slot_rows)
        problems = []
        for (plant, (name, upgrade, _)) in zip((slot for slot, _ in placed), PLANTS):
            story, problem = upgrade_story(rows, plant, last_tick)
            if problem:
                problems.append(f"{name} (unit {plant}) and its {upgrade}: {problem}")
                continue
            slot, finished, carried, set_down, destructing, gone = story
            plant_rows = rows.get(plant, [])
            if not plant_rows or plant_rows[-1][0] != last_tick:
                problems.append(f"{name} (unit {plant}) did not stand to the end")
                continue
            state = plant_rows[-1][2]
            if state & (ACTIVE | ARMORED) != ACTIVE | ARMORED:
                problems.append(f"{name} (unit {plant}) ended with state 0x{state:x}, not "
                                "armoured and switched on")
                continue
            print(f"{upgrade} (unit {slot}) finished on tick {finished}, carried on {name} on "
                  f"tick {carried}, set down on tick {set_down}, took SelfDestructFG on tick "
                  f"{destructing} and was gone on tick {gone}")
        if problems:
            fail(result, "\n".join(problems))
    print("plant-upgrade passed")


if __name__ == "__main__":
    native_check.run(main, "plant upgrade")
