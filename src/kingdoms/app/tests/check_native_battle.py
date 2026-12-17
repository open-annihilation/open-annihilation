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
                    "e638a77132164249ef5a7888db95e9ef22f4509ae9aa8e6dafa0f9897101fd34")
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
        facts += ["Tick 3000: state e5cd9d58, units 7, players 2, projectiles 0",
                  "FINAL slot 98 ARAAT #2", "FINAL slot 285 TARCASTL #40"]
        facts.append("Model slot 98 at 304,224" if slot == 54 else "Model slot 285 at 256,217")
        if ticks == 6000:
            facts += ["Tick 6000: state 60098515, units 9, players 2, projectiles 0",
                      "FINAL slot 179 TARSHIP #64"]
        elif scene == "taros":
            facts += ["Model slot 225 at 255,344", "FINAL slot 225 TARBLACK #37"]
    elif scene == "siege":
        facts += ["Tick 4500: state f3f34dcc, units 4, players 2, projectiles 1", "Model slot 75 at 256,217"]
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
        display["random_start_locations"] = False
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
        trace = "d36838f12ed753ddb4884350bc18054483ab86cfaca3164ff6307197b90de515"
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
                frame = "473e965a9e9d63e6b2da71b3d8f9b577cd3bcf909bf13e7ee11767e63709f420"
                if not turned:
                    region = (0, 0, 512, 432, "249c326fdb29af8b40b3cd6f7506d698e4a33961c5262a6ec0a512facbb3f8a4")
            trace = "617faab8d83a77ce0c8f924eaa2633505a484b23ce2458278ae1a7fa9ad76339"
            facts.append("Map ticks: 100, trigger hits: 22, victory checks: 4, defeat checks: 4.")
            view, mixed, standing, triangles = "976,2512 pixels, visible units: 12", 24, 3, 2136
        else:
            moves = [(1, 110, 81, 116)]
            display = dict(view_unit=110)
            facts += ["Viewing seat 0, slot 110, build remaining 0.", "Model slot 110 at 256,216",
                      "Tick 200: state 65286fe2, units 62, players 3, projectiles 4"]
            if scene == "darien-shots":
                ticks = 200
                frame = "c23e90a7f82a03802a429541c963318308d4e0ddd21d9186c87ee7de21d7c708"
                trace = "24c38fcfaf66b18963977bcb54d91c44c745f99fb041f9550ff5af1e38420536"
                facts += ["Model slot 240 at 294,173", "health 515 seat 1 orders Attack_Melee",
                          "Linked shot pictures: 3."]
                view, mixed, standing, triangles = "951,2228 pixels, visible units: 5", 42, 8, 398
            elif scene == "darien-death":
                ticks = 226
                frame = "92c1e58db606796c5a5a8c0b26031a78328f7a41e3a3306e109b4e3cc3f39484"
                trace = "93ef7834c56aee95da5b679518c533cd3294c8ce86aa64428d84225b3f727086"
                facts.append("Feature model 63 at 285,220 layers 268,165..319,236")
                view, mixed, standing, triangles = "957,2186 pixels, visible units: 2", 46, 5, 398
            elif scene == "darien-wreck":
                ticks = 300
                frame = "071df7fa7794c008cfb445a67c31a9080cd3d2dded95893940ea6b25c79c37f7"
                trace = "1947c95b85a5096e4a7159658e5a48e047fcab80810d7fdd880663bedd3e01cd"
                facts += ["Tick 300: state a13a2de6, units 61, players 3, projectiles 0",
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
    # In play the packed desktop goes straight to the window in Software.
    path = ("Renderer: software (packed desktop)" if renderer == "software" else
            f"Renderer: {renderer} ({backend})")
    king = [None, click(121, 298), click(563, 432), None, click(256, 185), None, None]
    walk = check(command, "walk from Play", king + [click(320, 185)] + [None] * 55,
                 "79f5fac70bbc7874b6d6b56495c9e654cbd445802f85203ca2f97c7d78ef0075",
                 path, "Selected slot 127", "MOVE slot 127 final XYZ 42555000,4063232,199304480 arrived at tick 46")
    layered = renderer in ("legacy-3d", "full-3d")
    if walk.count("Renderer: ") != 1 or walk.count("Mixed shroud cells:") != int(layered):
        sys.exit(f"Unexpected presentation during the walk\n{walk}")
    # Includes the 24 by 24 Settings mark beside Resume at (386, 280).
    check(command, "pause over selection", king + [key(1073741882, 58), None, None],
          "eb9b04ec90085aee8c8b435ffa1d199353809768b996c2ca574448d1190536e7",
          path, "F2Menu at 13,116 opened at tick 5.")
    if renderer in ("software", "full-3d"):
        # Keep the king selected while changing Graphics, then issue the move without restarting.
        # The battle menu uses the shared settings pages. Save and Load sit in that
        # menu, so the renderer row is pressed directly rather than reached by Tab.
        source, button = ("full-3d", 274) if renderer == "software" else ("software", 516)
        graphics = [key(1073741882, 58), click(88, 204), click(135, 166), click(button, 202)]
        resume = [click(518, 377), key(27, 41), click(320, 185)]
        switched = check([*args, "--seed", "7"], "change renderer in play",
                         king + graphics + resume + [None] * 100,
                         "d7897430f2595c63a72ea8e94e5bcd0aa8e547927d2e0b82a3dbca82a7c8da59",
                         "F2Menu closed at tick 5.", "arrived at tick 47", "Tick 100: state 2add38ca",
                         preferences={"open-annihilation.kingdoms.settings.renderer": source})
        paths = [line for line in switched.splitlines() if line.startswith("Renderer: ")]
        if (len(paths) != 2 or paths[0].split()[1] != source or paths[1] != path or
                switched.count("Mixed shroud cells:") != 1 or switched.count("Skirmish battle at tick 1,") != 1):
            sys.exit(f"Unexpected renderer change during play\n{switched}")
    chapter = darien_steps() + [key(13, 40), click(192, 216), click(260, 180), None, None]
    check(command, "move in Darien", chapter,
          "fe1cf5f9d2411bcc1cbe77a7d5122bcb1426a2e73c7b4fab91d56e928f9b1449",
          path, "Selected slot 110", "MOVE slot 110 Move_Ground target XYZ 81002496,5242880,179044352")


if __name__ == "__main__":
    if sys.argv[1] == "tall":
        # At maximum height the terrain leaves too little space on its page for the commander.
        renderer = sys.argv[2]
        check([*sys.argv[3:], "--terrain", "Abnar's Terrace", "--resolution", "640x2048",
               "--match-ticks", "100", "--seed", "7", f"--renderer={renderer}", "--check-live-renderer"],
              "tall battlefield", [None], None, "Battle view: 640x2048", "Posed triangles: 241.",
              "Turned terrain: stable at the same focus.", f"Renderer ladder: {renderer}, 0 differing pixels.",
              turned=True, size=(640, 2048))
    elif sys.argv[1] == "play":
        play(*sys.argv[2:])
    else:
        main(*sys.argv[1:])
