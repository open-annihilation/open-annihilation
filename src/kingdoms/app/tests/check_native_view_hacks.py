#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The view's two standard hacks, off and on, in Kingdoms.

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

An override counts only while Developer Mode is on.
"""

from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import sys
import tempfile
import time

from battle_steps import check, click, darien_steps, key, native_offline
import check_native_lan_captures as lan
import kingdoms_lan
from check_native_key_families import held
from check_native_openings import DARIEN, installation
from check_native_skirmish import fixed_start

INSTALLED = os.environ.get("OA_KINGDOMS_GAME_DIR", "")
COUNTDOWN, SELECTION = "ui.self-destruct-countdown", "ui.select-commander-at-start"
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


SCENES = {"mission": mission, "load": load, "recording": recording,
          "network": network, "countdown": countdown}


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
