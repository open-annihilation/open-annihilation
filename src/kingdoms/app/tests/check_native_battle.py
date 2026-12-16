#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Compare installed skirmish and story snapshots with the same camera and trace checks."""

import hashlib
import json
from pathlib import Path
import sys
import tempfile

from battle_steps import DARIEN_FRAME, check, darien_steps


def main(scene, tower, renderer, comparison, *args):
    """Require the chosen backend, the actual encounter and the entire matching trace."""
    split = args.index("--")
    backends = args[:split]
    command = [*args[split + 1:], "--seed", "7", f"--renderer={renderer}", comparison]
    turned = comparison == "--check-live-renderer"
    display = {}
    moves = ()
    facts = [f"Renderer ladder: {renderer}, 0 differing pixels."]
    ticks = 100
    if scene in ("aramon", "taros", "factory-late"):
        steps = [None]
        command += ["--terrain", "Inner Circle", "--resolution", "640x480"]
        display = json.loads(Path(tower).read_text(encoding="utf-8"))
        facts += ["Tick 3000: state be9bf537, units 7, players 2, projectiles 0",
                  "FINAL slot 98 ARAAT #2", "FINAL slot 285 TARCASTL #40"]
        ticks = 3000
        trace = "4179e5e7f92b12182dca8c0de3d0ac311356b9254036a6052258f6b5dabf894f"
        if scene == "aramon":
            facts += ["Viewing seat 0, slot 54, build remaining 0.", "Model slot 98 at 304,224"]
            frame = "a50aebfa31dc5880bf4da816830820ef37c7657b43c63b3778c8b0de51040698"
            view, mixed, standing, triangles = "248,2377 pixels, visible units: 2", 53, 1, 489
        else:
            display.update(view_unit=285)
            facts += ["Viewing seat 1, slot 285, build remaining 0.", "Model slot 285 at 256,217"]
            if scene == "taros":
                facts += ["Model slot 225 at 255,344", "FINAL slot 225 TARBLACK #37"]
                frame = "d0e4d802669fd8e7e24c3616fbfa3e350ab0c7125cad51d5647c9ba4baf4beb7"
                view, mixed, standing, triangles = "2064,184 pixels, visible units: 4", 31, 9, 300
            else:
                ticks = 6000
                facts += ["Tick 6000: state 77e70095, units 9, players 2, projectiles 0",
                          "Model slot 227 at 216,385", "FINAL slot 179 TARSHIP #64"]
                frame = "9afe7d7a2e35850e6f66ac09692ba16fce12689c516400918c3029243381751b"
                trace = "cbc908a2ecd8f4debbb4c3d83715493f717444dd8b038508e409ec0ea0c86cf8"
                view, mixed, standing, triangles = "2064,184 pixels, visible units: 2", 35, 1, 506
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
                frame = "9ecb0113b35666b6ac407bc1767bc260ab1ff152e8b16941479d90eb8c7f1976"
            trace = "ee02026473d4c3ee7491b16242614cb22310706e8e5d8aeace59a642dac06dd0"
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
                trace = "ab59e5de7f4ebcf0030d28b667eb3b1a665df9f3ffbc2e04408a5f4ed00a0acd"
                facts += ["Model slot 240 at 294,173", "health 515 seat 1 orders Attack_Melee",
                          "Linked shot pictures: 3."]
                view, mixed, standing, triangles = "951,2228 pixels, visible units: 5", 42, 8, 398
            elif scene == "darien-death":
                ticks = 226
                frame = "92c1e58db606796c5a5a8c0b26031a78328f7a41e3a3306e109b4e3cc3f39484"
                trace = "59dbc76b48623cc745e5578285d0dda1bb663a99139023b63e6d447310944dbc"
                facts.append("Feature model 63 at 285,220 layers 268,165..319,236")
                view, mixed, standing, triangles = "957,2186 pixels, visible units: 2", 46, 6, 398
            elif scene == "darien-wreck":
                ticks = 300
                frame = "071df7fa7794c008cfb445a67c31a9080cd3d2dded95893940ea6b25c79c37f7"
                trace = "fec4ffa44e9b38a40f18c1d7ac60c9cca0048d4b13e49ea9c51e5cfb55f9eff5"
                facts += ["Tick 300: state 366cc451, units 61, players 3, projectiles 0",
                          "Feature model 63 at 268,338 layers 251,283..302,354 empty shadow none"]
                view, mixed, standing, triangles = "974,2068 pixels, visible units: 2", 66, 5, 568
            else:
                sys.exit(f"Unknown scene {scene}")

    facts += [f"Battle view: 640x480 at {view}.", f"Mixed shroud cells: {mixed}.",
              f"Ticks run: {ticks} of {ticks}."]
    if turned:
        facts += [f"Standing pictures: {standing}.", f"Posed triangles: {triangles}.",
                  "Turned terrain: stable at the same focus."]
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "battle.oat"
        command += ["--match-ticks", str(ticks), "--trace-digest", path]
        report = check(command, scene, steps, None if turned else frame, *facts,
                       moves=moves, display=display, turned=turned)
        if not any(f"Renderer: {renderer} ({backend})" in report.splitlines() for backend in backends):
            sys.exit(f"Unexpected renderer for {scene}\n{report}")
        if scene in ("darien-death", "darien-wreck") and "FINAL slot 240 " in report:
            sys.exit(f"Taros slot 240 still present\n{report}")
        actual = hashlib.sha256(path.read_bytes()).hexdigest()
        if actual != trace:
            sys.exit(f"{scene} trace {actual} differs from {trace}\n{report}")


if __name__ == "__main__":
    main(*sys.argv[1:])
