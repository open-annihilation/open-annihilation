#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The view's standard hacks, off and on, in Kingdoms.

- start: a skirmish opens with nothing selected. With Select Commander at Start
  on, from a mod's profile and from the player's own changes alike, it opens
  with the monarch selected.
- mission: chapter 8 of the Book of Darien, whose hero is a monarch, opens the
  same way. Chapter 1 has none and opens with nothing selected.
- load: a loaded battle keeps the selection its save holds, none here.
- recording: someone who watches a recording has no units, so nothing is
  selected there, and the same battle plays.
- network: the host has both hacks on and the guest neither. The host's monarch
  alone is selected, and the match plays on: each player may choose for themselves.
- countdown: a unit that destroys itself counts down without a number. With
  Self-Destruct Countdown on the number stands over it, and the battle that is
  played is the same one, tick for tick.
- megamap: Tab opens the full map, drawn from the map's ground with the hack on.
  With Mouse wheel zoom off the wheel opens it too, and only with the hack on.
- health: a tower being raised is badly hurt. Its bar has another colour with
  Five-Colour Health Bars on.
- whiteboard: with the backslash key held a drag draws a line, the middle
  button a dot and a double-click a text. Off, the same input draws nothing.

- chat: a typed line stands at the foot of the battlefield with Chat Layout on.
- resources: an allied computer player's mana is listed with Resource Panel on.
- mute: .mute is answered here with Player Mute on, and sent as chat without it.

These leave the battle that is played the same one, tick for tick.

- speed: .syncon 0 5 stops the minus key at normal speed with Game Speed Range on.
- names: the room names its computer player after the player with AI Player Names.
- starts: two teams of two, each at every second start with Team Start Positions.

An override counts only while Developer Mode is on.
"""

from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import sys
import tempfile
import time

from battle_steps import check, click, darien_steps, key, native_offline, scrolled, typed
import check_native_lan_captures as lan
import kingdoms_lan
from check_native_key_families import held
from check_native_openings import DARIEN, installation
from check_native_skirmish import fixed_start

INSTALLED = os.environ.get("OA_KINGDOMS_GAME_DIR", "")
COUNTDOWN, SELECTION = "ui.self-destruct-countdown", "ui.select-commander-at-start"
MEGAMAP, HEALTH, WHITEBOARD = "ui.megamap", "ui.health-bar-colours", "ui.whiteboard"
CHAT, MUTE = "ui.chat-layout", "ui.player-mute"
SPEED, NAMES = "console.game-speed-range", "setup.ai-player-name-format"
STARTS = "setup.team-start-positions"
RESOURCES = "ui.resource-panel"
WHEEL = "open-annihilation.wheel-zoom"
BARS = "VisualOptions\\DisplayDamageBars"
DEVELOPER = "open-annihilation.kingdoms.developer-mode"
OVERRIDES = "open-annihilation.hack-overrides.tak-30bb"
SELECTED = "The battle opens with the monarch selected at tick "
PROFILE = """oamod: 1
id: view-hacks
name: View Hacks
version: "1"
requires: {{base: tak-30bb, catalogue: 1}}
author: {{name: unknown}}
packaging: {{revision: 1, date: 2026-12-27, packager: Open Annihilation}}
hacks: {{{hack}: true}}
"""
NETWORK_SECONDS = 5
# Long enough for a tower to stand just over a quarter raised.
HEALTH_FRAMES = 330
# Where the picture may differ: the monarch and the number over it at 640x480.
AROUND = (200, 120, 312, 260)


def overridden(hack, developer=1):
    """The preferences of a player who turned a hack on in Settings."""
    return {DEVELOPER: developer, OVERRIDES: '{"%s":true}' % hack}


def played(command, name, steps, hack=None, preferences=None, **options):
    """Play the steps, with a mod whose profile turns the hack on when one is named."""
    pictures = []
    with tempfile.TemporaryDirectory(prefix="oa-view-hacks-") as folder:
        extra = ["--trace-digest", str(Path(folder) / "battle.oat")]
        if hack:
            mod = Path(folder) / "mod"
            mod.mkdir()
            (mod / "oamod.yaml").write_text(PROFILE.format(hack=hack), encoding="utf-8")
            extra += ["--mod-dir", str(mod)]
        report = check(command, name, steps, None, snapshot=True, preferences=preferences,
                       pictures=pictures, extra=extra, timeout=240, **options)
        trace = (Path(folder) / "battle.oat").read_bytes()
    return report, pictures[0], trace


def differing(name, one, other):
    """The box around every pixel that differs between two pictures."""
    columns, rows = map(int, one.split(maxsplit=3)[1:3])
    size = columns * rows * 3
    if len(one) != len(other):
        sys.exit(f"{name}: the pictures have different sizes")
    a, b = one[-size:], other[-size:]
    places = {at // 3 for at in range(size) if a[at] != b[at]}
    if not places:
        return None
    across, down = [at % columns for at in places], [at // columns for at in places]
    return min(across), min(down), max(across), max(down)


def compare(name, runs):
    """Play each named run at once and return what they gave."""
    with ThreadPoolExecutor(4) as pool:
        futures = {key: pool.submit(played, *run[0], **run[1]) for key, run in runs.items()}
        return {key: future.result() for key, future in futures.items()}


def opening(command, name, steps):
    """Off and unheard overrides select nothing; a profile and an override select the monarch."""
    runs = compare(name, {
        "off": ((command, f"{name}, off", steps), dict(without=(SELECTED,))),
        "developer mode off": ((command, f"{name}, Developer Mode off", steps),
                               dict(preferences=overridden(SELECTION, 0), without=(SELECTED,))),
        "profile": ((command, f"{name}, profile", steps, SELECTION), dict(ordered=(SELECTED,))),
        "override": ((command, f"{name}, override", steps),
                     dict(preferences=overridden(SELECTION), ordered=(SELECTED,))),
    })
    off, unheard, profile, override = (runs[key][1] for key in runs)
    if off != unheard:
        sys.exit(f"{name}: an override changed the picture with Developer Mode off")
    if profile != override:
        sys.exit(f"{name}: a profile and an override gave different pictures")
    if differing(name, off, profile) is None:
        sys.exit(f"{name}: the selected monarch does not show")
    print(f"{name}: nothing selected off, the monarch on")


def mission(command):
    """The campaign's installation has one player, whose progress names the chapter."""
    steps = darien_steps() + [key(13, 40)] + [None] * 4
    for chapter, monarch in (("takmission08_dh", True), ("takmission01_mt", False)):
        with tempfile.TemporaryDirectory(prefix="oa-view-hacks-game-") as folder:
            os.environ["OA_KINGDOMS_GAME_DIR"] = str(
                installation(Path(folder), {"Walk": chapter}, DARIEN))
            if monarch:
                opening(command, chapter, steps)
            else:
                played(command, chapter, steps, SELECTION, ordered=(f"missions/{chapter}",),
                       without=(SELECTED,))
                print(f"{chapter}: no monarch, nothing selected")
        os.environ["OA_KINGDOMS_GAME_DIR"] = INSTALLED


def load(command):
    """The hack selects once, as the battle starts, and not again as its save is loaded."""
    ctrl = key(1073742048, 224)
    steps = fixed_start() + [
        None, key(27, 41), None, held(ctrl, key(115, 22)), key(102, 9), key(13, 40), None,
        held(ctrl, key(108, 15)), key(13, 40)] + [None] * 6
    escape = {"open-annihilation.escape-opens-menu": 1}
    report, *_ = played(command, "load", steps, preferences=dict(overridden(SELECTION), **escape),
                        ordered=(SELECTED, "Escape cleared the selection at tick ",
                                 "Saved battle to ", "Restored chapter at tick "))
    if report.count(SELECTED) != 1:
        sys.exit(f"load: the loaded battle selected the monarch again\n{report}")
    print("load: the loaded battle kept its save's empty selection")


def recording(command):
    """A recorded skirmish, watched with the hack off and on."""
    with tempfile.TemporaryDirectory(prefix="oa-view-hacks-") as folder:
        replay = Path(folder) / "battle.tkd"
        check(command, "recorded", fixed_start() + [None] * 60, None,
              extra=["--net-record", str(replay)])
        watched = [None] * 60
        runs = {}
        for name, preferences in (("off", None), ("on", overridden(SELECTION))):
            pictures = []
            report = check(command, f"watched, {name}", watched, None, snapshot=True,
                           preferences=preferences, pictures=pictures, without=(SELECTED,),
                           ordered=("Recorded battle at tick ",),
                           extra=["--play-demo", str(replay)])
            runs[name] = report, pictures[0]
        if runs["off"] != runs["on"]:
            sys.exit("recording: the two watches differ")
    print("recording: nothing is selected, and the same battle plays")


def network(command):
    """One match whose players differ in the two hacks."""
    with tempfile.TemporaryDirectory(prefix="oa-view-hacks-") as folder:
        profile = native_offline.ensure(Path(folder) / "both.conf")
        both = '{"%s":true,"%s":true}' % (COUNTDOWN, SELECTION)
        with profile.open("a", encoding="utf-8") as file:
            for option, value in {DEVELOPER: "1", OVERRIDES: both}.items():
                print(json.dumps(option), json.dumps(value), file=file)
        since = []

        def played_on(*paths):
            """Whether both games have been in the battle for a while; neither may stop."""
            if all(lan.PLAYING.search(lan.text_of(path)) for path in paths) and not since:
                since.append(time.monotonic())
            return bool(since) and time.monotonic() - since[0] > NETWORK_SECONDS

        problem, paths = lan.battle(command, Path(folder), 0, played_on,
                                    arguments=(["--preferences-file", str(profile)], ()))
        if problem:
            kingdoms_lan.fail(problem, paths)
        selected = [SELECTED in lan.text_of(path) for path in paths]
        if selected != [True, False]:
            kingdoms_lan.fail(f"the monarch is selected for host and guest: {selected}", paths)
    print("network: the host's monarch is selected, the guest's is not, and the match plays on")


def countdown(command):
    """The number stands over the unit alone and leaves the battle as it was."""
    ctrl = key(1073742048, 224)
    steps = fixed_start() + [click(256, 185), None, held(ctrl, key(100, 7))] + [None] * 45
    facts = dict(ordered=("SelfDestruct for 1 selected at tick ",))
    runs = compare("countdown", {
        "off": ((command, "countdown, off", steps), facts),
        "profile": ((command, "countdown, profile", steps, COUNTDOWN), facts),
        "override": ((command, "countdown, override", steps),
                     dict(facts, preferences=overridden(COUNTDOWN))),
    })
    off, profile, override = (runs[key] for key in runs)
    if profile[1] != override[1]:
        sys.exit("countdown: a profile and an override gave different pictures")
    box = differing("countdown", off[1], profile[1])
    if box is None:
        sys.exit("countdown: no number shows")
    if box[0] < AROUND[0] or box[1] < AROUND[1] or box[2] > AROUND[2] or box[3] > AROUND[3]:
        sys.exit(f"countdown: the picture differs at {box}, away from the unit")
    if box[2] - box[0] > 16 or box[3] - box[1] > 16:
        sys.exit(f"countdown: the number covers {box}")
    if not off[2] or off[2] != profile[2] or off[2] != override[2]:
        sys.exit("countdown: the battle was not the same with the number")
    print(f"countdown: no number off, one at {box} on, the same battle")


def same_battle(name, steps, hack, off_facts=(), on_facts=(), command=(), preferences=None):
    """Plays the steps off, by a profile and by an override; the battle must be the same one.

    Gives the picture without the hack and the one with it.
    """
    chosen = dict(preferences or {})
    runs = compare(name, {
        "off": ((command, f"{name}, off", steps),
                dict(preferences=chosen, ordered=off_facts, without=[
                    fact for fact in on_facts if fact not in off_facts])),
        "profile": ((command, f"{name}, profile", steps, hack),
                    dict(preferences=chosen, ordered=on_facts)),
        "override": ((command, f"{name}, override", steps),
                     dict(preferences=dict(chosen, **overridden(hack)), ordered=on_facts)),
    })
    off, profile, override = (runs[key] for key in runs)
    if profile[1] != override[1]:
        sys.exit(f"{name}: a profile and an override gave different pictures")
    if not off[2] or off[2] != profile[2] or off[2] != override[2]:
        sys.exit(f"{name}: the battle was not the same with the hack")
    return off[1], profile[1]


def megamap(command):
    """The full map, opened by Tab and by the wheel."""
    full = "Full map on at tick "
    opened = fixed_start() + [None, key(9, 43)] + [None] * 4
    off, on = same_battle("megamap, Tab", opened, MEGAMAP, (full,), (full,), command)
    box = differing("megamap", off, on)
    if box is None:
        sys.exit("megamap: the full map is the game's own with the hack on")
    wheel = fixed_start() + [None, scrolled(300, 200, -1)] + [None] * 4
    off, on = same_battle("megamap, wheel", wheel, MEGAMAP, (), (full,), command, {WHEEL: 0})
    if differing("megamap", off, on) is None:
        sys.exit("megamap: the wheel did not show the full map")
    same_battle("megamap, wheel zoom", wheel, MEGAMAP, (), (), command, {WHEEL: 1})
    print(f"megamap: the map redrawn in {box}, opened by Tab and the wheel, the same battle")


def health(command):
    """A tower being raised, its bar red without the hack and orange with it."""
    steps = fixed_start() + [click(256, 185), None, None, click(224, 405), click(160, 185)]
    off, on = same_battle("health", steps + [None] * HEALTH_FRAMES, HEALTH, command=command,
                          preferences={BARS: 1})
    box = differing("health", off, on)
    if box is None:
        sys.exit("health: the bars look the same with five colours")
    if box[3] - box[1] > 6 or box[2] - box[0] > 48:
        sys.exit(f"health: the picture differs at {box}, more than a bar")
    print(f"health: another colour in {box}, the same battle")


def whiteboard(command):
    """Lines, a dot and a text drawn while the backslash key is held."""
    down, up = key(92, 49)
    drag = [{"kind": "pointer_move", "x": 180, "y": 120}, {"kind": "button_down"}]
    path = [[{"kind": "pointer_move", "x": 180 + 12 * step, "y": 120 + 4 * step}]
            for step in range(1, 11)]
    middle = [{"kind": "pointer_move", "x": 200, "y": 260},
              {"kind": "button_down", "button": "middle"},
              {"kind": "button_up", "button": "middle"}]
    write = click(330, 240)[:1] + [
        {"kind": "button_down", "clicks": 1}, {"kind": "button_up", "clicks": 1},
        {"kind": "button_down", "clicks": 2}, {"kind": "button_up", "clicks": 2}]
    steps = fixed_start() + [
        None, [down], drag, *path, [{"kind": "button_up"}], middle, write, [up], None,
        typed("Attack here"), key(13, 40), None, None]
    off, on = same_battle("whiteboard", steps, WHITEBOARD, (), ("Whiteboard text at tick ",),
                          command)
    box = differing("whiteboard", off, on)
    if box is None:
        sys.exit("whiteboard: nothing was drawn")
    if box[0] > 180 or box[1] > 120 or box[2] < 340 or box[3] < 260:
        sys.exit(f"whiteboard: the marks cover {box} alone")
    print(f"whiteboard: nothing drawn off, marks in {box} on, the same battle")


def line(text):
    """The presses that type and send a line."""
    return [None, key(13, 40), None, typed(text), key(13, 40), None, None]


def chat(command):
    """The line a player types, at the top left without the hack and lower with it."""
    said = "Chat Player: hello there"
    off, on = same_battle("chat", fixed_start() + line("hello there"), CHAT, (said,), (said,),
                          command)
    box = differing("chat", off, on)
    if box is None:
        sys.exit("chat: the line stands where the game puts it")
    if box[1] > 60 or box[3] < 300:
        sys.exit(f"chat: the pictures differ at {box} alone, not at both places of the line")
    print(f"chat: the line moved within {box}, the same battle")


def resources(command):
    """Seats 0 and 1 against 2 and 3: the player's ally is listed, the enemies are not."""
    team = [click(342, 70), click(342, 92)] + [click(342, 115), click(342, 137)] * 2
    steps = [None, click(121, 298), click(130, 115), click(130, 137), *team, click(564, 137),
             click(563, 432)] + [None] * 40
    off, on = same_battle("resources", steps, RESOURCES, (), ("Resource panel lists seat 1 at",),
                          command)
    box = differing("resources", off, on)
    if box is None:
        sys.exit("resources: no panel was drawn")
    if box[0] < 320 or box[3] > 240:
        sys.exit(f"resources: the pictures differ at {box}, more than the panel's corner")
    print(f"resources: the ally's mana listed in {box}, the same battle")


def mute(command):
    """The line is answered here with the hack, and is chat without it."""
    same_battle("mute", fixed_start() + line(".mute"), MUTE, ("Chat Player: .mute",),
                ("Mute line answered: ",), command)
    print("mute: .mute sent as chat off, answered on, the same battle")


def speed(command):
    """The lock holds the minus key at normal speed."""
    steps = fixed_start() + line(".syncon 0 5") + [key(45, 45)] * 2 + [None] * 2
    locked, slower = "Speed locked at tick ", "Game speed 9 at tick "
    played(command, "speed, off", steps, ordered=(slower,), without=(locked,))
    played(command, "speed, on", steps, SPEED, ordered=(locked,), without=(slower,))
    print("speed: the minus key slows the game off, and stops at the lock on")


def names(command):
    """The computer player's name in the report of the battle that starts."""
    steps = fixed_start() + [None]
    name = "Player 1: AI:Player 1,"
    played(command, "names, off", steps, ordered=("Player 1: ",), without=(name,))
    played(command, "names, on", steps, NAMES, ordered=(name,))
    print("names: a name of the list off, AI:Player 1 on")


def starts(command):
    """Seats 0 and 1 against 2 and 3, on a map with four starts."""
    team = [click(342, 70), click(342, 92)] + [click(342, 115), click(342, 137)] * 2
    steps = [None, click(121, 298), click(130, 115), click(130, 137), *team, click(564, 137),
             click(563, 432), None, None]
    together = "Starts keep teams together: seat 0 at 1 seat 1 at 3 seat 2 at 2 seat 3 at 4"
    played(command, "starts, off", steps, ordered=("Players: 4",), without=(together,))
    played(command, "starts, on", steps, STARTS, ordered=("Players: 4", together))
    print("starts: in seat order off, team by team on")


SCENES = {"mission": mission, "load": load, "recording": recording,
          "network": network, "countdown": countdown, "megamap": megamap, "health": health,
          "whiteboard": whiteboard, "chat": chat, "mute": mute, "speed": speed, "names": names,
          "starts": starts, "resources": resources}


def main():
    name, *command = sys.argv[1:]
    if not INSTALLED:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    if name == "start":
        opening(command, "skirmish", fixed_start() + [None] * 6)
    elif name in SCENES:
        SCENES[name](command)
    else:
        sys.exit(f"usage: check_native_view_hacks.py start|{'|'.join(SCENES)} GAME...")


if __name__ == "__main__":
    main()
