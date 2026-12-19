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
from check_native_skirmish import FRAMES, fallen_gate, result_orders


# Camera origin, visible units, mixed sight cells, standing cutouts and posed triangles.
CIRCLE = {
    "aramon": (249, 2377, 2, 53, 1, 489),
    "taros": (1977, 312, 3, 63, 66, 268),
    "factory": (249, 2377, 2, 53, 1, 489),
    "factory-late": (2249, 376, 4, 51, 90, 266),
    "siege": (2320, 633, 2, 27, 0, 288),
    "duel": (2059, 376, 6, 31, 6, 607),
    "remains": (2068, 384, 5, 35, 6, 607),
    "ruins": (2189, 774, 3, 68, 5, 264),
    "lightning": (1975, 345, 4, 59, 2, 507),
    "victory": (192, 2408, 0, 43, 2, 0),
    "defeat": (192, 2408, 0, 43, 2, 0),
    # The close victory camera sits on the king at (149, 47). The tower that
    # stands beside him, slot 114, is the second unit in that view.
    "victory-close": (2134, 511, 2, 41, 0, 489),
    "defeat-close": (2073, 374, 1, 50, 1, 264),
}


def circle_frame(scene, setup, facts):
    """Use the same seeded fights and final snapshots as the combined classic checks."""
    if scene == "lightning":
        # The victory repair appends an order after this snapshot. Lightning
        # is the approach itself: keep every move that still fits before it.
        moves = json.loads(Path(f"{setup}-flight.json").read_text(encoding="utf-8"))["moves"]
        moves = [move for move in moves if move["tick"] < 3047]
        # The searched approach still centres the king. The enemy monarch is
        # beside him now, not at the top of the old straight-line view.
        facts += ["Model slot 54 at 256,216", "Model slot 277 at 267,187"]
        return (3047, 3047, dict(moves=moves, view_unit=54),
                "b5a8d5b387439f005f01484dc488588848963d5a8211add5ac6e8f611da3fd61",
                "cc7f14d5042fca278693dba9479012f67faaa8e0885d42c0c233ca1b84b3b1e5")
    if scene.startswith(("victory", "defeat")):
        won = not scene.startswith("defeat")
        orders, retreat = result_orders(f"{setup}-flight.json", won)
        outcome = "Victory" if won else "Defeat"
        ticks, _, frame, trace = FRAMES[outcome]
        facts += [f"{outcome} at tick {ticks}.", f'text "{outcome}": its text is drawn.']
        display = dict(moves=[*orders, retreat])
        if scene.endswith("-close"):
            display.update(view_unit=54 if won else 277)
            frame = ("6cc9cfe6b18b1a660d49d33f6949a2470e6453dd54f3dc3468ebe18403ccf1e0" if won else
                     "1d22d237462bb2716d67fb428d796c5dd22827ede5ff12ded69a628510fb93af")
        # The result is after the old yard. Keep the retreat inside the
        # requested match so the stop is the monarch's death, not the clock.
        return ticks, 8000, display, frame, trace

    base = scene in ("aramon", "taros", "factory", "factory-late")
    route = "tower" if base else "gate"
    display = json.loads(Path(f"{setup}-{route}.json").read_text(encoding="utf-8"))
    ticks, slot, frame, trace = FRAMES["factory" if scene == "factory-late" else scene]
    if scene in ("taros", "factory-late"):
        # Slot 285 was the computer's castle. This opening never builds it.
        slot = 277
        if scene == "factory-late":
            frame = "1acf5a62e1cab08b9046eece17ca21b0eaa020e5308cef3513422e9f7cfd60d7"
    display.update(view_unit=slot)
    if base:
        # The tower the monarch ordered is slot 22. Five units are in the
        # field at tick 3000: the king and his tower, the enemy monarch, his
        # lodestone and the dungeon he is raising.
        facts += ["Tick 3000: state 7e2b93e5, units 5, players 2, projectiles 0",
                  "FINAL slot 22 ARAAT #2 XYZ 36175872,4128768,172490752 ", "FINAL slot 54 ARAKING ",
                  "FINAL slot 203 tarlode #54 XYZ 134217728,4128768,38797312 ",
                  "FINAL slot 225 TARDUNG #44 XYZ 152043520,4128768,29360128 ",
                  "FINAL slot 277 TARNECRO "]
        if slot == 54:
            facts += ["Model slot 54 at 256,217", "Model slot 22 at 303,224"]
        else:
            facts.append("Viewing seat 1, slot 277")
        if ticks == 6000:
            # The ordered tower is still standing. The computer has kept building.
            facts += ["Tick 6000: state 7091bdba, units 8, players 2, projectiles 0"]
    elif scene == "siege":
        facts += ["Tick 5500: state 7b524dee, units 6, players 2, projectiles 1",
                  "Model slot 116 at 256,216", "FINAL slot 116 ARANGATE "]
    else:
        facts += ["FINAL slot 54 ARAKING ", "FINAL slot 277 TARNECRO "]
    return ticks, ticks, display, frame, trace


def main(scene, setup, renderer, comparison, *args):
    """Require the chosen backend, the actual encounter and the entire matching trace."""
    split = args.index("--")
    backends = args[:split]
    command = [*args[split + 1:], "--seed", "7", f"--renderer={renderer}", comparison]
    turned = comparison == "--check-live-renderer"
    display = {}
    moves = ()
    preferences = None
    without = ()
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
            # The fireball in flight toward the gate, up and to the left of
            # it. The turned camera draws it further left.
            if turned:
                region = (92, 102, 11, 11,
                          "9ca9428966c674d43060deae558158129d1c5202281a920ec36ab4e0a0b9b7b2")
            else:
                region = (147, 103, 11, 11,
                          "1faaebbaedfbe615f3d24c95eb8d3df6e2298b9580ed338c8cfdfd621f83528f")
    elif scene == "alkhest":
        steps = [None]
        command += ["--terrain", "Alkhest Quadrille", "--resolution", "640x480", "--give-orders"]
        frame = "b4d86fea5c6e04a14943ebcbaa2c90da2f0685072adc8afc9093a8530d19b604"
        trace = "0580fd3d460b18f43aeb1ce2ad136b3dc65e44eb0f35ed227b698c912c78afdf"
        facts += ["Terrain: Alkhest Quadrille, 322x328 cells", "arrived at tick 34"]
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
                frame = "8a82f60494b901209cc0da1d92c3e844e684b72774264f56f9af83f31015c7cd"
                if not turned:
                    region = (0, 0, 512, 432, "1c142bf2149bd6c08693643c22d58794b5b19ccd834416cb8c3424b8d5d91bc1")
            trace = "c7d9e278e3e9180e243afe61d416695c0e1d38aaccfbf4f95d1465481fe89034"
            facts.append("Map ticks: 100, trigger hits: 22, victory checks: 4, defeat checks: 4.")
            view, mixed, standing, triangles = "976,2512 pixels, visible units: 12", 24, 3, 2136
        else:
            moves = [(1, 72, 81, 116)]
            display = dict(view_unit=72)
            # The zombie meets Emen under the archers' fire: a shot is in
            # flight at tick 205. Sent on to the rocks he outruns it and it
            # lives. Told to stop where it meets him, at cell (81, 156), he
            # arrives at tick 204 and stands inside the archers' range: the
            # zombie falls and its corpse is the feature before tick 250, and
            # the scenes are ticks 250 and 280. At tick 205 the arrows that
            # have struck the zombie leave 28 drops of its blood in the air.
            facts += ["Viewing seat 0, slot 72, build remaining 0.", "Model slot 72 at 256,216"]
            if scene == "darien-shots":
                ticks = 205
                frame = "2d8c6b96dd0c3a80033e2b4c277cc4ab2833661c561e4451d2171d94ff3e9fac"
                trace = "607d67e77def36a84ce23adca1e438337080213763572ad1d35d9b758ecacd93"
                facts += ["Tick 100: state 9cfa4f68, units 62, players 3, projectiles 0",
                          "Tick 200: state 924b19f9, units 62, players 3, projectiles 7",
                          "Model slot 265 at 232,214", "health 472 seat 1 orders Attack_Melee",
                          "Linked shot pictures: 4.", "Blood drawn: 28 drops, 0 ground spots."]
                view, mixed, standing, triangles = "1039,2245 pixels, visible units: 5", 43, 10, 566
            elif scene == "darien-blood":
                # The same encounter later: every drop has landed by tick 260,
                # and the zombie's blood lies on the ground as 49 spots.
                ticks = 260
                frame = "bd7fe2c9be4a5f0d333b9ce3a1669a40acb9dc34f765e66e78cd5bf1e448e0db"
                trace = "fb8d08ed339060e2ef978064f09c296a71c4928290d43612842f15dda20846a5"
                facts += ["Tick 200: state 924b19f9, units 62, players 3, projectiles 7",
                          "Blood drawn: 0 drops, 49 ground spots."]
                view, mixed, standing, triangles = "1039,2158 pixels, visible units: 3", 50, 0, 0
            elif scene == "darien-shots-off":
                # With show blood off no hit asks for the blood piece, sprays
                # or draws anything: the match plays as the original plays it
                # with the option off, and nothing of blood is drawn.
                preferences = {r"VisualOptions\PixelSamplingRate": 0}
                without = ("Blood drawn:",)
                ticks = 205
                frame = "fd7b1a501a75ccfda4d721c1403aaf111aeb778f5d1fadc8f8cfe6afa3c7c898"
                trace = "ce64d799428cc527cceb97e89026af7297e6412d4cfb7080e104124f8de2bf0b"
                facts += ["Tick 100: state 9cfa4f68, units 62, players 3, projectiles 0",
                          "Tick 200: state 924b19f9, units 62, players 3, projectiles 7",
                          "Model slot 265 at 232,214", "health 479 seat 1 orders Attack_Melee",
                          "Linked shot pictures: 4."]
                view, mixed, standing, triangles = "1039,2245 pixels, visible units: 5", 43, 10, 566
            elif scene == "darien-death":
                moves = [(1, 72, 81, 156)]
                ticks = 250
                frame = "0c54d16f7facdb6348d9ba24e574dab011731495ec8b0af688055d98c5b7fac5"
                trace = "c11fefaca3d4b709eec2d6fcac6d04a9ff82905418676ff53c69f26541f8470d"
                facts += ["Tick 200: state f2996ea9, units 62, players 3, projectiles 7",
                          "Feature model 63 at 232,213 layers 182,188..246,227 empty shadow none",
                          "MOVE slot 72 final XYZ 84912341,5242880,164004622 arrived at tick 204"]
                view, mixed, standing, triangles = "1039,2246 pixels, visible units: 4", 43, 6, 566
            elif scene == "darien-wreck":
                moves = [(1, 72, 81, 156)]
                ticks = 280
                frame = "3a393b2ff241917e10d7d0d96d27d0a622bd683a6f299a206f414f4f6d3213f5"
                trace = "5e24e66fe46b195a190dcb5c8c32a8590bb07373cf406100a387acb559eb8d76"
                facts += ["Tick 200: state f2996ea9, units 62, players 3, projectiles 7",
                          "Feature model 63 at 232,213 layers 182,188..246,227 empty shadow none",
                          "MOVE slot 72 final XYZ 84912341,5242880,164004622 arrived at tick 204"]
                view, mixed, standing, triangles = "1039,2246 pixels, visible units: 4", 43, 6, 566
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
                       moves=moves, display=display, turned=turned, region=region,
                       preferences=preferences, without=without)
        if turned and not triangles and "Posed triangles:" in report:
            sys.exit(f"Unexpected models in {scene}\n{report}")
        if not any(f"Renderer: {renderer} ({backend})" in report.splitlines() for backend in backends):
            sys.exit(f"Unexpected renderer for {scene}\n{report}")
        if scene in ("duel", "remains", "ruins"):
            fallen_gate(report, scene)
        if scene in ("darien-death", "darien-wreck") and "FINAL slot 265 " in report:
            sys.exit(f"Taros slot 265 still present\n{report}")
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
                         "F2Menu closed at tick 5.", "arrived at tick 47", "Tick 100: state 039f3b10",
                         preferences={"open-annihilation.kingdoms.settings.renderer": source})
        paths = [line for line in switched.splitlines() if line.startswith("Renderer: ")]
        if (len(paths) != 2 or paths[0].split()[1] != source or paths[1] != path or
                switched.count("Mixed shroud cells:") != 1 or switched.count("Skirmish battle at tick 1,") != 1):
            sys.exit(f"Unexpected renderer change during play\n{switched}")
    chapter = darien_steps() + [key(13, 40), click(192, 216), click(260, 180), None, None]
    check(command, "move in Darien", chapter,
          "7f885db6983861a19922969d6f01110047ab1a63346e70f3bddf3d659b8dad0e",
          path, "Selected slot 72", "MOVE slot 72 Move_Ground target XYZ 81002496,5242880,179044352")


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
