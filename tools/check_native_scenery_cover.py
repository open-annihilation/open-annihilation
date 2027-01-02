#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check battles through scenery over a network, a save and a recording.

Three standard hacks are on in every battle: weapons.feature-cover,
economy.metal-maker-auto-stop and orders.factory-standing-orders. Each battle
is fought on Greenhaven through the map's own trees, a row of dragon's teeth
and the wreck of a tank, beside two metal makers on a full store, and has a
commander capture a kbot lab, which then builds a kbot.

1. Recording. The battle is played with --record-game. --play-demo ends on
   the live battle's features, units, kills and stores, twice with one trace
   stream, and again from a keyframe taken in mid-battle. The same battle
   with the hacks off ends on other features, so the scenery was in the way.
2. Save. The battle is saved between two shots and with a shot in flight.
   Each time the loaded world is the saved one. Played on from between two
   shots it ends on the battle that was never saved: the same features, and
   every unit of the player with the same place, health, build progress and
   standing orders. A save holds no shots in flight, so the other loses that
   shot and may end elsewhere; loaded twice it ends the same way, tick for
   tick. Nor does a save hold the random numbers' place, so the tick streams
   are not compared with the battle that was never saved, nor are the
   computer player's units, which it orders by chance.
3. Network. Two programs of this machine play the battle against each other
   over 127.0.0.1, driven through the automation endpoint, each with shooters
   of its own; the host captures the guest's lab. At the end both hold the
   same units with the same places, build progress and standing orders; a
   copy's health is one its owner's unit had within a round of health
   records, or the other way round for a hit the copy took first. Both
   machines' recordings play back clean, each twice with one trace stream,
   and end on the same features.

The scratch folder is removed whatever happens, so a second run starts as the
first did.
"""
import collections
from pathlib import Path
import re
import struct
import subprocess
import tempfile

import check_native_automation as automation
import check_native_hacks as hacks
import native_check
from native_offline import Failure, quiet_environment, RUNNER
from native_room import ADDRESS, clients_of, free_port, Game, start_match

MAP = "Greenhaven"
HACKS = ("weapons.feature-cover", "economy.metal-maker-auto-stop",
         "orders.factory-standing-orders")
SCENE = hacks.Scene(HACKS[0], "true", "", MAP, 0, (0, 1), 0, "", None, {}, "", (0, 0), 1, None, "")
SIZE = (1280, 960)
# The health records go round every unit slot of a player once in so many ticks.
HEALTH_ROUND = 300
# The standing orders a kbot lab's own file gives: Fire at Will and Maneuver, in Unit.flags.
STANDING = 0x3C0000
FILE_ORDERS = 0x240000
SAVE_END = 1000

SET_UP = ("console +nowisee\n"
          "group a\nplace 0 ARMLLT X-80 Z+140 east\n"
          "group b\nplace 0 ARMSTUMP X+20 Z+230 east\n"
          "group c\nplace 0 ARMSTUMP X+20 Z+280 east\ngroup\nplace 0 ARMDRAG X+90 Z+230\n"
          "group w\nplace 1 CORRAID X+90 Z+280\ngroup\nhealth w 1\n"
          "place 0 ARMMAKR X+20 Z+40\nplace 0 ARMMAKR X+20 Z-40\n"
          "group k\nplace 0 CORCOM X-150 Z+10\ngroup l\nplace 1 CORLAB X-290 Z+10\ngroup\n")
COLLECTOR = "group t\n{at}place 1 ARMSOLAR X+70 Z+140\n{at}group\n"
ORDERS = ("at 5 select k\nat 6 arm capture\nat 7 hover l\nat 8 press left\nat 5 attack c w\n"
          "at 5 attack-ground b X+150 Z+230\nat 200 attack-ground c X+150 Z+280\n"
          # The dragon's teeth leave unit slot 5, which the captured lab takes.
          "at 560 group q\nat 561 group-add 5\nat 562 group\nat 563 select q\n"
          "at 570 pointer 190 282\nat 571 press left\nat 578 pointer 190 370\nat 582 press left\n")
RECORDED = SET_UP + COLLECTOR.format(at="") + ORDERS + "at 5 attack a t\n"
# The tower's target comes late, so that its shots meet the trees about the time of the save.
SAVED = SET_UP + ORDERS + "at 640 " + COLLECTOR.format(at="at 640 ") + "at 641 attack a t\n"


def profile(on):
    """Returns a mod profile with the three hacks on, or with none."""
    head = hacks.profile(SCENE, False).partition("hacks:\n")[0]
    return head + "hacks:\n" + "".join(f"  {hack}: {str(on).lower()}\n" for hack in HACKS)


class Run(collections.namedtuple("Run", "folder log")):
    """A headless run's folder and output."""

    def lines(self, pattern):
        return [line for line in self.log.splitlines() if re.match(pattern, line)]

    def features(self, who):
        """Returns the count and digest of the features the run ended with."""
        found = self.lines(who + r" features: ")
        if len(found) != 1:
            raise Failure(f"{self.folder.name} printed no features of its end")
        return found[0].partition("features: ")[2]

    def stores(self, who):
        """Returns both players' units, kills, losses, metal and energy."""
        return [line.partition("player: ")[2]
                for line in self.lines(who + r" player: slot [01] ")]

    def trace(self):
        return (self.folder / "digest").read_bytes()


def play(args, root, name, *arguments, stage=None, on=True):
    """Plays one headless run in a folder of its own and returns it."""
    folder = root / name
    (folder / "mod").mkdir(parents=True)
    (folder / "mod" / "oamod.yaml").write_text(profile(on), encoding="utf-8")
    (folder / "game.conf").write_text(hacks.preferences(SCENE), encoding="utf-8")
    if stage is not None:
        (folder / "battle.stage").write_text(hacks.placed_at_start(stage, SCENE), encoding="utf-8")
        arguments += ("--stage", folder / "battle.stage")
    result = subprocess.run(
        [*RUNNER, str(args.native), "--game-dir", str(args.game_dir), "--headless-check",
         "--mod-dir", str(folder / "mod"), "--skip-intro", "--mute", "--seed", "7",
         "--resolution", f"{SIZE[0]}x{SIZE[1]}", "--preferences-file", str(folder / "game.conf"),
         "--data-dir", str(folder / "data"), "--user-folder", str(folder / "user"),
         "--trace-digest", str(folder / "digest"), "--trace-units", str(folder / "units"),
         *map(str, arguments)],
        cwd=folder, env=quiet_environment(), timeout=600, check=False, capture_output=True,
        text=True, errors="replace")
    run = Run(folder, result.stdout + result.stderr)
    if result.returncode != 0:
        raise Failure(f"{name} exited with {result.returncode}:\n{run.log[-2000:]}")
    return run


def units_by_tick(path):
    """Returns a --trace-units file's units by tick and slot."""
    ticks = collections.defaultdict(dict)
    with open(path, encoding="utf-8") as lines:
        for line in lines:
            unit = dict(field.split("=", 1) for field in line.split())
            ticks[int(unit["tick"])][int(unit["slot"])] = unit
    return ticks


def placed(unit):
    """Returns what a unit is, where it stands, how far it is built and its standing orders."""
    return tuple(unit[name] for name in ("type", "x", "y", "z", "build")) + (
        int(unit["flags"], 16) & STANDING,)


def plays_back(args, root, recording, name):
    """Plays a recording to its end twice and returns the first run."""
    runs = [play(args, root, f"{name}-{turn}", "--play-demo", recording, "--demo-unit-table",
                 "strict", "--match-ticks", "9000") for turn in (1, 2)]
    if runs[0].trace() != runs[1].trace():
        raise Failure(f"{name} played back to another trace the second time")
    summary = "".join(runs[0].lines("demo summary: "))
    if "record errors 0, tick errors 0," not in summary or "finished" not in "".join(
            runs[0].lines("demo tick ")):
        raise Failure(f"{name} did not play back clean to its end: {summary}")
    return runs[0]


def check_recording(args, root):
    ticks = ("--match-ticks", "1500")
    recording = root / "battle.oademo"
    live = play(args, root, "recorded", *ticks, "--record-game", recording, stage=RECORDED)
    off = play(args, root, "hacks-off", *ticks, "--record-game", root / "off.oademo",
               stage=RECORDED, on=False)
    if off.features("skirmish") == live.features("skirmish"):
        raise Failure("the scenery ended the same with the hacks off: no shot met it")
    played = plays_back(args, root, recording, "playback")
    for what in (Run.features, Run.stores):
        if what(played, "demo") != what(live, "skirmish"):
            raise Failure(f"the battle ended on {what(live, 'skirmish')} "
                          f"and its recording on {what(played, 'demo')}")
    jumped = play(args, root, "keyframe", "--play-demo", recording, "--demo-unit-table", "strict",
                  "--match-ticks", "9000", "--replay-keyframe-check", "150")
    checks = jumped.lines("keyframe check at 150: ")
    same = [line for line in checks if line.endswith("same")]
    if len(same) != 2 or jumped.features("demo") != played.features("demo"):
        raise Failure(f"from a keyframe the recording ended elsewhere: {checks}")
    return f"recording: live and played back {live.features('skirmish')}"


def projectiles_by_tick(run):
    """Returns how many shots were in flight at each tick, from the trace's projectile section."""
    stream = run.trace()[16:]
    return {tick: items for kind, tick, section, _, _, items in struct.iter_unpack("<6I", stream)
            if kind == 0x10 and section == 4}


def saved_lines(run):
    return run.lines(r"saveload: (tick|features|orders|health) ")


def check_save(args, root):
    whole = play(args, root, "never-saved", "--match-ticks", SAVE_END, "--save-after", SAVE_END,
                 "--save-file", root / "end.sav", stage=SAVED)
    shots = projectiles_by_tick(whole)
    about = [tick for tick in range(700, 760) if shots.get(tick) is not None]
    quiet = next((tick for tick in about if not shots[tick] and not shots[tick - 1]), None)
    flying = next((tick for tick in about if shots[tick] and shots[tick - 1]), None)
    if quiet is None or flying is None:
        raise Failure(f"no tick with a shot in flight and none without: {shots}")
    for tick in (quiet, flying):
        save = root / f"{tick}.sav"
        saved = play(args, root, f"saved-{tick}", "--match-ticks", tick, "--save-after", tick,
                     "--save-file", save, stage=SAVED)
        loaded = play(args, root, f"loaded-{tick}", "--load", save, "--match-ticks", "0")
        if saved_lines(saved) != saved_lines(loaded):
            raise Failure(f"saved {saved_lines(saved)} and loaded {saved_lines(loaded)}")
    on = play(args, root, "played-on", "--load", root / f"{quiet}.sav", "--match-ticks",
              SAVE_END - quiet)
    ends = [[line for line in saved_lines(run) if "features" in line] for run in (whole, on)]
    if ends[0] != ends[1]:
        raise Failure(f"the features ended as {ends[0]} unsaved and {ends[1]} loaded")
    held = []
    for run in (whole, on):
        last = units_by_tick(run.folder / "units")[SAVE_END]
        held.append({slot: (*placed(unit), unit["health"]) for slot, unit in last.items()
                     if unit["owner"] == "0"})
    if held[0] != held[1]:
        raise Failure(f"the player's units ended as {held[0]} unsaved and {held[1]} loaded")
    again = [play(args, root, f"in-flight-{turn}", "--load", root / f"{flying}.sav",
                  "--match-ticks", SAVE_END - flying).trace() for turn in (1, 2)]
    if again[0] != again[1]:
        raise Failure(f"the save of tick {flying} played on two ways")
    return (f"save: from tick {quiet}, {len(held[0])} units and the features end as unsaved; "
            f"from tick {flying}, with a shot in flight, two loads end alike")


class Hands(hacks.Player):
    """A player of the network battle."""

    def __init__(self, client):  # pylint: disable=super-init-not-called
        self.client = client

    def at(self, x, z):
        """Returns the window point that shows a place counted from the first player's start."""
        camera = self.client.request("screen")["camera"]
        start = hacks.STARTS[MAP]
        # The ground there is about 84 high, which the view shows half as far up.
        return (start[0] + x - camera["x"] + hacks.FIELD_LEFT,
                start[1] + z - camera["y"] + 32 - 42)

    def press(self, suffix):
        """Presses the side panel's button of that name, whichever side's panel it is."""
        for _ in range(40):
            found = [name for name in self.controls() if name.upper().endswith(suffix)]
            if found:
                self.press_control(found[0])
                return
            self.wait(3)
        raise Failure(f"the panel never showed {suffix}: {self.controls()}")

    def order(self, unit, command, to=None):
        """Selects the unit at a place and gives it an order."""
        self.click(*self.at(*unit))
        self.press("ORDERS")
        self.press(command)
        if to is not None:
            self.click(*self.at(*to))


def fight(host, guest):
    """Plays the battle on both machines at once."""
    for hands in (host, guest):
        hands.look_at(20, 16)
        hands.wait(5)
        hands.say("+nowisee")
    tower, tank, other_tank, lab = (-80, 140), (20, 230), (20, 280), (-290, 10)
    # East of a tree, out of reach of the host's commander, which would soon shoot it down.
    guest_tower = (230, 140)
    for hands, unit, place in (
            (guest, "ARMSOLAR", (70, 140)), (guest, "CORRAID", (90, 280)), (guest, "CORLAB", lab),
            (guest, "ARMLLT", guest_tower), (host, "ARMLLT", tower), (host, "ARMSTUMP", tank),
            (host, "ARMSTUMP", other_tank), (host, "ARMDRAG", (90, 230)),
            (host, "ARMMAKR", (20, -40)), (host, "ARMMAKR", (-40, -40)),
            (host, "CORCOM", (-150, 10))):
        hands.place(unit, *hands.at(*place))
    host.wait(20)
    host.order((-150, 10), "CAPTURE", lab)
    host.order(tower, "ATTACK", (70, 140))
    guest.order(guest_tower, "ATTACK", (118, 140))
    host.order(tank, "ATTACK", (150, 230))
    host.order(other_tank, "ATTACK", (90, 280))
    host.wait(60)
    host.order(other_tank, "ATTACK", (150, 280))
    host.wait(600)
    host.click(*host.at(*lab))
    host.press("BUILD")
    host.press("CORAK")
    host.wait(900)
    for shooter in (tank, other_tank):
        host.order(shooter, "STOP")
    host.wait(2 * HEALTH_ROUND)


def same_health(owned, copied, last, slot):
    """Tells whether a unit and its copy differ by no more than what is still on its way.

    The records that tell of the owner's health take up to a round, and an owner whose machine
    is some ticks ahead tells of a later one. A hit made on the other machine shows there first,
    and the owner's unit takes it some ticks later.
    """
    def held(side, until):
        return {side[tick][slot]["health"] for tick in range(last - HEALTH_ROUND, until + 1)
                if slot in side.get(tick, {})}
    return (copied[last][slot]["health"] in held(owned, last + HEALTH_ROUND)
            or owned[last][slot]["health"] in held(copied, last))


def same_units(root):
    """Compares the two machines' units at the last tick both played; returns their count."""
    sides = [units_by_tick(root / f"{name}.units") for name in ("host", "guest")]
    last = min(max(side) for side in sides)
    if set(sides[0][last]) != set(sides[1][last]):
        raise Failure(f"the machines hold units {sorted(sides[0][last])} "
                      f"and {sorted(sides[1][last])}")
    for slot, unit in sides[0][last].items():
        copy = sides[1][last][slot]
        if placed(unit) != placed(copy):
            raise Failure(f"unit {slot} is {placed(unit)} on the host and {placed(copy)} there")
        # Each machine numbers its own player 0, and a player's own machine decides its health.
        owned, copied = sides if unit["owner"] == "0" else sides[::-1]
        if not same_health(owned, copied, last, slot):
            raise Failure(f"unit {slot} has health {copied[last][slot]['health']} on the other "
                          f"machine and {owned[last][slot]['health']} on its owner's")
    first = {slot for tick in range(1, 400) for slot in sides[0].get(tick, {})}
    built = [unit for slot, unit in sides[0][last].items()
             if slot not in first and unit["build"] == "0x00000000" and unit["owner"] == "0"]
    if not any(int(unit["flags"], 16) & STANDING == FILE_ORDERS for unit in built):
        raise Failure(f"the captured lab built no kbot with its file's standing orders: {built}")
    return len(sides[0][last])


def check_network(args, root):
    (root / "mod").mkdir(parents=True)
    (root / "mod" / "oamod.yaml").write_text(profile(True), encoding="utf-8")
    port = str(free_port())

    def game(name, *arguments):
        return Game(args.native, args.game_dir, root, name,
                    ["--mod-dir", str(root / "mod"), "--dplay-port", port, "--seed", "7",
                     "--resolution", f"{SIZE[0]}x{SIZE[1]}", "--player-name", name.title(),
                     "--trace-digest", str(root / f"{name}.digest"),
                     "--trace-units", str(root / f"{name}.units"),
                     "--net-record", str(root / f"{name}.tad"), *arguments])

    with native_check.stopped_at_end() as games:
        for name, arguments in (
                ("host", ("--host", "--game-name", "Scenery", "--map", MAP, "--start-positions",
                          "fixed", "--cheats", "on", "--mapping", "mapped", "--line-of-sight",
                          "permanent")),
                # A room with its rules given at the launch takes only players a launcher sent.
                ("guest", ("--join", ADDRESS, "--launcher-name", "Scenery"))):
            games.append(game(name, *arguments))
            games[-1].wait_for(f'multiplayer: in the battle room of "Scenery" as {name.title()}')
        with clients_of(*games) as clients:
            start_match(*clients)
            for client in clients:
                automation.wait_screen(client, "match")
            fight(*map(Hands, clients))
            for client in clients:
                client.request("quit")
        for each in games:
            each.wait_end()
    count = same_units(root)
    ends = [plays_back(args, root, root / f"{name}.tad", f"{name}-playback").features("demo")
            for name in ("host", "guest")]
    if ends[0] != ends[1]:
        raise Failure(f"the host's features ended as {ends[0]} and the guest's as {ends[1]}")
    return f"network: both machines hold the same {count} units, and features {ends[0]}"


def main():
    args = native_check.arguments(__doc__)
    with tempfile.TemporaryDirectory(prefix="native-scenery-cover-",
                                     dir=args.scratch_root) as scratch:
        for name, check in (("recording", check_recording), ("save", check_save),
                            ("network", check_network)):
            folder = Path(scratch).resolve() / name
            folder.mkdir()
            print(check(args, folder), flush=True)


if __name__ == "__main__":
    native_check.run(main, "scenery cover check")
