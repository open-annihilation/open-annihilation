#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive the installed setup panels through the game's headless event loop."""

import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[6] / "tools"))
import native_offline


def click(x, y):
    return [{"kind": kind, "x": x, "y": y} for kind in ("button_down", "button_up")]


def key(code):
    scancode = {97: 4, 98: 5, 13: 40, 27: 41, 8: 42, 0x4000004B: 75, 0x4000004E: 78}[code]
    return [{"kind": kind, "keycode": code, "scancode": scancode}
            for kind in ("key_down", "key_up")]


def run(folder, menu, steps, lines, size=(640, 480)):
    events = folder / "events.json"
    snapshot = folder / f"{menu}.ppm"
    events.write_text(json.dumps({
        "menu": menu,
        "steps": [{"frame": i, "events": seq} for i, seq in enumerate(steps, 1)],
    }), encoding="utf-8")
    result = subprocess.run(
        [sys.argv[1], "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check",
         "--preferences-file", native_offline.ensure(folder / "preferences.conf"), "--frames", str(len(steps) + 1),
         "--input-events", str(events), "--snapshot", str(snapshot)],
        env=dict(os.environ, HOME=str(folder)), capture_output=True, text=True, check=False,
    )
    print(menu, result.stdout.split("networking are unavailable.")[-1], result.stderr, flush=True)
    errors = re.sub(r"^open-annihilation: device budget: [^\n]*\n", "", result.stderr,
                    count=1, flags=re.M)
    if result.returncode or errors:
        raise RuntimeError(f"{menu} failed with status {result.returncode}")
    if not steps and "OA button oa.library" in result.stdout:
        raise RuntimeError(f"{menu} reported the main menu overlay")
    if menu == "choosemap" and steps and "Selected " in result.stdout:
        raise RuntimeError("The map was selected before Cancel")
    messages = iter(result.stdout.splitlines())
    for line in lines:
        if line not in messages:
            raise RuntimeError(f"{menu} did not report {line}")
    data = snapshot.read_bytes()
    if data.split(maxsplit=4)[:4] != [b"P6", *(str(n).encode() for n in size), b"255"]:
        raise RuntimeError(f"{menu} did not produce a menu frame")
    return data


with tempfile.TemporaryDirectory() as scratch:
    root = Path(scratch)
    run(root, "mainmenu1", [click(121, 298)], ["Skirmish setup: ARAMON against TAROS."])
    # Headless setup snapshots are composed before the window pointer.
    room = run(root, "battlemenusingle", [[{"kind": "pointer_move", "x": 120, "y": 4}]],
               ["Opened battlemenusingle."])
    moved = run(root, "battlemenusingle", [[{"kind": "pointer_move", "x": 4, "y": 4}]],
                ["Opened battlemenusingle."])
    if room != moved:
        raise RuntimeError("The idle room changed when the pointer moved between empty areas")
    # Options on the room opens the installed options dialog. OK returns to the room.
    run(root, "battlemenusingle", [click(490, 420), click(275, 125), click(269, 201),
                                   click(500, 368)],
        ["Options page interfaceoptions", "Options page musicoptions", "Options saved"])
    # The named menu is the editable room. Play the Machine is the installed panel.
    run(root, "battlemenusingle", [click(238, 374), click(565, 221),
                                   key(0x4000004E), key(0x4000004B), key(0x4000004B),
                                   click(330, 70), click(560, 424)],
        ["Opened battlemenusingle.", "Terrain: Alkhest Quadrille, 322x328 cells",
         "Unit pool: 1521 slots, 152 per seat, one spare", "Players: 2",
         "Player 0: Player, colour 0, team 0", "Player 1: AI Ruffus, colour 1, team 4"],
        size=(640, 480))
    run(root, "battlemenusingle", [click(132, 420), click(78, 420), click(121, 298)],
        ["Opened battlemenusingle.", "NO_SAVED_GAMES", "Returned to the main menu.",
         "Skirmish setup: ARAMON against TAROS."])
    # The host's map dialog, inside the border. Check the list, highlighted row,
    # terrain, description, labels and buttons together in display colours.
    frame = run(root, "choosemap", [], ["Opened choosemap."])
    pixels = frame.split(b"\n", 3)[3]
    interior = b"".join(pixels[(y * 640 + 78) * 3:(y * 640 + 562) * 3] for y in range(34, 445))
    if hashlib.sha256(interior).hexdigest() != "c8a667e5b19900b6c8a27a1f780dce79d6c1689a1ff3dff09a28cbb04cf84f98":
        raise RuntimeError("Choose Map did not draw the expected dialog for Abnar's Terrace")
    # The complete scenes also include the dimmed room. A host sees one
    # local seat. A guest sees that host and their own seat in the next row.
    if hashlib.sha256(pixels).hexdigest() != "9f64791e4b37f5e718a10335feceb0a4b98e9d0556b098f7273f283bd3831d3b":
        raise RuntimeError("Choose Map did not draw the host room and dialog together")
    view = run(root, "viewmap", [], ["Opened battlemenumulti.", "Opened viewmap."])
    if hashlib.sha256(view.split(b"\n", 3)[3]).hexdigest() != "4a59d28f33467e96da1eb615ed7181bf17cf03fb569f7fbf15aa6768e682bfb8":
        raise RuntimeError("View Map did not draw the guest room and dialog together")
    # The time-based fallback accepts four pixels in either direction.
    for dx, dy in [(3, 0), (4, 4), (-4, -4)]:
        run(root, "battlemenumulti", [click(136, 420), click(151, 118), click(151 + dx, 118 + dy)],
            ["Opened choosemap.", "Selected Alkhest Quadrille."])
    for dx, dy in [(5, 0), (0, 5)]:
        run(root, "choosemap", [click(151, 118), click(151 + dx, 118 + dy), key(27)],
            ["Opened battlemenumulti.", "Opened choosemap."])
    twice = [dict(event, clicks=2) for event in click(190, 118)]
    run(root, "battlemenumulti", [click(136, 420), click(151, 118), twice],
        ["Opened choosemap.", "Selected Alkhest Quadrille."])
    run(root, "choosemap", [click(151, 101), click(151, 118), key(27)],
        ["Opened battlemenumulti.", "Opened choosemap."])
    run(root, "battlemenumulti", [click(136, 420), click(151, 111), click(151, 112), click(151, 112)],
        ["Opened battlemenumulti.", "Opened choosemap.", "Selected Alkhest Quadrille."])
    run(root, "choosemap", [click(151, 111), click(151, 112), key(27)],
        ["Opened battlemenumulti.", "Opened choosemap."])
    # Widely separated presses in one row are individual selections.
    run(root, "choosemap", [click(151, 118), click(190, 118), key(27)],
        ["Opened battlemenumulti.", "Opened choosemap."])
    # Only two nearby clicks on the same row accept it. Change rows before cancelling,
    # then accept the retained selection on the next visit.
    run(root, "battlemenumulti", [click(136, 420), click(151, 101), click(151, 118), click(151, 118),
                                  click(136, 420), click(151, 101), click(130, 407),
                                  click(136, 420), key(13)],
        ["Opened battlemenumulti.", "Opened choosemap.", "Selected Alkhest Quadrille.",
         "Opened choosemap.", "Opened choosemap.", "Selected Alkhest Quadrille."])
    run(root, "viewmap", [click(499, 411), click(136, 420)],
        ["Opened battlemenumulti.", "Opened viewmap.", "Opened viewmap."])
    run(root, "bod", [click(136, 420), key(98), key(8), key(97),
                            key(13), click(136, 420), click(145, 213), key(13)],
        ["Opened bod.", "Opened playerdialogue.", "Selected a.",
         "Opened playerdialogue.", "Selected a."])
    run(root, "playerdialogue", [click(136, 372)], ["Opened playerdialogue."])
    run(root, "battlemenusingle", [click(490, 420), key(27), key(27)],
        ["Options page interfaceoptions", "Options cancelled", "Returned to the main menu."])
