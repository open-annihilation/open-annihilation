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
    "taros": (1839, 67, 2, 61, 2, 264),
    "factory": (249, 2377, 2, 53, 1, 489),
    "factory-late": (2167, 18, 2, 22, 61, 264),
    "siege": (2320, 633, 1, 27, 0, 288),
    "duel": (2081, 379, 4, 43, 1, 609),
    "remains": (2090, 388, 5, 45, 4, 611),
    "ruins": (2248, 747, 3, 45, 54, 530),
    "lightning": (1975, 345, 4, 59, 2, 507),
    "victory": (192, 2408, 0, 43, 2, 0),
    "defeat": (192, 2408, 0, 43, 2, 0),
    # The close victory camera sits on the king at (149, 47). The tower that
    # shares the kill, slot 96, is the second unit in that view.
    "victory-close": (2134, 511, 2, 38, 0, 481),
    "defeat-close": (2030, 319, 2, 62, 2, 264),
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
        facts += ["Model slot 54 at 256,216", "Model slot 277 at 265,185"]
        return (3047, 3047, dict(moves=moves, view_unit=54),
                "0aa59b074064d6cd5307a0197555c5860c0e9ac0707df5941fe6c3138b3c52a1",
                "bbb0b9691e6984f82ef288744a2bb31674cda0f8e0757e0b128c9c11eb83cb9a")
    if scene.startswith(("victory", "defeat")):
        won = not scene.startswith("defeat")
        orders, retreat = result_orders(f"{setup}-flight.json", won)
        outcome = "Victory" if won else "Defeat"
        ticks, _, frame, trace = FRAMES[outcome]
        facts += [f"{outcome} at tick {ticks}.", f'text "{outcome}": its text is drawn.']
        display = dict(moves=[*orders, retreat])
        if scene.endswith("-close"):
            display.update(view_unit=54 if won else 277)
            frame = ("e3558fc20e6c01293d4c4213c208a3211ad28d53a9b5f5b3bfb6e954000d9c26" if won else
                     "b7f299cff6973d4ec9e5a7150f3f418e168924ffde1bbf99f4cd6bcf318da3b8")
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
            frame = "222d9da5ea093d1baf5df229f3ad42723f157556ab7e41e27f4f498957379c87"
    display.update(view_unit=slot)
    if base:
        # The tower the monarch ordered is slot 81. The computer now paths to a
        # castle, a black knight and a zombie, and still raises the lodestone.
        facts += ["Tick 3000: state 0a618674, units 7, players 2, projectiles 0",
                  "FINAL slot 81 ARAAT #2", "FINAL slot 210 tarlode ",
                  "FINAL slot 245 TARBLACK ", "FINAL slot 267 TARCASTL ",
                  "FINAL slot 277 TARNECRO ", "FINAL slot 280 TARZOM "]
        if slot == 54:
            facts += ["Model slot 54 at 256,217", "Model slot 81 at 303,224"]
        else:
            facts.append("Viewing seat 1, slot 277")
        if ticks == 6000:
            # The ordered tower is still standing. The computer has kept building.
            facts += ["Tick 6000: state 80e20266, units 14, players 2, projectiles 0"]
    elif scene == "siege":
        facts += ["Tick 6000: state 5f32ad60, units 7, players 2, projectiles 1",
                  "Model slot 78 at 256,216", "FINAL slot 78 ARANGATE "]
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
                region = (32, 51, 11, 11,
                          "94a8364d5e75f2354b49f53f0937875ab4de02a91cfaf0ee44d595d4142e3e7e")
            else:
                region = (110, 55, 11, 11,
                          "377aec532ef71bef2ebedd156a809ed66d11230242e6cbac7dfbd023cd555b54")
    elif scene == "alkhest":
        steps = [None]
        command += ["--terrain", "Alkhest Quadrille", "--resolution", "640x480", "--give-orders"]
        frame = "b4d86fea5c6e04a14943ebcbaa2c90da2f0685072adc8afc9093a8530d19b604"
        trace = "a7385aaca394ff2d25c01ad00ade962f08bad77c6062f7d02b96e38a346212b7"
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
            trace = "650c262d5f124bf10950422cc9e75f31ade7784b1bc7baccfce3b0a65ed92ef4"
            facts.append("Map ticks: 100, trigger hits: 22, victory checks: 4, defeat checks: 4.")
            view, mixed, standing, triangles = "976,2512 pixels, visible units: 12", 24, 3, 2136
        else:
            moves = [(1, 72, 81, 116)]
            display = dict(view_unit=72)
            # The zombie follows Emen under the archers' fire. A shot is in
            # flight at tick 205, the zombie falls at 380, its corpse is the
            # feature at 400, and the wreck has settled at 430. Emen is still
            # on that ground; he arrives at 608.
            facts += ["Viewing seat 0, slot 72, build remaining 0.", "Model slot 72 at 256,216"]
            if scene == "darien-shots":
                ticks = 205
                frame = "fd7b1a501a75ccfda4d721c1403aaf111aeb778f5d1fadc8f8cfe6afa3c7c898"
                trace = "11e563f5f4d5fd297c215acb7388255dc59beed182c1c110d46c7651151e3aee"
                facts += ["Tick 100: state 9cfa4f68, units 62, players 3, projectiles 0",
                          "Tick 200: state 36c6e79c, units 62, players 3, projectiles 7",
                          "Model slot 265 at 232,214", "health 468 seat 1 orders Attack_Melee",
                          "Linked shot pictures: 4."]
                view, mixed, standing, triangles = "1039,2245 pixels, visible units: 5", 43, 10, 566
            elif scene == "darien-death":
                ticks = 400
                frame = "407bc28a515f85f3d682370a2707d34e68e9a4b6b625832168fd1edca1283d4d"
                trace = "98e25de129a7978a202667673d6b5feb35ab546e9109a996626dc54f9a1516f9"
                facts += ["Tick 200: state 36c6e79c, units 62, players 3, projectiles 7",
                          "Feature model 63 at 254,391 layers 237,377..278,438 empty shadow none"]
                view, mixed, standing, triangles = "1030,1938 pixels, visible units: 2", 50, 8, 398
            elif scene == "darien-wreck":
                ticks = 430
                frame = "0f9ff8bdfa5ff8c11ec6d7524e40540413951c97cb032535c3cb51f01f857caf"
                trace = "7690065cdaafd679945ec46b24ce2821df1d511065890d8248fc569e4e002228"
                facts += ["Tick 200: state 36c6e79c, units 62, players 3, projectiles 7",
                          "Feature model 63 at 249,448 layers 232,434..273,495 empty shadow none"]
                view, mixed, standing, triangles = "1035,1881 pixels, visible units: 3", 50, 8, 398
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
