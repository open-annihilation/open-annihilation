#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A battle is the same wherever its player looks.

Every case plays one battle several times and compares the traces, which digest the
units, the shots, the players and both random streams at every tick.

- skirmish: the same clicks start a battle from the menus and send the monarch into the
  enemy's base, where it fights until it is about to fall.
  It is played with the starting view, with the view scrolled, zoomed and turned
  throughout, in a larger window, and by a run that draws no picture at all.
- network: a host and a guest play a match with their starting views, and again while
  each looks elsewhere. Each player's battle is the same both times, and both players
  end with the same units. The recording of the match is then watched with the starting
  view, with a moving one and without a picture.
"""

from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

import kingdoms_lan
from battle_steps import click, key
from check_native_skirmish import fixed_start

native_offline = kingdoms_lan.native_offline

OPENING = fixed_start()
# The battle opens with the click on Play, in the fourth frame, which holds tick 1.
MENU_FRAMES = 3
SKIRMISH_TICKS = 4800  # the monarch falls soon after
NETWORK_TICKS = 2400
WATCHED_TICKS = 2300
RIGHT, LEFT, DOWN, UP = ((1073741903 + step, 79 + step) for step in range(4))
ALT = (1073742050, 226)
TRACE_HEADER, TRACE_RECORD = 16, 24
SECTION = 16
UNITS, SHOTS, ROLLS = 1, 4, 6
DEALS = 12
DIGEST = re.compile(r"^Unit digest ([0-9a-f]+ of \d+ units at tick \d+)\.$", re.M)


def orders():
    """The monarch is picked in the starting view and sent to the enemy's start on the radar, by tick."""
    return {3: click(256, 185), 6: click(608, 32)}


def scrolls(first, last, ways=(RIGHT, DOWN, LEFT, UP)):
    """Holds each arrow key in turn for a while, by tick."""
    steps = {}
    for turn, tick in enumerate(range(first, last - 60, 60)):
        down, up = key(*ways[turn % len(ways)])
        steps |= {tick: [down], tick + 45: [up]}
    return steps


def looks_about(first, last):
    """Scrolls all the time, and turns and zooms the view in between, by tick."""
    steps = scrolls(first, last)
    alt_down, alt_up = key(*ALT)
    for turn, tick in enumerate(range(first + 47, last - 60, 120)):
        across, notch = (40, 1) if turn % 4 < 2 else (-40, -1)
        steps |= {
            tick: [{"kind": "pointer_move", "x": 240, "y": 200}, alt_down, {"kind": "button_down"}],
            tick + 2: [{"kind": "pointer_move", "x": 240 + across, "y": 200 + across}],
            tick + 4: [{"kind": "button_up"}, alt_up],
            tick + 6: [{"kind": "wheel", "x": 240, "y": 200, "dx": 0, "dy": notch}],
        }
    return steps


def trace_of(path, sections=()):
    """The records of every tick of a trace, by tick; given sections, only theirs."""
    data = path.read_bytes() if path.is_file() else b""
    ticks = {}
    for at in range(TRACE_HEADER, len(data) - TRACE_RECORD + 1, TRACE_RECORD):
        kind, tick, section = struct.unpack_from("<3I", data, at)
        if sections and (kind != SECTION or section not in sections):
            continue
        ticks.setdefault(tick, []).append(data[at : at + TRACE_RECORD])
    return ticks


def compare(name, traces, ticks):
    """Requires every trace to equal the first at each tick from 1 to the last."""
    (first, wanted), *others = traces.items()
    for way, found in ((first, wanted), *others):
        short = [tick for tick in range(1, ticks + 1) if tick not in found]
        if short:
            sys.exit(f"{name}: the battle seen {way} has no tick {short[0]}")
        for tick in range(1, ticks + 1):
            if found[tick] != wanted[tick]:
                sys.exit(f"{name}: seen {way}, the battle leaves the one seen {first} at tick {tick}")
    print(f"{name}: the same {ticks} ticks seen {', '.join(traces)}")


def run(command, folder, name, arguments, steps, battle=None):
    """Plays one battle to its end and returns its trace and its report."""
    home = folder / name
    home.mkdir(parents=True)
    events = home / "events.json"
    script = {"steps": [{"frame": frame, "events": each} for frame, each in sorted(steps.items())]}
    if battle:
        script["battle"] = [{"tick": tick, "events": each} for tick, each in sorted(battle.items())]
    events.write_text(json.dumps(script), encoding="utf-8")
    trace = home / "battle.oat"
    result = subprocess.run(
        [*command, "--preferences-file", str(native_offline.ensure(home / "preferences.conf")),
         "--trace-digest", str(trace), *arguments, *(["--input-events", str(events)] if steps else [])],
        env=dict(os.environ, HOME=str(home), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", timeout=400,
        check=False)
    if result.returncode:
        sys.exit(f"{name} exited {result.returncode}\n{result.stdout[-4000:]}")
    return trace_of(trace), result.stdout


def looked_about(name, report):
    """Requires that a moving view did scroll, turn and zoom."""
    zooms = set(re.findall(r"^Camera yaw .* zoom ([\d.]+) ", report, re.M))
    turns = set(re.findall(r"^Camera yaw (-?[\d.]+) pitch", report, re.M))
    scrolled = len(re.findall(r"^Scrolled view to ", report, re.M))
    if len(turns) < 2 or len(zooms) < 2 or scrolled < 100:
        sys.exit(f"{name}: the view did not move: turns {turns}, zooms {zooms}, {scrolled} scrolls")


def skirmish(command, folder):
    """One battle from the menus, seen four ways."""
    menus = {frame: each for frame, each in enumerate(OPENING, 1) if each}
    def shown(ticks):
        return menus | {MENU_FRAMES + tick: each for tick, each in ticks.items()}

    live = ["--seed", "7", "--frames", str(MENU_FRAMES + SKIRMISH_TICKS)]
    about = looks_about(20, SKIRMISH_TICKS)
    ways = {
        "from the starting view": ([*live, "--renderer=full-3d"], shown(orders()), None),
        "with a moving view": ([*live, "--renderer=full-3d"], shown(orders() | about), None),
        "in Software": ([*live, "--renderer=software"], shown(orders()), None),
        "without a picture": (
            ["--seed", "7", "--match-ticks", str(SKIRMISH_TICKS), "--frames", str(len(OPENING))], menus, orders()),
    }
    with ThreadPoolExecutor(4) as pool:
        played = dict(zip(ways, pool.map(
            lambda way: run(command, folder, way.replace(" ", "-"), *ways[way]), ways)))
    compare("skirmish", {way: trace for way, (trace, _) in played.items()}, SKIRMISH_TICKS)
    looked_about("skirmish", played["with a moving view"][1])


def network(command, folder):
    """One match seen from both starts and from elsewhere, then its recording."""
    elsewhere = [[{"tick": tick, "events": events} for tick, events in sorted(each.items())]
                 for each in (scrolls(5, NETWORK_TICKS), scrolls(9, NETWORK_TICKS, (LEFT, UP, RIGHT, DOWN)))]

    def match(way, battles):
        scratch = folder / way.replace(" ", "-")
        reports, _ = kingdoms_lan.play(
            command, scratch,
            lambda home, name: ["--seed", "7", "--match-ticks", str(NETWORK_TICKS), "--give-orders",
                                "--trace-digest", str(home / "battle.oat"),
                                "--net-record", str(home / "match.tkd")], battles)
        digests = [DIGEST.findall(report) for report in reports]
        if len(digests[0]) != 1 or digests[0] != digests[1]:
            sys.exit(f"network: {way} the players end with different units: {digests}")
        for home, moves in zip(("host", "join"), battles):
            scrolled = len(re.findall(r"^Scrolled view to ", reports[home == "join"], re.M))
            if (scrolled > 100) != bool(moves):
                sys.exit(f"network: {way} the {home} scrolled {scrolled} times")
        return scratch, kingdoms_lan.SEAT.findall(reports[0])

    first = "from the starting views"
    played = {}
    played[first], dealt = match(first, (None, None))
    # The session deals the seats by chance, so the match is played until they fall alike.
    for turn in range(DEALS):
        scratch, seats = match(f"by players who look elsewhere {turn}", elsewhere)
        if seats == dealt:
            break
    else:
        sys.exit(f"network: no match of {DEALS} had the seats {dealt} again")
    played["by players who look elsewhere"] = scratch
    # The players' own records hold the numbers each session gives its players.
    for name in ("host", "join"):
        compare(f"network, {name}", {way: trace_of(scratch / name / "battle.oat", (UNITS, SHOTS, ROLLS))
                                     for way, scratch in played.items()}, NETWORK_TICKS)

    # A recording holds no seed. Its watcher's own rolls start from the one given here.
    watch = [*command, "--seed", "7", "--play-demo", str(played[first] / "host" / "match.tkd")]
    live = ["--frames", str(WATCHED_TICKS + 20), "--renderer=full-3d"]
    ways = {
        "from the starting view": (live, {1: [{"kind": "pointer_move", "x": 240, "y": 200}]}),
        "with a moving view": (live, looks_about(20, WATCHED_TICKS)),
        "without a picture": (["--match-ticks", str(WATCHED_TICKS)], {}),
    }
    with ThreadPoolExecutor(3) as pool:
        watched = dict(zip(ways, pool.map(
            lambda way: run(watch, folder / "watched", way.replace(" ", "-"), *ways[way]), ways)))
    compare("recording", {way: trace for way, (trace, _) in watched.items()}, WATCHED_TICKS)
    looked_about("recording", watched["with a moving view"][1])


def main(case, command):
    """Runs one case in a folder of its own."""
    with tempfile.TemporaryDirectory(prefix="oa-view-") as folder:
        {"skirmish": skirmish, "network": network}[case](command, Path(folder))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2:])
