#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Compare installed skirmish and story snapshots with the same camera and trace checks."""

import hashlib
import json
from pathlib import Path
import sys
import tempfile

from battle_steps import (CARD_LADDER, DARIEN_FRAME, UNSMOOTHED, beside_software, check, click,
                          darien_steps, key)
from check_native_skirmish import FINISH_WAIT, FRAMES, fallen_gate, outcome_orders


# Where a finished structure is in view, which Software alone smooths.
SMOOTHED = ("aramon", "factory", "factory-late", "siege", "duel", "remains", "ruins")

# Camera origin, visible units and mixed sight cells.
CIRCLE = {
    "aramon": (249, 2377, 2, 53),
    "taros": (2264, 312, 2, 68),
    "factory": (249, 2377, 2, 53),
    "factory-late": (2264, 312, 2, 68),
    "siege": (2320, 633, 2, 27),
    "duel": (2248, 828, 1, 65),
    "remains": (2253, 817, 1, 65),
    "ruins": (2272, 769, 4, 68),
    "lightning": (2260, 300, 3, 64),
    "bolt": (2335, 638, 2, 64),
    "burst": (2232, 359, 2, 66),
    "victory": (192, 2408, 0, 43),
    "defeat": (192, 2408, 0, 43),
    # The close victory camera sits on the king at (149, 47). The tower
    # that stands beside him is the second unit in that view.
    "victory-close": (2128, 511, 2, 51),
    # The enemy monarch walks on under the word: the view is where he is when the result opens.
    "defeat-close": (2332, 494, 1, 82),
}
# What the turned view draws: models, pictures, shadows of models, points and lines.
TURNED = {
    "aramon": (2, 4, 2, 0, 0),
    "taros": (2, 88, 1, 0, 0),
    "factory": (2, 4, 2, 0, 0),
    "factory-late": (2, 88, 2, 0, 0),
    "siege": (2, 8, 2, 161, 0),
    "duel": (2, 8, 2, 5, 0),
    "remains": (2, 8, 2, 5, 0),
    "ruins": (5, 45, 3, 115, 0),
    "lightning": (3, 6, 2, 6, 0),
    "bolt": (2, 39, 1, 0, 560),
    "burst": (2, 23, 2, 21, 0),
    "victory": (0, 4, 0, 0, 0),
    "defeat": (0, 4, 0, 0, 0),
    "victory-close": (2, 12, 2, 582, 0),
    # The Taros monarch's casting ring has finished its one turn by the end of the wait.
    "defeat-close": (1, 3, 1, 441, 0),
    "alkhest": (1, 7, 1, 0, 0),
    "darien": (12, 59, 0, 0, 0),
    "darien-selection": (12, 59, 0, 0, 144),
    "darien-shots": (5, 82, 0, 28, 0),
    "darien-death": (4, 84, 0, 47, 0),
    "darien-wreck": (4, 84, 0, 47, 0),
}


def circle_frame(scene, setup, facts):
    """Use the same seeded fights and final snapshots as the combined classic checks."""
    if scene == "lightning":
        # Lightning is the approach itself: keep every move that fits before
        # the snapshot. The enemy monarch walks past the king from tick 2820.
        # At tick 2905 he stands beside him with a shot between them, the
        # shot of ticks 2904 to 2906.
        ticks = 2905
        moves = json.loads(Path(f"{setup}-flight.json").read_text(encoding="utf-8"))["moves"]
        moves = [move for move in moves if move["tick"] < ticks]
        facts += ["Model slot 54 at 256,216", "Model slot 277 at 291,240"]
        return (ticks, ticks, dict(moves=moves, view_unit=54),
                "28ec096759a16c911999ea28b557e307d757b2851d25622d26ddc27358820ffe",
                "ad0ee4c7111b782f0e18386d229dccfc913f64d8d89510ea28f58f5f4b4e4c7a")
    if scene == "bolt":
        # The king's lightning is in flight from tick 2526 to tick 2536 of
        # the same approach.
        ticks = 2532
        moves = json.loads(Path(f"{setup}-flight.json").read_text(encoding="utf-8"))["moves"]
        moves = [move for move in moves if move["tick"] < ticks]
        facts += ["Model slot 54 at 256,216", "Effect primitives: 2 bolts, 0 rings."]
        return (ticks, ticks, dict(moves=moves, view_unit=54),
                "81c531ab67ed73610f903143ee4d132d8aa3951cbff5e81c71d92609d638ef05",
                "8325de5380682647aa2bb92ab244e913435b76287ba4af5d14dbd3830e6cffe5")
    if scene == "burst":
        # The monarchs fight on beside the bursts of tick 3246, whose light is
        # fading: no pixel lies in more than two of the lights, the most the
        # blend rule covers.
        ticks = 3264
        moves = json.loads(Path(f"{setup}-flight.json").read_text(encoding="utf-8"))["moves"]
        facts += ["Model slot 54 at 256,216", "Model slot 277 at 332,204"]
        return (ticks, ticks, dict(moves=moves, view_unit=54),
                "9923b297e96a52dd4579780a0d5de0d1aef7aefcfab1a415fe9cd0e9d66a16c4", "8c9b547196eb17104795257d444dc07f4f039229f5242dded466673a91b3f63a")
    if scene.startswith(("victory", "defeat")):
        won = not scene.startswith("defeat")
        orders, retreat = outcome_orders(f"{setup}-flight.json", won)
        outcome = "Victory" if won else "Defeat"
        ticks, _, frame, trace = FRAMES[outcome]
        facts += [f"{outcome} at tick {ticks}.", f'text "{outcome}": its text is drawn.']
        display = dict(moves=[*orders, retreat])
        if scene.endswith("-close"):
            display.update(view_unit=54 if won else 277)
            # Over lit ground the fallen player's sign covers the terrain with
            # 28 black pixels for Taros on Victory and 22 for Aramon on Defeat.
            frame = ("503a3cde8c8ff811a98286f77ac594c273cb86da51f3c99c76272f3e177adc50" if won else
                     "64f1c8080d52dfc8269ab928db8a95bb56cd253e5a93410bd8458a5e62520fd7")
        # The result is after the old yard. Keep the retreat inside the requested
        # match so the stop is the end of the wait under the word, not the clock.
        return ticks, 8000, display, frame, trace

    base = scene in ("aramon", "taros", "factory", "factory-late")
    route = "tower" if base else "gate"
    display = json.loads(Path(f"{setup}-{route}.json").read_text(encoding="utf-8"))
    ticks, slot, frame, trace = FRAMES["factory" if scene == "factory-late" else scene]
    if scene in ("taros", "factory-late"):
        # Slot 285 was the computer's castle. This opening never builds it.
        slot = 277
        if scene == "factory-late":
            frame = "02a869053917e117f971d2aacf0bb385a51e039a3007c229a6c55d52ef885136"
    display.update(view_unit=slot)
    if base:
        # The tower the monarch ordered is slot 22. Five units are in the
        # field at tick 3000: the king and his tower, the enemy monarch, his
        # lodestone and the hall he is raising at (164, 40).
        facts += ["Tick 3000: state d003de29, units 5, players 2, projectiles 0",
                  "FINAL slot 22 ARAAT #2 XYZ 36175872,4128768,172490752 ", "FINAL slot 54 ARAKING ",
                  "FINAL slot 299 tarlode #54 XYZ 134217728,4128768,38797312 ",
                  "FINAL slot 264 TARHELL #50 XYZ 171966464,4128768,41943040 ",
                  "FINAL slot 277 TARNECRO "]
        if slot == 54:
            facts += ["Model slot 54 at 256,217", "Model slot 22 at 303,224"]
        else:
            facts.append("Viewing seat 1, slot 277")
        if ticks == 6000:
            # The ordered tower is still standing, and the hall has grown.
            facts += ["Tick 6000: state 0a8a100a, units 5, players 2, projectiles 0"]
    elif scene == "siege":
        facts += ["Tick 5600: state 90b945a2, units 4, players 2, projectiles 1",
                  "Model slot 74 at 256,216", "FINAL slot 74 ARANGATE "]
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
    card = renderer == "full-3d" and not turned
    facts = [CARD_LADDER, "Card scene: 640x480, "] if card else [
        f"Renderer ladder: {renderer}, 0 differing pixels."]
    if turned:
        facts = []
    ticks = 100
    region = None
    if scene in CIRCLE:
        steps = [None]
        command += ["--terrain", "Inner Circle", "--resolution", "640x480"]
        ticks, requested, display, frame, trace = circle_frame(scene, setup, facts)
        display["random_start_locations"] = False
        x, y, count, mixed = CIRCLE[scene]
        view = f"{x},{y} pixels, visible units: {count}"
        if scene.startswith(("victory", "defeat")):
            # The solid stem of the gold T stays on the desktop in both cameras.
            left = 249 if scene.startswith("victory") else 340
            region = (left, 209, 6, 28, "b78670290c23345399c2d624277acc8514850fc7e44f6005c0f421c05cfc99d6")
        elif scene == "siege":
            # The fireball in flight toward the gate, below it, just left
            # the enemy monarch to the south. The turned camera draws it
            # to the right.
            if turned:
                region = (221, 340, 11, 11,
                          "b9c0d6d7b8fda0ea0f52c069b0d50ac891ba7eeafde6142a3c79fa7060e44f94")
            else:
                region = (195, 335, 11, 11,
                          "107827b9210ade1471deeaae15f9fc7ced0e6b10b8becaed984a4d6e7a3091eb")
    elif scene == "alkhest":
        steps = [None]
        command += ["--terrain", "Alkhest Quadrille", "--resolution", "640x480", "--give-orders"]
        frame = "5b5ff73ef12a29f11dcd1db4da10048e5347cd9418fcc40243654cf496100dce"
        trace = "0580fd3d460b18f43aeb1ce2ad136b3dc65e44eb0f35ed227b698c912c78afdf"
        facts += ["Terrain: Alkhest Quadrille, 322x328 cells", "arrived at tick 34"]
        view, mixed = "528,664 pixels, visible units: 1", 58
    else:
        steps = darien_steps()
        facts += ["Book of Darien, chapter 1: All Hell Broken Loose", "Mission started. Live units: 62."]
        if scene in ("darien", "darien-selection"):
            frame = DARIEN_FRAME
            if scene == "darien-selection":
                display = dict(show_damage=True, select_visible=True)
                facts.append("Selected local units: 12.")
                # The selected group fills the command panel. Keep the earlier battlefield crop.
                frame = "e00e3eb2c83eed51bc4a6dd061594f8b53a827a0742e57d425d89d1fc72cb372"
                if not turned and not card:
                    region = (0, 0, 512, 432, "c9ab72b9a4c96d0bd52a8435c8f031994f6fc579927ca6faf81bd50d45786e72")
            trace = "c7d9e278e3e9180e243afe61d416695c0e1d38aaccfbf4f95d1465481fe89034"
            facts.append("Map ticks: 100, trigger hits: 22, victory checks: 4, defeat checks: 4.")
            view, mixed = "976,2512 pixels, visible units: 12", 24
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
                trace = "32b7297c3200e4bdb9683835a13e07afe6983ef7da3b1fb6d404b7f0f97c3556"
                facts += ["Tick 100: state 82c55648, units 62, players 3, projectiles 0",
                          "Tick 200: state ce08f2e6, units 62, players 3, projectiles 7",
                          "Model slot 265 at 232,214", "health 472 seat 1 orders Attack_Melee",
                          "Linked shot pictures: 4.", "Blood drawn: 28 drops, 0 ground spots."]
                view, mixed = "1039,2245 pixels, visible units: 5", 43
            elif scene == "darien-blood":
                # The same encounter later: every drop has landed by tick 260,
                # and the zombie's blood lies on the ground as 49 spots.
                ticks = 260
                frame = "bc4fedd26df620058bca19f00e2ea7d904d382197618c084ad5182562777ab33"
                trace = "cb2560cdbc02c741be92e9511b10db52942188aa9e29beab6c4395e6687ce7e7"
                facts += ["Tick 200: state ce08f2e6, units 62, players 3, projectiles 7",
                          "Blood drawn: 0 drops, 49 ground spots."]
                view, mixed = "1039,2158 pixels, visible units: 3", 50
            elif scene == "darien-shots-off":
                # With show blood off no hit asks for the blood piece, sprays
                # or draws anything: the match plays as the original plays it
                # with the option off, and nothing of blood is drawn.
                preferences = {r"VisualOptions\PixelSamplingRate": 0}
                without = ("Blood drawn:",)
                ticks = 205
                frame = "bf27807e8ddd6e5734d942502f42643cc5a94484d2368ea747b9e660116f246e"
                trace = "7a45a7ceb72b386256dbf4158f8083befcd8dfaa253fdbacdabd092f1a22491e"
                facts += ["Tick 100: state 82c55648, units 62, players 3, projectiles 0",
                          "Tick 200: state ce08f2e6, units 62, players 3, projectiles 7",
                          "Model slot 265 at 232,214", "health 479 seat 1 orders Attack_Melee",
                          "Linked shot pictures: 4."]
                view, mixed = "1039,2245 pixels, visible units: 5", 43
            elif scene == "darien-death":
                moves = [(1, 72, 81, 156)]
                ticks = 250
                frame = "dc5437d2f2323f3a8374c8a223542885963a1518f94e23327229676c636ab48d"
                trace = "5ab4fe34392733f529ee17ab12bd52bd79488552b57e76a9e07134cbe9a3b305"
                facts += ["Tick 200: state 2d9d1556, units 62, players 3, projectiles 7",
                          "Feature model 63 at 232,213 layers 182,188..246,227 empty shadow none",
                          "MOVE slot 72 final XYZ 84912341,5242880,164004622 arrived at tick 204"]
                view, mixed = "1039,2246 pixels, visible units: 4", 43
            elif scene == "darien-wreck":
                moves = [(1, 72, 81, 156)]
                ticks = 280
                frame = "46c97ca65a8e18308506fb4a7f2a29b8e99e0dd6bf9627f5ee59aafacfb647a3"
                trace = "030c1abba7813bfde8e55a0b652244c993f2af14b6b36477278cf6b260d45f4a"
                facts += ["Tick 200: state 2d9d1556, units 62, players 3, projectiles 7",
                          "Feature model 63 at 232,213 layers 182,188..246,227 empty shadow none",
                          "MOVE slot 72 final XYZ 84912341,5242880,164004622 arrived at tick 204"]
                view, mixed = "1039,2246 pixels, visible units: 4", 43
            else:
                sys.exit(f"Unknown scene {scene}")

    if scene not in CIRCLE:
        requested = ticks
    facts += [f"Battle view: 640x480 at {view}.", f"Mixed shroud cells: {mixed}.",
              f"Ticks run: {ticks if ticks == requested else ticks + FINISH_WAIT} of {requested}."]
    if card:
        # The ladder's rule holds the card's picture, which blends more finely.
        frame = None
        if scene in SMOOTHED:
            preferences = UNSMOOTHED
    if turned:
        # Nothing the walk recorded may lack a place on the map.
        without += ("Without a place in the turned view",)
        models, pictures, shadows, points, lines = TURNED[scene]
        facts += ["Turned view: 512x432 at zoom 1, ",
                  f" ground triangles, {models} models, {pictures} sprites, {shadows} shadows, "
                  f"{points} points, {lines} lines."]
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "battle.oat"
        command += ["--match-ticks", str(requested), "--trace-digest", path]
        report = check(command, scene, steps, None if turned else frame, *facts,
                       moves=moves, display=display, turned=turned, region=region,
                       preferences=preferences, without=without, snapshot=card)
        if not any(f"Renderer: {renderer} ({backend})" in report.splitlines() for backend in backends):
            sys.exit(f"Unexpected renderer for {scene}\n{report}")
        if scene in ("duel", "remains", "ruins"):
            fallen_gate(report, scene)
        if scene in ("darien-death", "darien-wreck") and "FINAL slot 265 " in report:
            sys.exit(f"Taros slot 265 still present\n{report}")
        # The digest of a match with a result is of the ticks up to that result.
        actual = hashlib.sha256(path.read_bytes()[:16 + 144 * ticks]).hexdigest()
        if actual != trace:
            sys.exit(f"{scene} trace {actual} differs from {trace}\n{report}")


def play(renderer, backend, *args):
    """Use the menu and the live input clock, keeping the default window's entire picture."""
    # In play Software and Hardware 2D hand the packed desktop to the window.
    card = renderer == "full-3d"
    path = f"Renderer: {renderer} ({backend if card else 'packed desktop'})"

    def run(name, steps, digest, *facts, stored=None, plain=None):
        """Pin Software's picture, and hold the card's to it.

        `stored` starts with a renderer from the player's options. `plain` is
        the steps and the stored renderer of the same play in Software.
        """
        def once(name, steps, digest, chosen, stored, *facts, **options):
            named = [] if stored else [f"--renderer={chosen}"]
            preferences = {"open-annihilation.renderer": stored} if stored else None
            return check([*args, "--seed", "7", *named], name, steps, digest, *facts,
                         preferences=preferences, **options)

        if not card:
            return once(name, steps, digest, renderer, stored, *facts)
        drawn, software = [], []
        report = once(name, steps, None, renderer, stored, *facts, snapshot=True, pictures=drawn)
        steps, stored = plain or (steps, None)
        once(f"{name} in Software", steps, digest, "software", stored, pictures=software)
        beside_software(name, *drawn, *software)
        return report

    king = [None, click(121, 298), click(563, 432), None, click(256, 185), None, None]
    walk = run("walk from Play", king + [click(320, 185)] + [None] * 55,
               "74f016bf303ef90571c225517635dd7e91070bd790cec3ed6ed2a3f38803cc00",
               path, "Selected slot 127", "MOVE slot 127 final XYZ 42555000,4063232,199304480 arrived at tick 46")
    if walk.count("Renderer: ") != 1 or walk.count("Card scene: 640x480, ") != card:
        sys.exit(f"Unexpected presentation during the walk\n{walk}")
    # The menu dims the battle and empties the unit card. Settings stands across from Resume.
    run("pause over selection", king + [key(1073741882, 58), None, None],
        "40f1d6844dd297b2f3e281069bac6f403161e561b62377b7d22363891d53b770",
        path, "F2Menu at 13,116 opened at tick 5.")
    if renderer in ("software", "full-3d"):
        # Keep the king selected while changing Graphics, then issue the move without restarting.
        # The battle menu uses the shared settings pages. Save and Load sit in that
        # menu, so the renderer row is pressed directly rather than reached by Tab.
        def switch(button):
            # Settings stands on the menu's lower stone, across from Resume.
            graphics = [key(1073741882, 58), click(76, 278), click(135, 166), click(button, 205)]
            return king + graphics + [click(518, 377), key(27, 41), click(320, 185)] + [None] * 100

        to_software = switch(279), "full-3d"
        steps, source = to_software if renderer == "software" else (switch(444), "software")
        switched = run("change renderer in play", steps,
                       "e1ec2d7a0c7e0198774bfa0b8628a49c6a4d69fd2523743f1613f5b3cb29a6d7",
                       "F2Menu closed at tick 5.", "arrived at tick 47", "Tick 100: state 891be1fa",
                       stored=source, plain=to_software)
        paths = [line for line in switched.splitlines() if line.startswith("Renderer: ")]
        if (len(paths) < 2 or paths[0].split()[1] != source or set(paths[1:]) != {path} or
                switched.count("Skirmish battle at tick 1,") != 1):
            sys.exit(f"Unexpected renderer change during play\n{switched}")
    chapter = darien_steps() + [key(13, 40), click(192, 216), click(260, 180), None, None]
    run("move in Darien", chapter,
        "82550b3ce66c32a1cefce902e9f2939e669d1ea6710f006707ff7ac747b1f65f",
        path, "Selected slot 72", "MOVE slot 72 Move_Ground target XYZ 81002496,5242880,179044352")


if __name__ == "__main__":
    if sys.argv[1] == "tall":
        # The tallest battlefield shows the most ground at once.
        renderer = sys.argv[2]
        check([*sys.argv[3:], "--terrain", "Abnar's Terrace", "--resolution", "640x2048",
               "--match-ticks", "100", "--seed", "7", f"--renderer={renderer}", "--check-live-renderer"],
              "tall battlefield", [None], None, "Battle view: 640x2048", "Turned view: 512x2000 at zoom 1, ",
              " ground triangles, 1 models, 5 sprites, 1 shadows, 0 points, 0 lines.",
              turned=True, size=(640, 2048), without=("Without a place in the turned view",))
    elif sys.argv[1] == "play":
        play(*sys.argv[2:])
    else:
        main(*sys.argv[1:])
