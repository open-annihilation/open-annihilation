#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check both live skirmish seats, movement and the battle view on installed maps."""

from math import dist
import os
from pathlib import Path
import re
import sys

from battle_steps import LADDER, UNSMOOTHED, check, click, key


# Names, prefixes and starting units from the installed side definitions.
COMMANDERS = {
    "aramon": ("ARA", "ARAKING"),
    "taros": ("TAR", "TARNECRO"),
    "veruna": ("VER", "VERMAGE"),
    "zhon": ("ZON", "ZONHUNT"),
    "creon": ("CRE", "CRESAGE"),
}
# Terrain dimensions and the first two start markers, in map cells.
TERRACE = ("Abnar's Terrace", "288x224", (37, 190), (215, 38))
MAPS = {
    "land": ("Inner Circle", "192x192", (28, 164), (159, 35)),
    "water": ("Per Mare Per Terras", "352x352", (129, 96), (218, 226)),
    "largest": ("Ulasem Arena", "640x640", (187, 119), (502, 484)),
    "iron-plague": ("Crusader's Keep", "450x392", (240, 81), (208, 306)),
    "package": ("Three Jewels", "640x640", (463, 134), (131, 511)),
}


def commander(report, index, side, start):
    """Find this side alive at the requested marker in the right player's slot range."""
    prefix, name = COMMANDERS[side]
    mode = ("local", "computer")[index]
    x, z = start
    seat = re.search(
        rf"^Seat {index} \({mode}, {prefix}\), slots (\d+)-(\d+): StartPos{index + 1} {x},{z} cells, "
        rf"raw XZ (\d+),(\d+), definition {name} #\d+, max health (\d+)$", report, re.M)
    if not seat:
        sys.exit(f"Missing {mode} {side} start at {start}\n{report}")
    first, last, raw_x, raw_z, health = map(int, seat.groups())
    live = re.search(rf"^LIVE slot (\d+) {name} #\d+ XYZ {raw_x},-?\d+,{raw_z} facing \d+ health {health}$",
                     report, re.M)
    if not live or not first <= int(live[1]) <= last or health <= 0:
        sys.exit(f"Missing live {mode} {name}\n{report}")
    slot = live[1]
    if not re.search(rf"^FINAL slot {slot} {name} .* health [1-9]\d*", report, re.M):
        sys.exit(f"Lost {mode} {name} during opening\n{report}")
    return slot


def main(case, *command):
    """Each side takes the local seat and faces the next side as the computer."""
    installed = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    expansion = any(p.name.lower() == "ipdata.hpi" for p in installed.iterdir())
    if not expansion and case in ("creon", "iron-plague", "largest"):
        print("This opening needs the Iron Plague files.")
        return 77

    player, computer = "aramon", "taros"
    if case in COMMANDERS:
        sides = list(COMMANDERS)
        if not expansion:
            sides.remove("creon")
        player = case
        computer = sides[(sides.index(case) + 1) % len(sides)]
        terrain = TERRACE
    else:
        terrain = MAPS[case]
    name, size, first, second = terrain
    root = "kmap" if case == "package" else "maps"
    if case == "water":
        player, computer = "zhon", "aramon"
    run = [*command, "--terrain", name, "--resolution", "640x480", "--seed", "7", "--check-renderer-ladder"]
    display = {"sides": {"player": player, "computer": computer}}

    def opening(ticks, *options, moves=()):
        facts = ["Tick 300: state "] if ticks == 300 else []
        report = check([*run, "--match-ticks", str(ticks), *options], case, [None], None,
                       f"Terrain: {name}, {size} cells", f"Terrain file: {root}/{name}.tnt,",
                       "Mission load: 100%", "Match phase: 3", f"Ticks run: {ticks} of {ticks}.",
                       "Battle view: 640x480", *LADDER,
                       *facts, display=display, moves=moves, snapshot=True, preferences=UNSMOOTHED)
        local = commander(report, 0, player, first)
        commander(report, 1, computer, second)
        if f"Model slot {local} at " not in report:
            sys.exit(f"Local commander missing from the battlefield\n{report}")
        return local, report

    # Sight first opens on tick one. The installed unit table affects slot allocation.
    if case == "water":
        slot, _ = opening(1)
        display["view_unit"] = int(slot)
        local, report = opening(300, moves=[(1, int(slot), 155, 96)])
    elif case in COMMANDERS:
        opening(1)
        local, report = opening(300, "--give-orders")
    else:
        local, report = opening(300)
    if case in COMMANDERS or case == "water":
        move = "VTOL_Move" if player == "zhon" else "Move_Ground"
        arrival = re.search(rf"^MOVE slot {local} final XYZ (-?\d+),-?\d+,(-?\d+) arrived at tick (\d+)$",
                            report, re.M)
        if f"MOVE slot {local} {move} target XYZ " not in report or not arrival:
            sys.exit(f"{player} did not finish the move\n{report}")
        if case == "water":
            # The destination lies offshore. Positions use 16 world pixels per map cell.
            # The hunter cannot land on water, so after arriving she circles
            # for a place to land and the long run ends away from the cell.
            # The same match stopped on the tick of her arrival has her over it.
            reached = int(arrival[3])
            _, report = opening(reached, moves=[(1, int(slot), 155, 96)])
            arrival = re.search(rf"^MOVE slot {local} final XYZ (-?\d+),-?\d+,(-?\d+) arrived at tick (\d+)$",
                                report, re.M)
            if not arrival or int(arrival[3]) != reached:
                sys.exit(f"The flight did not arrive on the same tick again\n{report}")
            x, z, tick = map(int, arrival.groups())
            cell = 16 << 16
            if tick <= 1 or abs(x - 155 * cell) >= cell or abs(z - 96 * cell) >= cell:
                sys.exit(f"Flight ended short of the offshore target\n{report}")
    if computer == "zhon" and not re.search(r"^FINAL slot \d+ zonlode .* health [1-9]\d*", report, re.M):
        sys.exit(f"The flying builder did not start its lodestone\n{report}")
    if case == "land":
        # A press on the build icon must not send the king to the ground behind it.
        display["steps"] = [{"frame": 2, "events": click(256, 185)},
                            {"frame": 4, "events": key(115, 22)},
                            {"frame": 5, "events": click(352, 405)},
                            {"frame": 7, "events": click(352, 185)[:1]},
                            {"frame": 9, "events": click(352, 185)}]
        report = check([*run, "--match-ticks", "300"], "barracks from the build menu",
                       [None], None, "UnitCommand Stop mode 1", f"Place ARAKEEP from slot {local}",
                       f"ORDER slot {local} MobileBuild", "Ticks run: 300 of 300.",
                       display=display, snapshot=True, preferences=UNSMOOTHED)
        if f"MOVE slot {local} " in report or not re.search(r"^FINAL slot \d+ ARAKEEP ", report, re.M):
            sys.exit(f"The barracks did not start at the chosen site\n{report}")
        display["steps"].extend([
            {"frame": 2400, "events": click(260, 205)[:1] + [
                {"kind": "button_down", "button": "right"}, {"kind": "button_up", "button": "right"}]},
            {"frame": 2402, "events": click(352, 170)},
            {"frame": 2406, "events": key(109, 16)},
            {"frame": 2407, "events": click(150, 287)},
            {"frame": 2450, "events": click(96, 405)},
        ])
        report = check([*run, "--match-ticks", "3850"], "barracks rally point",
                       [None], None, "UnitCommand Move mode 2", "Ticks run: 3850 of 3850.",
                       display=display, snapshot=True, preferences=UNSMOOTHED)
        rally = re.search(r"^ORDER slot (\d+) QMove target XYZ (\d+),-?\d+,(\d+)", report, re.M)
        if not rally:
            sys.exit(f"The barracks did not receive a rally point\n{report}")
        barracks, goal_x, goal_z = map(int, rally.groups())
        trained = re.search(
            rf"^Construction slot (\d+) ARASWORD XYZ (\d+),-?\d+,(\d+) by slot {barracks} ",
            report, re.M)
        if not trained:
            sys.exit(f"The rallying barracks did not train a swordsman\n{report}")
        slot, start_x, start_z = map(int, trained.groups())
        final = re.search(rf"^FINAL slot {slot} ARASWORD #\d+ XYZ (\d+),-?\d+,(\d+)", report, re.M)
        if not final:
            sys.exit(f"Missing swordsman after setting the rally point\n{report}")
        position = tuple(map(int, final.groups()))
        if dist(position, (goal_x, goal_z)) >= dist(position, (start_x, start_z)):
            sys.exit(f"The swordsman stayed nearer the barracks than the rally point\n{report}")
    print(name, player, computer, "300 ticks")


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
