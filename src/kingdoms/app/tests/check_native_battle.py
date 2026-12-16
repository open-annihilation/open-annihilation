#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Compare installed skirmish and story snapshots with the same camera and trace checks."""

import hashlib
import json
from pathlib import Path
import sys
import tempfile

from battle_steps import DARIEN_FRAME, check, click, darien_steps, key
from check_native_skirmish import FRAMES, result_orders


# Camera origin, visible units, mixed sight cells, standing cutouts and posed triangles.
CIRCLE = {
    "aramon": (248, 2377, 2, 53, 1, 489),
    "taros": (2064, 184, 4, 31, 9, 300),
    "factory": (248, 2377, 2, 53, 1, 489),
    "factory-late": (2064, 184, 2, 35, 1, 506),
    "siege": (2000, 328, 4, 23, 2, 797),
    "duel": (1891, 313, 3, 81, 2, 268),
    "remains": (1891, 313, 3, 81, 2, 268),
    "ruins": (1891, 313, 3, 81, 2, 268),
    "lightning": (2071, 328, 2, 60, 3, 241),
    "victory": (192, 2408, 0, 43, 2, 0),
    "defeat": (192, 2408, 0, 43, 2, 0),
    "victory-close": (2071, 328, 1, 60, 1, 241),
    "defeat-close": (1888, 357, 2, 69, 2, 268),
}


def circle_frame(scene, setup, facts):
    """Use the same seeded fights and final snapshots as the combined classic checks."""
    if scene == "lightning" or scene.startswith(("victory", "defeat")):
        won = not scene.startswith("defeat")
        orders, retreat = result_orders(f"{setup}-flight.json", won)
        if scene == "lightning":
            facts += ["Model slot 54 at 256,217", "Model slot 277 at 55,237"]
            return (3047, 3047, dict(moves=orders, view_unit=54),
                    "fae33712681b96f6b10e2ee1a425bb4e15390f2cfab93495ce4b97599e9a6e2a",
                    "7a047a6075f8215bfefa8d579a590a531d569daf5dbb2a43f4a2c9e574038431")
        outcome = "Victory" if won else "Defeat"
        ticks, _, frame, trace = FRAMES[outcome]
        facts += [f"{outcome} at tick {ticks}.", f'text "{outcome}": its text is drawn.']
        display = dict(moves=[*orders, retreat])
        if scene.endswith("-close"):
            display.update(view_unit=54 if won else 277)
            frame = ("3fd5c2569646b78f44187ec940b3914351c1237cf2f6ac8222365c459b82adb4" if won else
                     "f1c816972247705bc40ab6fee7ba299fc2cd7369824ece7081e9b35d27ff8b19")
        return ticks, 6000, display, frame, trace

    base = scene in ("aramon", "taros", "factory", "factory-late")
    route = "tower" if base else "gate"
    display = json.loads(Path(f"{setup}-{route}.json").read_text(encoding="utf-8"))
    ticks, slot, frame, trace = FRAMES["factory" if scene == "factory-late" else scene]
    if scene == "factory-late":
        slot = 285
        frame = "9afe7d7a2e35850e6f66ac09692ba16fce12689c516400918c3029243381751b"
    display.update(view_unit=slot)
    if base:
        facts += ["Tick 3000: state be9bf537, units 7, players 2, projectiles 0",
                  "FINAL slot 98 ARAAT #2", "FINAL slot 285 TARCASTL #40"]
        facts.append("Model slot 98 at 304,224" if slot == 54 else "Model slot 285 at 256,217")
        if ticks == 6000:
            facts += ["Tick 6000: state 77e70095, units 9, players 2, projectiles 0",
                      "FINAL slot 179 TARSHIP #64"]
        elif scene == "taros":
            facts += ["Model slot 225 at 255,344", "FINAL slot 225 TARBLACK #37"]
    elif scene == "siege":
        facts += ["Tick 4500: state 81e828a7, units 4, players 2, projectiles 1", "Model slot 75 at 256,217"]
    else:
        facts.append("Feature model 5 at 365,232")
    return ticks, ticks, display, frame, trace


def main(scene, setup, renderer, comparison, *args):
    """Require the chosen backend, the actual encounter and the entire matching trace."""
    split = args.index("--")
    backends = args[:split]
    command = [*args[split + 1:], "--seed", "7", f"--renderer={renderer}", comparison]
    turned = comparison == "--check-live-renderer"
    display = {}
    moves = ()
    facts = [f"Renderer ladder: {renderer}, 0 differing pixels."]
    ticks = 100
    region = None
    if scene in CIRCLE:
        steps = [None]
        command += ["--terrain", "Inner Circle", "--resolution", "640x480"]
        ticks, requested, display, frame, trace = circle_frame(scene, setup, facts)
        x, y, count, mixed, standing, triangles = CIRCLE[scene]
        view = f"{x},{y} pixels, visible units: {count}"
        if scene.startswith(("victory", "defeat")):
            # The solid stem of the gold T stays on the desktop in both cameras.
            left = 249 if scene.startswith("victory") else 340
            region = (left, 209, 6, 28, "b78670290c23345399c2d624277acc8514850fc7e44f6005c0f421c05cfc99d6")
        elif scene == "siege":
            # The bright centre of the projectile stays visible over the left tower.
            left, top = (158, 227) if turned else (176, 209)
            region = (left, top, 11, 11, "8a3684e82bcb41d7c10d233882adaa2a6a5b1bc8c5fab77ff1236a14b99a1eca")
    elif scene == "alkhest":
        steps = [None]
        command += ["--terrain", "Alkhest Quadrille", "--resolution", "640x480", "--give-orders"]
        frame = "8430663283133e4999b439ee3529fa42ec79b9ae54b2025e55f9facb42ae73be"
        trace = "ecd3ed40e95803ceb33f58395b39f0f68540f31aa79cf37f0798fb59bb1bf7c8"
        facts += ["Terrain: Alkhest Quadrille, 322x328 cells", "arrived at tick 31"]
        view, mixed, standing, triangles = "528,664 pixels, visible units: 1", 58, 3, 241
    else:
        steps = darien_steps()
        facts += ["Book of Darien, chapter 1: All Hell Broken Loose", "Mission started. Live units: 62."]
        if scene in ("darien", "darien-selection"):
            frame = DARIEN_FRAME
            if scene == "darien-selection":
                display = dict(show_damage=True, select_visible=True)
                facts.append("Selected local units: 12.")
                # The selected group fills the command panel. Keep the earlier battlefield crop.
                frame = "0823dee55ce6af599bd4718c095418a83a293447da80510c0558fa1e14637d27"
                if not turned:
                    region = (0, 0, 512, 432, "534ef181167b805da214a5b2b3ed75f08c94267884c67a09171efd28860a6a2e")
            trace = "a382674a03fdd50f13e9f3e8008f30465ab3bf805be7d961179bad6325bba18b"
            facts.append("Map ticks: 100, trigger hits: 22, victory checks: 4, defeat checks: 4.")
            view, mixed, standing, triangles = "976,2512 pixels, visible units: 12", 24, 3, 2136
        else:
            moves = [(1, 110, 81, 116)]
            display = dict(view_unit=110)
            facts += ["Viewing seat 0, slot 110, build remaining 0.", "Model slot 110 at 256,216",
                      "Tick 200: state 44e2e095, units 62, players 3, projectiles 4"]
            if scene == "darien-shots":
                ticks = 200
                frame = "c23e90a7f82a03802a429541c963318308d4e0ddd21d9186c87ee7de21d7c708"
                trace = "a257077a8d9a21e6e07e7e20bdb0428020714eaffc865d1e6485b3bdf879d0f1"
                facts += ["Model slot 240 at 294,173", "health 515 seat 1 orders Attack_Melee",
                          "Linked shot pictures: 3."]
                view, mixed, standing, triangles = "951,2228 pixels, visible units: 5", 42, 8, 398
            elif scene == "darien-death":
                ticks = 226
                frame = "92c1e58db606796c5a5a8c0b26031a78328f7a41e3a3306e109b4e3cc3f39484"
                trace = "f5750953621ecc6b0e7ac77a7eaf46173a2b984704c38dccb439c03e1034eac3"
                facts.append("Feature model 63 at 285,220 layers 268,165..319,236")
                view, mixed, standing, triangles = "957,2186 pixels, visible units: 2", 46, 5, 398
            elif scene == "darien-wreck":
                ticks = 300
                frame = "071df7fa7794c008cfb445a67c31a9080cd3d2dded95893940ea6b25c79c37f7"
                trace = "efb06587a257fe678093fafb26c0501ad3cd55632d2242be1aa0383ee7ac8c42"
                facts += ["Tick 300: state 366cc451, units 61, players 3, projectiles 0",
                          "Feature model 63 at 268,338 layers 251,283..302,354 empty shadow none"]
                view, mixed, standing, triangles = "974,2068 pixels, visible units: 2", 66, 5, 568
            else:
                sys.exit(f"Unknown scene {scene}")

    if scene not in CIRCLE:
        requested = ticks
    facts += [f"Battle view: 640x480 at {view}.", f"Mixed shroud cells: {mixed}.",
              f"Ticks run: {ticks} of {requested}."]
    if turned:
        facts += [f"Standing pictures: {standing}.", "Turned terrain: stable at the same focus."]
        if triangles:
            facts.append(f"Posed triangles: {triangles}.")
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "battle.oat"
        command += ["--match-ticks", str(requested), "--trace-digest", path]
        report = check(command, scene, steps, None if turned else frame, *facts,
                       moves=moves, display=display, turned=turned, region=region)
        if turned and not triangles and "Posed triangles:" in report:
            sys.exit(f"Unexpected models in {scene}\n{report}")
        if not any(f"Renderer: {renderer} ({backend})" in report.splitlines() for backend in backends):
            sys.exit(f"Unexpected renderer for {scene}\n{report}")
        if scene in ("darien-death", "darien-wreck") and "FINAL slot 240 " in report:
            sys.exit(f"Taros slot 240 still present\n{report}")
        actual = hashlib.sha256(path.read_bytes()).hexdigest()
        if actual != trace:
            sys.exit(f"{scene} trace {actual} differs from {trace}\n{report}")


def play(renderer, backend, *args):
    """Use the menu and the live input clock, keeping the default window's entire picture."""
    command = [*args, "--seed", "7", f"--renderer={renderer}"]
    path = f"Renderer: {renderer} ({backend})"
    king = [None, click(121, 298), click(563, 432), None, click(256, 185), None, None]
    check(command, "walk from Play", king + [click(320, 185)] + [None] * 55,
          "8eb4b9e8c2cc6f61d8b50df02e4c1bd5408d1c34d3ad5f328a0829ba21139ca4",
          path, "Selected slot 54", "MOVE slot 54 final XYZ 42521902,4063232,199321319 arrived at tick 42")
    check(command, "pause over selection", king + [key(1073741882, 58), None, None],
          "eef2c51e47f46080c30445b0b4ce78a95c835f4aa5b7727ce5eaebdd3b910992",
          path, "F2Menu at 13,116 opened at tick 5.")
    chapter = darien_steps() + [key(13, 40), click(192, 216), click(260, 180), None, None]
    check(command, "move in Darien", chapter,
          "7c4850d2c394b5ecfe5ad4000f390179592773200556a310f66d0b6d9d084c46",
          path, "Selected slot 110", "MOVE slot 110 Move_Ground target XYZ 81002496,5242880,179044352")


if __name__ == "__main__":
    if sys.argv[1] == "play":
        play(*sys.argv[2:])
    else:
        main(*sys.argv[1:])
