#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Start a skirmish twice through the menu and follow the local commander."""

import hashlib
import json
from pathlib import Path
import re
import sys
import tempfile

from battle_steps import check, click, key


# Full PPM and OAT1 hashes for the same seed and move queue, including the
# last tick when a result interrupts a longer request.
BASE_TRACE = "4179e5e7f92b12182dca8c0de3d0ac311356b9254036a6052258f6b5dabf894f"
FRAMES = {
    "spells-early": (10, None, "b3b4e1e30fd76c3d27657b28e15a806e974c9135660f0fd2832731f68a8aa564",
                     "3e7ea526f3e4c5212fc261461db887240f368474763722a0c959c21e9c58a633"),
    "spells-ready": (2400, None, "2f06e892c27c0ee02fa4c730f488cd8d3e8899f6dfb0d28c4b4d53f4f43c44f4",
                     "1bdc91ed0ac027949c93eebda0f0fc2b98b3fda256d662b2b6928d769a529d3e"),
    "aramon": (3000, 54, "a50aebfa31dc5880bf4da816830820ef37c7657b43c63b3778c8b0de51040698", BASE_TRACE),
    "taros": (3000, 285, "d0e4d802669fd8e7e24c3616fbfa3e350ab0c7125cad51d5647c9ba4baf4beb7", BASE_TRACE),
    "factory": (6000, 54, "4fa266c1fad85600cba8dc7c460fc4ab99c15b9b74f46f5640edf39875e9e3d9",
                "cbc908a2ecd8f4debbb4c3d83715493f717444dd8b038508e409ec0ea0c86cf8"),
    "siege": (4500, 75, "054aa9006a494c16cc784cecc0737db32cb80b51b206f2cad962a27f0e11cb2c",
              "f8dd611ac19ac218bd6c9eaee6126fb0b6d6fb39f80a89cbf346d85a9dc2e477"),
    "duel": (5292, 277, "4b414eacb20428eb4685add28efa0abe1c19ec2648c28e0989ea68e0633bcb0d",
             "fb0539ec7086f94403f2d8cbb957a21845c64d008c8b69e5c9517d019a5df705"),
    "remains": (5300, 277, "f4d66eb49b44eada0e0e8d6bb705d81412731e107ddd5f43b19bef4c94140c96",
                "27bef014b3c042ce000d23470a2e69e8f2c9b4d5902f243e9e91c11e8c9ab581"),
    "ruins": (6000, 277, "fa453e52f0af43010c3b8b14b42a5c05071413e3360afec9367083a5e0230042",
              "bd5ebd0be01768b11610c724f6d82cebb0f97e32db6c502c3c6bbf84d8e4525b"),
    "Victory": (4530, None, "2788566e5d430117c684b6a537b5e3e101b9f356dc3581fd4ff5faeb2404dc4e",
                "d22a28509b58b1ff85118c7c3e93d190712a1fc8997c15bb875c70905e0173e1"),
    "Defeat": (4980, None, "717d1af93fc285c0d779a902e80c6b6b2c672612f993af035ebf1f09447bd49d",
               "8700d3f6a0697a1f652f8bc06ce5147b4fdb17adb85759420d2d41fc3fea7f53"),
}


def frame(command, name, moves, *facts, terrain="Inner Circle", **options):
    """The camera can change without changing a single tick of either route."""
    ticks, focus, picture, digest = FRAMES[name]
    display = dict(options)
    if moves:
        display["moves"] = moves
    requested = 6000 if name in ("Victory", "Defeat") else ticks
    if focus is not None:
        display["view_unit"] = focus
    ladder = [f"Renderer ladder: {mode}, 0 differing pixels."
              for mode in ("software", "hardware-2d", "legacy-3d", "full-3d")]
    with tempfile.TemporaryDirectory() as folder:
        trace = Path(folder) / "battle.oat"
        report = check([*command, "--terrain", terrain, "--seed", "7", "--check-renderer-ladder",
                        "--resolution", "640x480", "--match-ticks", str(requested), "--trace-digest", trace],
                       name, [None], picture, f"Ticks run: {ticks} of {requested}.", *ladder, *facts,
                       display=display)
        data = trace.read_bytes()
        actual = hashlib.sha256(data).hexdigest()
        if len(data) != 16 + 144 * ticks or actual != digest:
            sys.exit(f"{name} trace {actual} ({len(data)} bytes) differs from {digest} at tick {ticks}")
        return report


def battle_frame(name, orders, command):
    """Check both bases or the uninterrupted gate attack, without a retreat."""
    script = json.loads(Path(orders).read_text(encoding="utf-8"))
    if name.startswith("spells-"):
        frame(command, name, [], "Selected local units: 1.", "Build menu: ARAWALL ARANGATE",
              terrain="Abnar's Terrace", select_visible=script["select_visible"])
        return
    moves = script["moves"]
    if name in ("aramon", "taros", "factory"):
        frame(command, name, moves, "FINAL slot 98 ARAAT ", "FINAL slot 285 TARCASTL ",
              "FINAL slot 225 TARBLACK ", "FINAL slot 227 TARTROOP ", "FINAL slot 264 TARTB ")
    elif name == "siege":
        frame(command, name, moves, "FINAL slot 75 ARANGATE ", "units 4, players 2, projectiles 1")
    else:
        report = frame(command, name, moves, "Feature model 5 at 365,232", "FINAL slot 54 ARAKING ",
                       "FINAL slot 277 TARNECRO ")
        if "FINAL slot 75 " in report:
            sys.exit(f"The fallen gate is still present\n{report}")


def result_orders(flight, victory):
    """Fight near the enemy monarch and leave a retreat after the expected end."""
    moves = json.loads(Path(flight).read_text(encoding="utf-8"))["moves"]
    retreat = moves.pop()
    retreat["tick"] = 5500
    if victory:
        moves[-1].update(x=142, build="ARAAT")
    return moves, retreat


def result(flight, command, victory):
    """Stop on the first result even with a later order waiting."""
    moves, retreat = result_orders(flight, victory)
    outcome, survivor, fallen = ("Victory", "54 ARAKING", "277") if victory else (
        "Defeat", "277 TARNECRO", "54")
    report = frame(command, outcome, [*moves, retreat], f"FINAL slot {survivor} ",
                   f'text "{outcome}": its text is drawn.')
    result = re.findall(r"^(Victory|Defeat) at tick (\d+)\.", report, re.MULTILINE)
    if result != [(outcome, str(FRAMES[outcome][0]))]:
        sys.exit(f"Expected one {outcome}\n{report}")
    ticks = int(result[0][1])
    if not moves[-1]["tick"] < ticks < retreat["tick"] or "Order after tick 5500:" in report:
        sys.exit(f"The battle did not end between the last two orders\n{report}")
    if f"FINAL slot {fallen} " in report:
        sys.exit(f"The losing monarch survived\n{report}")


def contact(command, hover):
    """Leave the tower early and meet the computer's defenders at their factory."""
    if hover:
        x, z, ticks = 21, 162, 6000
        route = [(690, 154, 164), (1969, 154, 135), (2299, 162, 131), (2459, 162, 36), (3499, 133, 36)]
        facts = ("Defeat at tick 5340.", "Ticks run: 5340 of 6000.", "FINAL slot 277 TARNECRO ")
    else:
        x, z, ticks = 37, 165, 3000
        route = [(420, 154, 164), (1580, 154, 135), (1890, 162, 131), (1990, 162, 36)]
        facts = ("FINAL slot 223 TARCASTL ", "FINAL slot 189 TARTROOP ", "Ticks run: 3000 of 3000.")
    orders = [{"tick": 1, "slot": 54, "x": x, "z": z, "build": "ARAAT"}]
    orders.extend(dict(tick=t, slot=54, x=col, z=row) for t, col, row in route)
    report = check([*command, "--terrain", "Inner Circle", "--seed", "7", "--match-ticks", str(ticks),
                    "--resolution", "640x480"], "hover" if hover else "stationary attack", [None], None,
                   "Order after tick 1: BUILD ARAAT", *facts, display={"moves": orders}, snapshot=True)
    if hover:
        if "FINAL slot 54 " in report:
            sys.exit(f"The defeated commander survived the hover route\n{report}")
        return
    if not re.search(r"^Tick 2800: .*projectiles [1-9]\d*$", report, re.MULTILINE):
        sys.exit(f"No projectile in flight at tick 2800\n{report}")
    health = re.findall(r"^(?:LIVE|FINAL) slot 54 ARAKING .* health (\d+)$", report, re.MULTILINE)
    if len(health) != 2 or not 0 < int(health[1]) < int(health[0]):
        sys.exit(f"Expected a surviving wounded commander\n{report}")


def main(command):
    """The menu seeds each match independently, so follow its actual slot."""
    play = click(563, 432)
    escape = key(27, 41)
    steps = [None, click(121, 298), play, None, click(256, 185), None, None, key(97, 4), click(336, 185)]
    steps += [None] * 70 + [key(109, 16), click(320, 185)]
    steps += [None] * 90 + [escape, None, play, None, click(256, 185), None, None]
    # Let go off the first icon, then press and release on the tower across two frames.
    steps += [click(32, 404)[:2], click(224, 404)[::2], click(224, 404)[:2],
              click(224, 404)[2:], None, click(336, 185)]
    steps += [None] * 100 + [escape, click(78, 432)]
    report = check(command, "skirmish restart", steps, None, "OA screen mainmenu1")
    for fact in ("Ready for play.", "Skirmish battle at tick 1, visible units 1.",
                 " ARAKING #14 XYZ ", " TARNECRO #59 XYZ "):
        if report.count(fact) != 2:
            sys.exit(f"Expected two starts with {fact!r}\n{report}")
    king = re.search(r"^LIVE slot (\d+) ARAKING ", report, re.MULTILINE)
    if not king or f"Selected slot {king[1]}\n" not in report:
        sys.exit(f"Could not select the local commander\n{report}")
    if ("UnitCommand Attack" not in report or "UnitCommand Move" not in report or
            f"ATTACK slot {king[1]} Suppress target XYZ 44040192,4063232,199229440" not in report):
        sys.exit(f"The commander did not receive the attack and move bindings\n{report}")
    move = f"MOVE slot {king[1]}"
    if (f"{move} Move_Ground target XYZ 42991616,4063232,199229440" not in report or
            not re.search(rf"^{move} final XYZ .* arrived at tick [1-9]\d*$", report, re.MULTILINE)):
        sys.exit(f"The commander did not reach the requested ground area\n{report}")
    second = re.findall(r"^LIVE slot (\d+) ARAKING ", report, re.MULTILINE)[-1]
    if (report.count("Build selected ") != 1 or "Build selected ARAAT" not in report or
            f"BUILD ARAAT slot {second} MobileBuild target XYZ 44040192,4063232,199229440" not in report):
        sys.exit(f"The second commander did not receive the tower order\n{report}")


if __name__ == "__main__":
    if sys.argv[1] in ("--contact", "--hover"):
        contact(sys.argv[2:], sys.argv[1] == "--hover")
    elif sys.argv[1] == "--frame":
        battle_frame(sys.argv[2], sys.argv[3], sys.argv[4:])
    elif sys.argv[1] in ("--defeat", "--victory"):
        result(sys.argv[2], sys.argv[3:], sys.argv[1] == "--victory")
    else:
        main(sys.argv[1:])
