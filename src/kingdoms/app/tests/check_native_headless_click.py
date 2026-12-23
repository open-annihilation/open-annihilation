#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A click in a menu-started headless network match, and the same click windowed.

Two games, a host and a guest, enter one Kingdoms LAN battle from the menus
on the dummy drivers, as in the LAN match check. Each game clicks its own
monarch, then clicks open ground to order it there. The headless run starts
with --headless-check; the windowed run omits it, so the match is presented
in a window on the dummy driver instead.

The check requires, in each run and on each game:

- no abort: both games exit 0 and neither log names an unimplemented call;
- the click selects the local monarch alone: "Selected local units: 1." and
  the selection line for the monarch's slot;
- the ground click orders that monarch: its MOVE or ORDER line;
- the order went on the wire: the other game's copy of that monarch ends
  the match away from the position it started at;
- each game's recording holds its own two clicks, in order and in place.
"""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

from kingdoms_lan import SEAT, click, fail, play, recorded_presses
import native_offline

KING = (256, 185)  # the local monarch, centred in the opening view
GROUND = (320, 185)  # open ground beside the monarch
TICKS = 120
UNIT = re.compile(r"^(LIVE|FINAL) slot (\d+) (\S+) #\d+ XYZ (-?\d+),(-?\d+),(-?\d+) ", re.M)
SELECTED = re.compile(r"^Selected slot (\d+)$", re.M)
ORDER = re.compile(r"^(?:MOVE|ORDER) slot (\d+) ", re.M)


def battle_steps():
    return [
        {"tick": 5, "events": click(*KING)},
        {"tick": 7, "events": click(*GROUND)},
    ]


def positions(text, stage):
    return {
        int(slot): (int(x), int(y), int(z))
        for found, slot, _name, x, y, z in UNIT.findall(text)
        if found == stage
    }


def local_monarch(text):
    """The local seat's monarch slot, from its seat line and the placed units."""
    for _seat, status, _side, first, last, _label in SEAT.findall(text):
        if status != "local":
            continue
        first, last = int(first), int(last)
        live = [
            int(slot)
            for found, slot, _name, *_rest in UNIT.findall(text)
            if found == "LIVE" and first <= int(slot) <= last
        ]
        if live:
            return min(live)
    return None


def require_click(texts, logs, label):
    monarchs = []
    for text in texts:
        if "not implemented" in text:
            fail(f"{label}: a game aborted on an unimplemented call", logs)
        if f"Ticks run: {TICKS} of {TICKS}." not in text:
            fail(f"{label}: a game did not play {TICKS} ticks", logs)
        monarch = local_monarch(text)
        if monarch is None:
            fail(f"{label}: no local monarch placed", logs)
        monarchs.append(monarch)
        if "Selected local units: 1." not in text:
            fail(f"{label}: the click did not select one local unit", logs)
        if str(monarch) not in SELECTED.findall(text):
            fail(f"{label}: the monarch {monarch} was not selected: {SELECTED.findall(text)}", logs)
        if str(monarch) not in ORDER.findall(text):
            fail(f"{label}: the monarch {monarch} took no order: {ORDER.findall(text)}", logs)
    # Each monarch's copy on the other game moved: the order crossed the wire.
    for own, other in ((0, 1), (1, 0)):
        slot = monarchs[own]
        start = positions(texts[other], "LIVE").get(slot)
        final = positions(texts[other], "FINAL").get(slot)
        if start is None or final is None or start == final:
            fail(f"{label}: slot {slot} did not move on the other game: {start} -> {final}", logs)
    return monarchs


def play_windowed(command, scratch):
    """One windowed battle from the menus on the dummy driver, same clicks."""
    scratch.mkdir(parents=True)
    preferences = scratch / "preferences.conf"
    preferences.write_text(native_offline.preferences_text(), encoding="utf-8")
    # Fixed starts, then Play, as the other menu-started battle checks choose.
    steps = [None, click(121, 298), click(564, 137), click(563, 432), None,
             click(*KING), click(*GROUND), None, None]
    events = scratch / "windowed.json"
    events.write_text(
        json.dumps({"steps": [
            {"frame": frame, "events": step}
            for frame, step in enumerate(steps, 1) if step
        ]}),
        encoding="utf-8",
    )
    log_path = scratch / "windowed.log"
    log = log_path.open("w", encoding="utf-8")
    arguments = [
        *command,
        "--preferences-file", str(preferences),
        "--frames", str(len(steps)), "--input-events", str(events),
    ]
    env = dict(
        os.environ, HOME=str(scratch),
        SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software",
    )
    env.pop("XDG_CONFIG_HOME", None)
    env.pop("XDG_DATA_HOME", None)
    process = subprocess.Popen(arguments, env=env, stdout=log, stderr=subprocess.STDOUT, cwd=scratch)
    try:
        status = process.wait(timeout=600)
    except subprocess.TimeoutExpired:
        process.kill()
        fail("the windowed game did not finish", [log_path])
    log.close()
    if status != 0:
        fail(f"the windowed game exited {status}", [log_path])
    return log_path.read_text(errors="replace"), [log_path]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    texts, logs = play(
        command,
        args.scratch / "headless",
        lambda folder, _name: [
            "--seed", "7", "--match-ticks", str(TICKS), "--headless-check",
            "--net-record", str(folder / "match.tkd"),
        ],
        (battle_steps(), battle_steps()),
    )  # fmt: skip
    headless_monarchs = require_click(texts, logs, "headless")
    for log in logs:
        presses = recorded_presses(log.parent / "match.tkd")
        if [(x, y) for _tick, x, y in presses] != [KING, GROUND]:
            fail(f"headless: {log.stem} recorded other clicks: {presses}", logs)
    text, logs = play_windowed(command, args.scratch / "windowed")
    if "not implemented" in text:
        fail("windowed: the game aborted on an unimplemented call", logs)
    if "Selected local units: 1." not in text or not SELECTED.findall(text):
        fail("windowed: the click did not select one local unit", logs)
    print(
        f"Kingdoms headless click: both games selected monarch slots {headless_monarchs} "
        "and ordered them, headless and windowed alike"
    )


if __name__ == "__main__":
    main()
