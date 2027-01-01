#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check standard hacks in the running game: one scene each, played off and on.

A scene is a short staged skirmish. It is played twice from the same seed,
once as 3.1c and once under a profile that turns the hack on, and a judge
compares the two: what the units did, from the trace of every unit at every
tick, what the game printed, and the picture it ended on. A scene passes only
when the game does as 3.1c does with the hack off and as the hack's page says
with it on, so a hack that does nothing fails, and so does one that is on
when it should not be.

    check_native_hacks.py --native GAME --game-dir FOLDER [HACK ...]
    check_native_hacks.py --list

--json prints one object for a program to read, and --keep leaves each run's
stage, profile, log, unit trace and picture in a folder. docs/mods/hack-checks.md
says how to add a scene.
"""
import argparse
import collections
import concurrent.futures
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

import check_native_automation as automation
import native_offline
from native_offline import quiet_environment, RUNNER

SEED = 7
SIZE = (1280, 960)
# The battlefield's left edge and top in a 1280x960 window.
FIELD_LEFT, FIELD_TOP = 256, 64
# Unit order kinds the trace reports.
GUARD = 18
RECLAIM = 32
CARRIED = 11
AIR_PICKUP = 57
# Where the first player starts on each map, in map pixels.
STARTS = {
    "Comet Catcher": (512, 6864), "Full Moon": (192, 1968), "Gods of War": (3840, 1872),
    "Greenhaven": (832, 288), "Lake Shore": (3424, 2928), "Lava Run": (3248, 336),
    "Metal Heck": (1264, 272), "Painted Desert": (1824, 1008), "Ring Atoll": (7408, 1936),
    "Slated Fate": (1120, 384), "Crystal Maze": (672, 256),
}
TRACE = re.compile(r"^tick=(\d+) slot=(\d+) type=(\d+) owner=(\d+) .*? health=(-?\d+) "
                   r"build=0x([0-9a-f]+) x=0x([0-9a-f]+) y=0x([0-9a-f]+) z=0x([0-9a-f]+) "
                   r".*? order_kind=(\d+) ")
PLACED = re.compile(r"^stage: unit (\d+) (\S+) of player (\d+) at ", re.M)
Unit = collections.namedtuple("Unit", "tick kind owner health build x y z order")
Scene = collections.namedtuple(
    "Scene",
    "hack value about map side colours ticks stage judge preferences keys camera zoom live data_keys")
SCENES = {}
# Hacks no scene plays, with the ctest that holds each to its page: what they change shows
# only between two machines, or needs units and weapons 3.1c does not have.
UNIT_TESTED = {
    "network.commander-start-state": "net-match, net-wire-rules",
    "network.identity-digest": "net-match, net-wire-rules",
    "network.version-reports": "net-match, ui-multiplayer-lobby",
    "network.packet-encryption": "net-packet-cipher",
    "recorder.outdated-recorder-notice": "net-match",
    "recorder.replay-starting-teams": "demo-playback",
    "sharing.even-auto-share": "net-match",
    "sharing.keep-unit-states": "match-shared-events",
    "sharing.take-current-health": "net-match",
    "sharing.take-election": "net-match",
    "transport.unload-level": "match-transports",
    "ui.remote-health-sync": "net-match, net-remote-health, net-wire-rules",
    "units.airborne-wrecks-fall": "match-mod-rules",
    "units.lower-index-keeps-cell": "spatial-state",
    "pathing.tadr": "match-group-searches",
}


class Failed(Exception):
    """What a judge found wrong."""


def scene(hack, value="true", *, about, map="Greenhaven", side=0, colours=(0, 1), ticks=60,
          stage="", preferences=None, keys="", camera=(0, 0), zoom=1, live=None, data_keys=""):
    """Adds the scene the decorated judge(off, on) decides."""
    def add(judge):
        SCENES[hack] = Scene(hack, value, about, map, side, colours, ticks, stage, judge,
                             preferences or {}, keys, camera, zoom, live, data_keys)
        return judge
    return add


def require(holds, message):
    """Fails the scene with a sentence that says what was seen."""
    if not holds:
        raise Failed(message)


class Picture:
    """A run's last frame."""

    def __init__(self, path):
        data = path.read_bytes()
        found = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", data)
        self.width, self.height = int(found[1]), int(found[2])
        self.pixels = data[found.end():]

    def at(self, x, y):
        first = (y * self.width + x) * 3
        return tuple(self.pixels[first:first + 3])

    def count(self, wanted, box=None):
        """The pixels of a box (the battlefield) whose colour wanted(r, g, b) accepts."""
        left, top, right, bottom = box or (FIELD_LEFT, FIELD_TOP, self.width, self.height - 64)
        total = 0
        for y in range(top, bottom):
            row = self.pixels[(y * self.width + left) * 3:(y * self.width + right) * 3]
            total += sum(1 for i in range(0, len(row), 3) if wanted(row[i], row[i + 1], row[i + 2]))
        return total

    def changed(self, other, box=None):
        """The pixels of a box that differ from another picture's."""
        left, top, right, bottom = box or (FIELD_LEFT, FIELD_TOP, self.width, self.height - 64)
        total = 0
        for y in range(top, bottom):
            span = slice((y * self.width + left) * 3, (y * self.width + right) * 3)
            a, b = self.pixels[span], other.pixels[span]
            if a != b:
                total += sum(1 for i in range(0, len(a), 3) if a[i:i + 3] != b[i:i + 3])
        return total


class Run:
    """What one play of a scene left behind."""

    def __init__(self, folder, log):
        self.log = log
        self.folder = folder
        self.placed = [int(slot) for slot, _, _ in PLACED.findall(log)]
        self._units = None

    @property
    def units(self):
        """Every unit's lines of the trace, by slot, in the order of the ticks."""
        if self._units is None:
            self._units = collections.defaultdict(list)
            with open(self.folder / "units", encoding="utf-8") as lines:
                for line in lines:
                    found = TRACE.match(line)
                    if found:
                        x, y, z = (fixed(found[i]) for i in (7, 8, 9))
                        self._units[int(found[2])].append(
                            Unit(int(found[1]), int(found[3]), int(found[4]), int(found[5]),
                                 int(found[6], 16), x, y, z, int(found[10])))
        return self._units

    def unit(self, number):
        """The trace of the scene's number-th placed unit, counted from 0."""
        return self.units[self.placed[number]]

    def metal(self, slot):
        """A player's metal at the last of the export's economy lines, one every 30 ticks."""
        with open(self.folder / "export", encoding="utf-8") as lines:
            last = [line for line in lines if line.startswith('{"kind":"economy"')][-1]
        return next(player[1] for player in json.loads(last)["players"] if player[0] == slot)

    def economy(self, slot):
        """A player's export economy lines, one every 30 ticks: each the tick, then the metal
        stored, held, made and used and the same four of energy."""
        with open(self.folder / "export", encoding="utf-8") as lines:
            found = [json.loads(line) for line in lines if line.startswith('{"kind":"economy"')]
        return [(line["tick"], *player[1:]) for line in found
                for player in line["players"] if player[0] == slot]

    @property
    def picture(self):
        return Picture(self.folder / "end.ppm")


def fixed(bits):
    value = int(bits, 16)
    return (value - (1 << 32) if value >> 31 else value) / 65536


def profile(chosen, on):
    hacks = f"  {chosen.hack}: {chosen.value}\n" if on else ""
    # A key is bound with the hack alone: a profile may not bind one to a hack it leaves off.
    bound = "data-keys:\n" + chosen.data_keys if on and chosen.data_keys else ""
    return ("oamod: 1\nid: hack-check\nname: Hack check\nversion: \"1.0\"\n"
            "description: One standard hack on Total Annihilation 3.1c.\n"
            "requires: {base: ta-3.1c, catalogue: 1}\nauthor: {name: Open Annihilation}\n"
            "packaging: {revision: 1, date: 2026-12-25, packager: Open Annihilation}\n"
            + bound + "hacks:\n" + chosen.keys + (hacks or ("" if chosen.keys else
                                                  "  ui.interface-fixes: false\n")))


def preferences(chosen):
    skirmish = "Total Annihilation\\Skirmish|"
    values = {skirmish + "Player0Side": chosen.side, skirmish + "Player1Side": 1 - chosen.side,
              skirmish + "Player0Color": chosen.colours[0],
              skirmish + "Player1Color": chosen.colours[1],
              skirmish + "Player0Controller": 1, skirmish + "Player1Controller": 2,
              "Total Annihilation|SkirmishMap": chosen.map}
    for name, value in chosen.preferences.items():
        values[name if "|" in name else skirmish + name] = value
    quote = lambda text: '"' + str(text).replace("\\", "\\\\") + '"'
    return native_offline.preferences_text() + "".join(
        f"{quote(name)} {quote(value)}\n" for name, value in values.items())


def placed_at_start(text, chosen):
    """Writes X+90 and Z-20 as map pixels counted from the first player's start."""
    start = dict(zip("XZ", STARTS[chosen.map]))
    return re.sub(r"\b([XZ])([+-]\d+)", lambda m: str(start[m[1]] + int(m[2])), text)


def play(arguments, chosen, on, folder):
    folder.mkdir(parents=True)
    (folder / "mod").mkdir()
    (folder / "mod" / "oamod.yaml").write_text(profile(chosen, on), encoding="utf-8")
    (folder / "scene.conf").write_text(preferences(chosen), encoding="utf-8")
    shared = ["--mod-dir", str(folder / "mod"), "--skip-intro", "--mute", "--seed", str(SEED),
              "--resolution", f"{SIZE[0]}x{SIZE[1]}", "--preferences-file",
              str(folder / "scene.conf"), "--data-dir", str(folder / "data")]
    trace = ["--trace-digest", str(folder / "digest"), "--trace-units", str(folder / "units")]
    environment = quiet_environment()
    if chosen.live:
        game = automation.Game(arguments.native, arguments.game_dir, folder, shared + trace)
        try:
            chosen.live(Player(game))
        finally:
            game.stop()
        time.sleep(0.2)
        game.take_output()
        log = "\n".join(game.lines)
        (folder / "log").write_text(log, encoding="utf-8")
        return Run(folder, log)
    (folder / "scene.stage").write_text(placed_at_start(chosen.stage, chosen), encoding="utf-8")
    start = STARTS[chosen.map]
    camera = ",".join(str(max(0, start[i] + chosen.camera[i])) for i in (0, 1))
    result = subprocess.run(
        [*RUNNER, str(arguments.native), "--game-dir", str(arguments.game_dir), *shared, *trace,
         "--headless-check", "--match-ticks", str(chosen.ticks), "--match-export",
         str(folder / "export"), "--stage",
         str(folder / "scene.stage"), "--snapshot", str(folder / "end.ppm"), "--zoom",
         str(chosen.zoom), "--camera", camera],
        cwd=folder, env=environment, timeout=600, check=False, capture_output=True, text=True,
        errors="replace")
    log = result.stdout + result.stderr
    (folder / "log").write_text(log, encoding="utf-8")
    require(result.returncode == 0, f"the game exited with {result.returncode}: "
            + (log.strip().splitlines() or ["no output"])[-1])
    return Run(folder, log)


def check(arguments, chosen, root):
    began = time.monotonic()
    folder = root / chosen.hack
    outcome = {"hack": chosen.hack, "about": chosen.about, "passed": True}
    try:
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            off, on = pool.map(lambda state: play(arguments, chosen, state == "on",
                                                  folder / state), ("off", "on"))
        outcome["seen"] = chosen.judge(off, on)
    except (Failed, automation.AutomationFailure, subprocess.TimeoutExpired) as failure:
        outcome.update(passed=False, seen=str(failure))
    outcome["seconds"] = round(time.monotonic() - began, 1)
    if arguments.keep:
        outcome["folder"] = str(folder)
    return outcome


class Player:
    """The local player's hands in a skirmish the game plays in its main loop."""

    KEYS = {"alt": (226, 0x400000E2), "shift": (225, 0x400000E1), "enter": (40, 13), "x": (27, 120),
            "faster": (46, 61), "ctrl": (224, 0x400000E0), "c": (6, 99)}

    def __init__(self, game):
        self.folder = game.preferences.parent
        endpoint = game.endpoint()
        self.client = automation.Client(endpoint["address"])
        self.client.request("hello", versions=[1], client="hack check", token=endpoint["token"])
        for screen, control in (("main_menu", "SINGLE"), ("single_player", "Skirmish"),
                                ("skirmish", "Start")):
            automation.wait_screen(self.client, screen)
            automation.click_control(self.client, control, screen)
        automation.wait_screen(self.client, "match")
        for _ in range(10):
            self.key("faster")
        self.wait(10)

    def tick(self):
        return self.client.request("match")["tick"]

    def wait(self, ticks):
        """Lets the match play on for that many ticks."""
        until = self.tick() + ticks
        deadline = time.monotonic() + 120
        while self.tick() < until:
            require(time.monotonic() < deadline, "the match stood still")
            time.sleep(0.02)

    def send(self, *events):
        self.client.request("input", events=list(events))

    def key(self, name, down=None):
        scancode, keycode = self.KEYS[name]
        for kind, wanted in (("key_down", down is not False), ("key_up", down is not True)):
            if wanted:
                self.send({"kind": kind, "scancode": scancode, "keycode": keycode})

    def say(self, line):
        self.key("enter")
        self.send({"kind": "text", "text": line})
        self.key("enter")
        self.wait(2)

    def move(self, x, y):
        self.send({"kind": "pointer_move", "x": x, "y": y, "space": "window"})

    def button(self, down, x, y):
        self.send({"kind": "button_down" if down else "button_up", "x": x, "y": y,
                   "space": "window", "button": "left", "clicks": 1})

    def click(self, x, y):
        self.move(x, y)
        self.wait(2)
        self.button(True, x, y)
        self.button(False, x, y)
        self.wait(3)

    def look_at(self, x, y):
        """Moves the view to a place on the minimap, with the right button."""
        self.move(x, y)
        self.wait(2)
        for kind in ("button_down", "button_up"):
            self.send({"kind": kind, "x": x, "y": y, "space": "window", "button": "right",
                       "clicks": 1})
            self.wait(2)

    def drag(self, *points):
        """Holds the left button along the points; None as the last one leaves it held."""
        self.move(*points[0])
        self.wait(2)
        self.button(True, *points[0])
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            for step in range(1, 7):
                self.move(x0 + (x1 - x0) * step // 6, y0 + (y1 - y0) * step // 6)
                self.wait(1)
        self.button(False, *points[-1])
        self.wait(3)

    def place(self, unit, x, y):
        """The console line that puts one of the player's units under the pointer."""
        self.move(x, y)
        self.wait(2)
        self.say("+" + unit)

    def select_commander(self):
        """Selects the commander with Ctrl+C; without its hack a battle opens with nothing selected."""
        self.key("ctrl", True)
        self.key("c")
        self.key("ctrl", False)
        self.wait(3)

    def press_control(self, name):
        automation.click_control(self.client, name, "match")
        self.wait(3)

    def controls(self):
        return [control["name"] for control in self.client.request("controls")["controls"]]

    def keep_picture(self):
        """Writes the frame the game shows as the run's last."""
        self.client.next_id += 1
        self.client.send_raw(automation.encode(
            {"id": self.client.next_id, "op": "frame", "format": "rgb"}))
        answer, pixels = self.client.read_frame()
        require(answer.get("ok") is True, f"the frame was answered {answer}")
        image = answer["image"]
        (self.folder / "end.ppm").write_bytes(
            b"P6\n%d %d\n255\n" % (image["width"], image["height"]) + pixels)


@scene("orders.patrol-reclaim-thresholds", "{metal-percent: 90}", ticks=1100,
       about="A kbot on patrol past wrecks at half metal reclaims them only with the share at 90%.",
       preferences={"Player0Metal": 500},
       stage="place 0 ARMMSTOR X-120 Z+330\ngroup k\nplace 0 ARMCK X+90 Z+90\ngroup\n"
             "feature armbull_dead X+230 Z+100\n"
             "feature armbull_dead X+290 Z+130\npatrol k X+330 Z+110\n")
def patrol_reclaim(off, on):
    reclaims = [sum(unit.order == RECLAIM for unit in run.unit(1)) for run in (off, on)]
    require(reclaims[0] == 0, f"it reclaimed for {reclaims[0]} ticks with the hack off")
    require(reclaims[1] > 0, "it never reclaimed with the hack on")
    require(on.metal(0) > off.metal(0) + 50,
            f"metal ended at {on.metal(0):.0f} with the hack and {off.metal(0):.0f} without")
    return f"metal ended at {on.metal(0):.0f} with the hack and {off.metal(0):.0f} without"


@scene("air.off-map-targets", "32", map="Gods of War", side=1, colours=(3, 1), ticks=320,
       about="Flak hits enemy fighters past the map's edge only with the hack.",
       stage="console +nowisee\ngroup f\nplace 1 ARMFIG X+190 Z+40\nplace 1 ARMFIG X+190 Z+80\n"
             "group\nat 2 move f X+900 Z+60\nat 100 place 0 CORFLAK X+600 Z+60\n")
def off_map(off, on):
    edge = 4480

    def hits(run):
        total = 0
        for number in (0, 1):
            trace = run.unit(number)
            total += sum(b.health < a.health and b.x > edge for a, b in zip(trace, trace[1:]))
        return total
    require(hits(off) == 0, f"{hits(off)} hits past the edge with the hack off")
    require(hits(on) > 0, "no hit past the edge with the hack on")
    return f"{hits(on)} hits past the edge with the hack, none without"


@scene("weapons.stacked-aircraft-damage", "6", ticks=240,
       about="A blast on three aircraft in one place misses some, and none with the hack.",
       stage="console +nowisee\ngroup a\nplace 1 CORVALK X+300 Z+150\nplace 1 CORVALK X+300 Z+150\n"
             "place 1 CORVALK X+300 Z+150\ngroup\nplace 0 ARMFLAK X+200 Z+150\n"
             "at 2 patrol a X+300 Z+450\n")
def stacked(off, on):
    def hurt(run):
        full = [run.unit(number)[0].health for number in range(3)]
        ticks = max(len(run.unit(number)) for number in range(3))
        for tick in range(ticks):
            now = [run.unit(n)[tick].health if tick < len(run.unit(n)) else 0 for n in range(3)]
            count = sum(a < b for a, b in zip(now, full))
            if count:
                return count
        return 0
    require(0 < hurt(off) < 3, f"the first blast hurt {hurt(off)} of 3 with the hack off")
    require(hurt(on) == 3, f"the first blast hurt {hurt(on)} of 3 with the hack on")
    return f"the first blast hurt {hurt(off)} of 3 without the hack and all 3 with it"


# Players 0 and 1 are allies; player 2 is their enemy, which a start needs.
ALLIES = {"Player0AllyGroup": 1, "Player1AllyGroup": 1, "Player2Controller": 2,
          "Player2Side": 0, "Player2Color": 2}


@scene("weapons.allied-pass-through", map="Greenhaven", ticks=200,
       preferences=ALLIES,
       about="A tank's shots at the ground fly through an ally's wall of tanks only with the hack.",
       stage="console +nowisee\ngroup g\nplace 0 ARMSTUMP X+60 Z+100 east\ngroup w\n"
             "place 1 CORRAID X+130 Z+80\nplace 1 CORRAID X+130 Z+110\ngroup\n"
             "at 5 attack-ground g X+155 Z+100\n")
def allied_pass_through(off, on):
    hurt = [sum(run.unit(n)[0].health - run.unit(n)[-1].health for n in (1, 2))
            for run in (off, on)]
    require(hurt[0] > 0, "the shots did not hurt the allied tanks with the hack off")
    require(hurt[1] < hurt[0], f"the allied tanks lost {hurt[1]} with the hack, {hurt[0]} without")
    return f"the allied tanks lost {hurt[1]} with the hack and {hurt[0]} without"


@scene("weapons.feature-cover", map="Greenhaven", ticks=200,
       about="Light lasers reach three collectors through a row of trees only with the hack off.",
       stage="console +nowisee\n" + "".join(
           f"group g{i}\nplace 0 ARMLLT X+60 Z+{z} east\n"
           f"group t{i}\nplace 1 ARMSOLAR X+230 Z+{z}\n"
           + "".join(f"feature tree1 X+150 Z+{z + row}\n" for row in (-16, 0, 16))
           for i, z in enumerate((90, 180, 270)))
       + "group\n" + "".join(f"at 5 attack g{i} t{i}\n" for i in range(3)))
def feature_cover(off, on):
    lost = [[run.unit(n)[0].health - run.unit(n)[-1].health for n in (1, 3, 5)]
            for run in (off, on)]
    require(min(lost[0]) > 0, f"the collectors lost {lost[0]} with the hack off")
    require(max(lost[1]) == 0, f"the collectors lost {lost[1]} with the hack on")
    return f"the trees kept all three collectors whole with the hack; they lost {lost[0]} without"


@scene("weapons.projectile-pool", "{shots: 3000}", map="Painted Desert", ticks=260,
       about="Two rocket batteries fill 3.1c's 300 shots, and pass them with the hack.",
       stage="console +nowisee\ngroup a\nformation 0 ARMMERL 220 X+0 Z+60 20 40\n"
             "group b\nformation 1 CORVROC 220 X+0 Z+560 20 40\ngroup\n"
             "at 5 attack-ground a X+1300 Z+300\nat 5 attack-ground b X+1300 Z+800\n")
def projectile_pool(off, on):
    most = [max(int(n) for n in re.findall(r"^tick .* projectiles (\d+)", run.log, re.M))
            for run in (off, on)]
    require(most[0] <= 300, f"{most[0]} shots flew at once with the hack off")
    require(most[1] > 300, f"no more than {most[1]} shots flew at once with the hack on")
    return f"at most {most[1]} shots flew at once with the hack, {most[0]} without"


@scene("weapons.circular-interceptor-coverage", map="Comet Catcher", ticks=10, zoom=1,
       about="The minimap ring of a missile defence shows its whole reach only with the hack.",
       stage="console +nowisee\ngroup g\nplace 0 ARMAMD X+500 Z-700\ngroup\nat 3 select g\n")
def coverage_ring(off, on):
    minimap, field = (0, 0, FIELD_LEFT, 256), None
    moved = off.picture.changed(on.picture, minimap)
    require(moved > 40, f"the ring is the same: {moved} minimap pixels differ")
    require(off.picture.changed(on.picture, field) == 0, "the battlefield differs too")
    return f"the ring moved: {moved} minimap pixels differ, and nothing on the battlefield"


@scene("repair.heal-per-second", ticks=300,
       about="A hurt commander (HealTime 27) regains 27 hit points a second with the hack.",
       stage="group c\nplace 0 ARMCOM X+100 Z+100\nhealth c 30\n")
def heal(off, on):
    gain = [run.unit(0)[-1].health - run.unit(0)[0].health for run in (off, on)]
    require(260 <= gain[1] <= 275, f"it regained {gain[1]} in 10 seconds with the hack")
    require(gain[0] < 60, f"it regained {gain[0]} in 10 seconds without the hack")
    return f"it regained {gain[1]} in 10 seconds with the hack and {gain[0]} without"


@scene("repair.speed", "3", map="Comet Catcher", ticks=500,
       about="A construction kbot repairs a tank three times as fast with the hack at 3.",
       stage="console +atm\ngroup t\nplace 0 ARMBULL X+140 Z+120\nhealth t 20\ngroup b\n"
             "place 0 ARMCK X+90 Z+110\ngroup\nat 5 select b\nat 6 arm repair\nat 7 hover t\n"
             "at 8 press left\n")
def repair_speed(off, on):
    gain = [run.unit(0)[-1].health - run.unit(0)[0].health for run in (off, on)]
    require(gain[0] > 0, "the kbot repaired nothing with the hack off")
    require(2.7 <= gain[1] / gain[0] <= 3.3,
            f"it repaired {gain[1]} with the hack and {gain[0]} without")
    return f"it repaired {gain[1]} with the hack and {gain[0]} without"


@scene("intel.nanoframes-give-no-sight", map="Lake Shore", colours=(7, 1), ticks=320,
       camera=(-100, -60),
       about="A tower under construction shows the land around it only with the hack off.",
       stage="console +atm\nplace 0 ARMCK X+60 Z+90\nbuild ARMRAD 60 60\nplace 0 ARMCK X+90 Z+60\n"
             "build ARMGUARD 120 0\n")
def nanoframe_sight(off, on):
    black = [run.picture.count(lambda r, g, b: r + g + b == 0) for run in (off, on)]
    require(black[1] > black[0] + 2000,
            f"{black[1]} pixels are unseen with the hack and {black[0]} without")
    return f"{black[1] - black[0]} more pixels of the picture are unseen with the hack"


@scene("orders.ground-guards-aircraft", map="Comet Catcher", side=1, colours=(5, 1), ticks=120,
       about="A tank told to guard an aircraft keeps the order only with the hack.",
       stage="group air\nplace 0 CORHURC X+120 Z+60\ngroup gnd\nplace 0 CORGOL X+110 Z+190\ngroup\n"
             "at 3 select gnd\nat 4 arm guard\nat 5 hover air\nat 6 press left\n")
def guard_aircraft(off, on):
    orders = [run.unit(1)[-1].order for run in (off, on)]
    require(orders[0] != GUARD, "the tank guards with the hack off")
    require(orders[1] == GUARD, f"the tank has order {orders[1]}, not guard, with the hack on")
    return "the tank guards the aircraft with the hack, and drops the order without"


# Two air transports and two kbots, each kbot nearer to one of the transports.
TRANSPORTS = ("group t\nplace 0 ARMATLAS X+100 Z+100\nplace 0 ARMATLAS X+420 Z+100\n"
              "group a\nplace 0 ARMPW X+140 Z+190\ngroup b\nplace 0 ARMPW X+380 Z+190\ngroup\n"
              "at 5 select t\n")


@scene("orders.group-transport", map="Comet Catcher", side=0, ticks=400,
       about="Two selected transports load the two clicked kbots, one each, only with the hack.",
       stage=TRANSPORTS + "at 6 arm load\nat 7 hover a\nat 8 press left\n"
             "at 10 arm load\nat 11 hover b\nat 12 press left\n")
def group_transport(off, on):
    carried = [sum(run.unit(kbot)[-1].order == CARRIED for kbot in (2, 3)) for run in (off, on)]
    require(carried == [1, 2], f"{carried[1]} kbots are aboard with the hack, {carried[0]} without")
    return "both kbots are aboard with the hack, one without"


@scene("transport.single-pickup-claim", map="Comet Catcher", side=0, ticks=400,
       about="Of two transports sent for one kbot, the second gives up only with the hack.",
       stage=TRANSPORTS + "at 6 arm load\nat 7 hover a\nat 8 press left\n")
def single_pickup_claim(off, on):
    def late(run):
        """The ticks the transports spent on the pickup while the kbot was aboard."""
        aboard = {unit.tick for unit in run.unit(2) if unit.order == CARRIED}
        return sum(unit.order == AIR_PICKUP and unit.tick in aboard for unit in run.unit(1))
    require(late(on) <= 2, f"the second transport kept its order for {late(on)} ticks")
    require(late(off) > 30, f"it dropped it after {late(off)} ticks with the hack off")
    return f"it kept its order for {late(on)} ticks with the hack and {late(off)} without"


@scene("transport.hover-on-stop", map="Comet Catcher", side=0, ticks=700,
       about="A transport told to stop with a kbot aboard stays in the air only with the hack.",
       stage="group t\nplace 0 ARMATLAS X+100 Z+100\ngroup a\nplace 0 ARMPW X+140 Z+190\n"
             "group\nat 5 select t\nat 6 arm load\nat 7 hover a\nat 8 press left\n"
             "at 300 move t X+300 Z+200\nat 340 key S\n")
def hover_on_stop(off, on):
    fell = [run.unit(0)[-1].y for run in (off, on)]
    require(all(run.unit(1)[-1].order == CARRIED for run in (off, on)), "the kbot is not aboard")
    require(fell[1] > fell[0] + 20, f"it ends at height {fell[1]:.0f}, {fell[0]:.0f} without")
    return f"it ends at height {fell[1]:.0f} with the hack and {fell[0]:.0f} without"


def load_set_down_load(player):
    # A Valkyrie has room for one.
    player.place("CORVALK", 560, 260)
    player.place("CORAK", 700, 200)
    player.place("CORAK", 700, 420)
    player.click(560, 260)
    player.press_control("CORLOAD")
    player.click(700, 200)
    player.wait(300)
    player.key("shift", True)
    player.press_control("CORUNLOAD")
    player.click(900, 300)
    player.press_control("CORLOAD")
    player.click(700, 420)
    player.key("shift", False)
    player.wait(700)


@scene("transport.projected-capacity", map="Painted Desert", side=1, live=load_set_down_load,
       about="A full transport takes a queued load behind an unload only with the hack.")
def projected_capacity(off, on):
    def aboard(run):
        kbots = [trace for _, trace in sorted(run.units.items())
                 if trace[0].owner == 0 and trace[0].tick > 1][1:3]
        return [any(unit.order == CARRIED for unit in kbot) for kbot in kbots]
    require(aboard(off) == [True, False], f"aboard with the hack off: {aboard(off)}")
    require(aboard(on) == [True, True], f"aboard with the hack on: {aboard(on)}")
    return "the second kbot is picked up with the hack only"


@scene("orders.factory-prequeue", map="Slated Fate", side=1, colours=(9, 1), ticks=236, zoom=2,
       camera=(20, 0),
       about="A click selects a kbot lab under construction only with the hack.",
       stage="console +nowisee\nconsole +atm\nplace 0 CORCK X+90 Z+90\nbuild CORLAB 110 0\n"
             "group k\nplace 0 CORAK X+90 Z+190\ngroup\nat 200 select k\nat 201 pointer 651 200\n"
             "at 203 press left\n")
def factory_prequeue(off, on):
    pressed = [re.search(r"^stage: press left: (.*)$", run.log, re.M)[1] for run in (off, on)]
    require("Kbot Lab" not in pressed[0], f"the click gave {pressed[0]} with the hack off")
    require("Kbot Lab" in pressed[1], f"the click gave {pressed[1]} with the hack on")
    return f"the click gave {pressed[1]} with the hack and {pressed[0]} without"


@scene("orders.factory-standing-orders", map="Slated Fate", side=1, colours=(9, 1), ticks=1900,
       about="A Storm built by a captured kbot lab fires at a laser tower only with the hack.",
       stage="group c\nplace 0 CORCOM X+90 Z+130\ngroup l\nplace 1 CORLAB X+230 Z+130\ngroup\n"
             "at 5 select c\nat 6 arm capture\nat 7 hover l\nat 8 press left\n"
             "at 472 pointer 770 430\nat 474 press left\nat 480 pointer 62 500\n"
             "at 482 press left\nat 1600 pointer 764 545\nat 1602 press left\n"
             "at 1608 pointer 62 282\nat 1610 press left\nat 1650 place 1 ARMLLT X+330 Z+460\n")
def factory_standing_orders(off, on):
    towers = [[unit.health for unit in run.unit(2)] for run in (off, on)]
    hurt = [health[0] - min(health) for health in towers]
    require(hurt[0] == 0, f"the tower lost {hurt[0]} health with the hack off")
    require(hurt[1] > 0, "the tower was not fired at with the hack on")
    return f"the tower lost {hurt[1]} health with the hack and none without"


@scene("orders.factory-repeat", map="Slated Fate", side=1, colours=(9, 1), ticks=1700,
       about="With Repeat on, a kbot lab goes on past the one A.K. in its queue.",
       stage="group k\nplace 0 CORLAB X+230 Z+130\nqueue CORAK 1\ngroup\nat 5 select k\n"
             "at 7 pointer 62 282\nat 9 press left\nat 12 pointer 56 508\nat 14 press left\n")
def factory_repeat(off, on):
    def built(run):
        lab = run.units[run.placed[0]][0]
        return sum(1 for slot, seen in run.units.items()
                   if slot != run.placed[0] and seen[0].owner == lab.owner and seen[0].tick > 1)
    counts = built(off), built(on)
    require(counts[0] == 1, f"the lab started {counts[0]} units with the hack off")
    require(counts[1] > 2, f"the lab started only {counts[1]} units with the hack on")
    return f"the lab started {counts[1]} units with the hack and {counts[0]} without"


# Where the second player starts on Greenhaven, on a 1280x960 window's minimap.
ALLY_ON_MINIMAP = (230, 242)


@scene("economy.metal-maker-auto-stop", ticks=390, zoom=2, camera=(20, -40),
       about="Three metal makers rest while the metal store is full; one switched off stays off.",
       stage="place 0 ARMMAKR X+150 Z+60\nplace 0 ARMMAKR X+210 Z+60\n"
             "place 0 ARMMAKR X+150 Z+120\ngroup h\nplace 0 ARMMAKR X+210 Z+120\ngroup\n"
             "at 120 deactivate h\nat 300 console +nometal\n")
def metal_maker_auto_stop(off, on):
    def energy(run, tick):
        """The energy stored at a tick and what was used in the second before it."""
        line = next(line for line in run.economy(0) if line[0] == tick)
        return line[5], line[8]
    kept, used = (tuple(energy(run, 270)[i] for run in (off, on)) for i in (0, 1))
    require(used[0] > 0 and kept[0] < 100,
            f"with the hack off {kept[0]:.0f} energy was left and {used[0]:.0f} was in use")
    require(used[1] == 0 and kept[1] == 1000,
            f"with the hack {kept[1]:.0f} energy was left and {used[1]:.0f} was in use")
    # Spending the metal starts the three again, not the one switched off.
    again = energy(on, 360)[1]
    require(again == 180, f"{again:.0f} energy was in use once the store had room")
    return (f"on a full store {kept[1]:.0f} energy was left with the hack and {kept[0]:.0f} "
            f"without; with room, {again:.0f} a second went to three makers")


@scene("sharing.give-commands", ticks=60, preferences=ALLIES,
       about="+givemetal sends an ally metal by name only with the hack.",
       stage="place 1 CORMSTOR X+200 Z+120\nat 5 console +givemetal Core 250\n")
def give(off, on):
    sent = off.metal(0) - on.metal(0)
    require(240 <= sent <= 260, f"{sent:.0f} metal left the player")
    return f"{sent:.0f} metal left the player with the hack, and none without"


def look_at_ally(player):
    player.say("+nowisee")
    player.select_commander()
    player.look_at(*ALLY_ON_MINIMAP)
    player.move(1000, 800)
    # The ally's commander is given its first building from about tick 280.
    player.wait(max(1, 330 - player.tick()))
    player.key("shift", True)
    player.wait(20)
    player.keep_picture()
    player.key("shift", False)


def is_purple(r, g, b):
    return r > 60 and b > 60 and g < r * 0.6 and g < b * 0.6


@scene("ui.allied-build-queues", preferences=ALLIES, live=look_at_ally,
       about="With Shift held an ally's queued building is outlined in purple only with the hack.")
def allied_queues(off, on):
    purple = [run.picture.count(is_purple) for run in (off, on)]
    require(purple[1] > purple[0] + 100,
            f"{purple[1]} purple pixels with the hack and {purple[0]} without")
    return f"{purple[1]} purple pixels with the hack and {purple[0]} without"


@scene("ui.health-bar-colours", ticks=30, zoom=2, camera=(20, 60),
       about="Bars at 90, 70, 50, 30 and 12% show five colours with the hack and three without.",
       stage="console +nowisee\n" + "".join(
           f"group g{share}\nplace 0 {unit} X{60 + i * 62:+d} Z+150 south\n"
           f"health g{share} {share}\n"
           for i, (share, unit) in enumerate(((90, "ARMBULL"), (70, "CORREAP"), (50, "ARMSTUMP"),
                                              (30, "CORRAID"), (12, "ARMZEUS")))) + "key `\n")
def health_bars(off, on):
    five = ((83, 223, 79), (171, 231, 127), (247, 227, 103), (255, 131, 0), (255, 0, 0))
    seen = [[run.picture.count(lambda r, g, b, c=colour: (r, g, b) == c) for colour in five]
            for run in (off, on)]
    require(min(seen[1]) > 0, f"the five colours cover {seen[1]} pixels with the hack")
    require(seen[0][1] == 0 and seen[0][3] == 0, f"they cover {seen[0]} pixels without it")
    return f"the five colours cover {seen[1]} pixels with the hack and {seen[0]} without"


@scene("ui.unit-counters", map="Metal Heck", side=1, colours=(4, 1), ticks=60, zoom=2,
       camera=(40, 0), about="A silo with rounds queued shows its count only with the hack.",
       stage="console +nowisee\nconsole +atm\nplace 0 CORSILO X+120 Z+90\nstockpile 3\nkey `\n")
def unit_counters(off, on):
    changed = off.picture.changed(on.picture)
    require(40 < changed < 2000, f"{changed} pixels of the battlefield differ")
    return f"{changed} pixels over the silo's bar differ"


def same_battle(off, on):
    """Requires that every unit did the same at every tick of both runs."""
    require(off.units == on.units, "the units did not do the same in both runs")


@scene("ui.reload-bars", map="Metal Heck", ticks=75, zoom=2, camera=(20, 0),
       # 3.1c's weapons hold no key of their own for it, so one they do hold marks them.
       data_keys="  weapon: {turret: weapons.reload-bar}\n",
       about="Marked weapons show their reload under the health bar only with the hack.",
       stage="console +nowisee\ngroup a\nplace 0 ARMMART X+90 Z+100 south\ngroup\n"
             "place 0 ARMMART X+190 Z+100 south\nat 5 attack-ground a X+90 Z+500\nkey `\n")
def reload_bars(off, on):
    same_battle(off, on)
    changed = off.picture.changed(on.picture)
    require(300 < changed < 4000, f"{changed} pixels of the battlefield differ")
    return f"the same battle, and {changed} pixels of bars differ"


@scene("ui.self-destruct-countdown", map="Metal Heck", ticks=70, zoom=2, camera=(20, 0),
       about="A unit told to destroy itself shows its count as a number only with the hack.",
       stage="console +nowisee\ngroup d\nplace 0 ARMBULL X+120 Z+90 south\ngroup\n"
             "at 5 self-destruct d\n")
def self_destruct_countdown(off, on):
    same_battle(off, on)
    changed = off.picture.changed(on.picture)
    require(5 < changed < 400, f"{changed} pixels of the battlefield differ")
    return f"the same battle, and {changed} pixels over the unit differ"


@scene("ui.shading-floor", map="Lava Run", ticks=30, zoom=3, camera=(20, 20),
       about="The darkest corners of shaded models are lighter with the hack.",
       stage="console +nowisee\nplace 0 ARMFUS X+70 Z+110\nplace 1 CORGOL X+130 Z+110 west\n"
             "place 0 ARMMAKR X+190 Z+110\nplace 1 CORMAKR X+250 Z+110\n")
def shading_floor(off, on):
    dark = [run.picture.count(lambda r, g, b: r + g + b < 24) for run in (off, on)]
    require(dark[1] < dark[0], f"{dark[1]} dark pixels with the hack, {dark[0]} without")
    return f"{dark[0] - dark[1]} fewer dark pixels with the hack"


def is_green(r, g, b):
    return g > 60 and g > r * 1.5 and g > b * 1.5


@scene("ui.team-coloured-nanolathe", "{stream-7: [208, 209], frame-7: [208, 208, 208, 208, 209, "
       "209, 209, 209, 210, 210, 210, 210, 211, 211, 211, 211]}", map="Full Moon", colours=(6, 8),
       ticks=200, zoom=2, camera=(50, 0),
       about="A nanolathe stream and an unfinished unit are green only with the hack off.",
       stage="console +nowisee\nconsole +atm\nplace 0 ARMCK X+90 Z+60\nbuild ARMVP 90 0\n")
def nanolathe(off, on):
    green = [run.picture.count(is_green) for run in (off, on)]
    require(green[0] > 100, f"only {green[0]} green pixels with the hack off")
    require(green[1] < green[0] / 10, f"{green[1]} green pixels with the hack, {green[0]} without")
    return f"{green[1]} green pixels with the hack and {green[0]} without"


@scene("ui.aircraft-repair-spray", map="Ring Atoll", side=1, colours=(8, 1), ticks=210, zoom=2,
       camera=(20, 0),
       about="An aircraft repairing with no energy sprays nothing with the hack.",
       stage="console +nowisee\nplace 0 CORSILO X+20 Z+260\nstockpile 9\n"
             "place 0 CORSILO X+90 Z+280\nstockpile 9\ngroup t\nplace 0 CORGOL X+190 Z+120\ngroup\n"
             "health t 20\ngroup a\n"
             "place 0 CORCA X+120 Z+60\ngroup\nat 30 select a\nat 31 arm repair\nat 32 hover t\n"
             "at 33 press left\n")
def repair_spray(off, on):
    changed = off.picture.changed(on.picture)
    require(changed > 10, f"the pictures are alike: {changed} pixels differ")
    health = [run.unit(2)[-1].health for run in (off, on)]
    require(health[0] == health[1], f"the repair itself differs: {health}")
    return f"{changed} pixels of spray are gone with the hack, and the repair went as far"


@scene("ui.chat-layout", "{anchor: bottom-center, grow-up: true}", ticks=20,
       about="Chat shows at the top left, and near the foot of the battlefield with the hack.",
       stage="console +nowisee\nconsole hello from the west\nconsole attack at dawn\n")
def chat_layout(off, on):
    middle = SIZE[1] // 2
    top = off.picture.changed(on.picture, (FIELD_LEFT, FIELD_TOP, SIZE[0], middle))
    foot = off.picture.changed(on.picture, (SIZE[0] // 2, middle, SIZE[0], SIZE[1] - 64))
    require(top > 200 and foot > 200, f"{top} pixels differ at the top and {foot} at the foot")
    return f"the lines left the top ({top} pixels) for the foot ({foot} pixels)"


@scene("ui.player-mute", ticks=20,
       about="The line .mute is answered on this machine with the hack, and is chat without.",
       stage="console +nowisee\nconsole .mute Core\n")
def player_mute(off, on):
    changed = off.picture.changed(on.picture, (FIELD_LEFT, FIELD_TOP, SIZE[0], 200))
    require(changed > 100, f"the message log is the same: {changed} pixels differ")
    return f"the message log answers with the hack: {changed} pixels differ"


def grid(player):
    player.say("+atm")
    player.select_commander()
    player.press_control("CORSOLAR")
    player.key("x", True)
    # Open ground above the commander, who stands in the middle of the view.
    player.click(776, 330)
    player.key("alt", True)
    for x, y in ((796, 350), (856, 420)):
        player.move(x, y)
        player.wait(3)
    player.click(856, 420)
    player.key("alt", False)
    player.key("x", False)
    player.wait(1650)


@scene("ui.grid-build", keys="  ui.build-tools: true\n", map="Slated Fate", side=1, live=grid,
       about="The line key and a drag with Alt held lay a line, or a grid with the hack.")
def grid_build(off, on):
    def sites(run):
        """The columns and rows the player's buildings stand in, and how many there are."""
        built = [trace[0] for slot, trace in sorted(run.units.items()) if trace[0].owner == 0][1:]
        return len({unit.x for unit in built}), len({unit.z for unit in built}), len(built)
    require(sites(off)[2] == 2, f"the drag laid {sites(off)[2]} buildings with the hack off")
    require(sites(on) == (2, 2, 4), f"columns, rows and buildings are {sites(on)} with the hack")
    return "the same drag laid 4 buildings, 2 by 2, with the hack and 2 without"


def better_extractor(player):
    player.say("+atm")
    player.place("ARMMEX", 700, 300)
    player.place("ARMACK", 560, 460)
    player.click(560, 460)
    for _ in range(4):
        if "ARMMOHO" in player.controls():
            break
        player.press_control("ARMNEXT")
    player.press_control("ARMMOHO")
    for x, y in ((560, 420), (620, 370), (700, 300)):
        player.move(x, y)
        player.wait(3)
    player.click(700, 300)
    player.wait(1000)


@scene("ui.extractor-upgrade", map="Crystal Maze", colours=(2, 1), live=better_extractor,
       about="A better extractor placed over an old one replaces it only with the hack.")
def extractor(off, on):
    def kinds(run):
        """The types that stood in the old extractor's unit slot; a new unit reuses it."""
        first = min(slot for slot, trace in run.units.items()
                    if trace[0].owner == 0 and trace[0].tick > 1)
        return len({unit.kind for unit in run.units[first]})
    require(kinds(off) == 1, "the old extractor made way with the hack off")
    require(kinds(on) == 2, "the better extractor did not take the old one's place")
    return "the better extractor took the old one's place with the hack only"


def drawn_line(player):
    for i in range(6):
        player.place("ARMFAV", 560 + i % 3 * 60, 190 + i // 3 * 60)
    player.drag((535, 160), (760, 300))
    player.key("alt", True)
    player.drag((420, 480), (760, 640), (1100, 480))
    player.key("alt", False)
    player.wait(300)


@scene("ui.move-formations", map="Painted Desert", colours=(2, 1), live=drawn_line,
       about="Alt and a drawn line spread the selected units along it only with the hack.")
def formation(off, on):
    def spread(run):
        ends = [trace[-1] for trace in run.units.values()
                if trace[0].owner == 0 and trace[0].tick > 1]
        return max(unit.x for unit in ends) - min(unit.x for unit in ends)
    require(spread(on) > 500, f"the units end {spread(on):.0f} pixels apart with the hack")
    require(spread(off) < 300, f"the units end {spread(off):.0f} pixels apart without it")
    return (f"the units end {spread(on):.0f} pixels apart with the hack and "
            f"{spread(off):.0f} without")


def click_the_ground(player):
    # Open ground beside the commander, who stands in the middle of the view.
    player.click(900, 420)
    player.wait(150)


@scene("ui.select-commander-at-start", map="Slated Fate", side=1, live=click_the_ground,
       about="The first click on the ground walks the commander only with the hack.")
def select_commander(off, on):
    def walked(run):
        """How far the player's commander went, in map pixels."""
        trace = next(trace for _, trace in sorted(run.units.items()) if trace[0].owner == 0)
        return abs(trace[-1].x - trace[0].x) + abs(trace[-1].z - trace[0].z)
    require(walked(off) == 0, f"it walked {walked(off):.0f} pixels with the hack off")
    require(walked(on) > 30, f"it walked {walked(on):.0f} pixels with the hack on")
    return f"it walked {walked(on):.0f} pixels with the hack and stood still without"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("hacks", nargs="*", metavar="HACK", help="hack ids; all when left out")
    parser.add_argument("--native", type=Path, help="the game's executable")
    parser.add_argument("--game-dir", type=Path, help="a Total Annihilation 3.1c folder")
    parser.add_argument("--list", action="store_true", help="list the scenes and stop")
    parser.add_argument("--json", action="store_true", help="print the results as one JSON object")
    parser.add_argument("--jobs", type=int, default=3, help="scenes played at once (3)")
    parser.add_argument("--keep", type=Path, help="keep every run's files in this new folder")
    parser.add_argument("--scratch-root", type=Path, help="where the runs' files go")
    arguments = parser.parse_args()
    unknown = [name for name in arguments.hacks if name not in SCENES]
    if unknown:
        parser.error("no scene for " + ", ".join(
            name + (f" (ctest {UNIT_TESTED[name]})" if name in UNIT_TESTED else "")
            for name in unknown) + "; --list names them")
    chosen = [SCENES[name] for name in arguments.hacks or sorted(SCENES)]
    if arguments.list:
        if arguments.json:
            print(json.dumps({"scenes": [{"hack": s.hack, "value": s.value, "about": s.about}
                                         for s in chosen], "unit_tested": UNIT_TESTED}, indent=1))
        else:
            for one in chosen:
                print(f"{one.hack}: {one.value}\n    {one.about}")
            for hack, tests in UNIT_TESTED.items():
                print(f"{hack}: no scene; ctest {tests}")
        return 0
    if not arguments.native or not arguments.game_dir:
        parser.error("--native and --game-dir are needed to play the scenes")
    arguments.native, arguments.game_dir = (path.absolute() for path in
                                            (arguments.native, arguments.game_dir))
    if arguments.scratch_root:
        arguments.scratch_root.mkdir(parents=True, exist_ok=True)
    if arguments.keep:
        arguments.keep.mkdir(parents=True)
    with tempfile.TemporaryDirectory(dir=arguments.scratch_root) as scratch:
        root = arguments.keep.absolute() if arguments.keep else Path(scratch)
        with concurrent.futures.ThreadPoolExecutor(max(1, arguments.jobs)) as pool:
            results = []
            for outcome in pool.map(lambda one: check(arguments, one, root), chosen):
                results.append(outcome)
                if not arguments.json:
                    print(f"{'pass' if outcome['passed'] else 'FAIL'}  {outcome['hack']}: "
                          f"{outcome['seen']} ({outcome['seconds']} s)", flush=True)
    failed = [outcome["hack"] for outcome in results if not outcome["passed"]]
    if arguments.json:
        print(json.dumps({"passed": not failed, "failed": failed, "results": results}, indent=1))
    else:
        print(f"hack checks: {len(results) - len(failed)} of {len(results)} passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
