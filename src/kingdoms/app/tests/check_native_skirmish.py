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


def secondary(x, y):
    """Click with the secondary pointer button."""
    move, press, release = click(x, y)
    return [move, dict(press, button="right"), dict(release, button="right")]


def controls(command):
    """Scroll from the start, then exercise the live selection and modal controls."""
    start = [None, click(121, 298), click(563, 432), None]
    right = key(1073741903, 79)

    camera = start + [click(639, 230)[:1], None, click(300, 185)[:1], [right[0]], [right[1]]]
    check(command, "scroll and centre", camera + [secondary(565, 89)], None,
          "Scrolled view to 368,2824 at tick 3.", "Scrolled view to 400,2824 at tick 4.",
          "Scrolled view to 448,2824 at tick 6.", "Radar view at 1632,2439.")

    ctrl = key(1073742048, 224)
    select_all = [ctrl[0]] + key(97, 4) + [ctrl[1]]
    king = start + [click(256, 185), None, None]
    # In the other interface mode, a left click on open ground deselects.
    # Select the king again before giving the move with the secondary button.
    right_move = king + [click(320, 185), None, click(256, 185), None, secondary(320, 185)]
    report = check(command, "secondary move", right_move + [None] * 90, None,
                   preferences={r"InterfaceOptions\UseLeftClickIface": 0})
    counts = re.findall(r"^Selected local units: (\d+)\.", report, re.MULTILINE)
    if counts != ["1", "0", "1"] or report.count("Move_Ground target") != 1:
        sys.exit(f"Unexpected right-click interface orders\n{report}")
    check_arrival(report)

    # Store the king, recall an empty group, then order the restored selection.
    one = key(49, 30)
    zero = key(48, 39)
    shift = key(1073742049, 225)
    alt = key(1073742050, 226)
    for modifier, digit, empty in ((ctrl, one, zero), (alt, zero, one)):
        store = [modifier[0]] + digit + [modifier[1]]
        add = [modifier[0], shift[0]] + digit + [shift[1], modifier[1]]
        steps = king + [store, empty, digit, empty, add, click(320, 185)] + [None] * 90
        report = check(command, "store and recall squad", steps, None)
        counts = re.findall(r"^Selected local units: (\d+)\.", report, re.MULTILINE)
        if counts != ["1", "0", "1", "0", "1"]:
            sys.exit(f"Unexpected squad selections {counts}\n{report}")
        check_arrival(report)

    # No factory is present at the start. Add the monarch, then select the visible roster.
    factory = [ctrl[0]] + key(102, 9) + [ctrl[1]]
    monarch = [ctrl[0], shift[0]] + key(109, 16) + [shift[1], ctrl[1]]
    visible = [ctrl[0]] + key(117, 24) + [ctrl[1]]
    matching = [ctrl[0]] + key(122, 29) + [ctrl[1]]
    filtered = king + [factory, monarch, factory, visible, matching, click(320, 185)] + [None] * 90
    report = check(command, "filter the local roster", filtered, None)
    counts = re.findall(r"^Selected local units: (\d+)\.", report, re.MULTILINE)
    if counts != ["1", "0", "1", "0", "1", "1"]:
        sys.exit(f"Unexpected roster selections {counts}\n{report}")
    check_arrival(report)

    # A minimap order takes effect on the press, before the mouse button comes up.
    report = check(command, "minimap order", king + [click(565, 89)[:2]], None)
    selected = re.search(r"^Selected slot (\d+)", report, re.MULTILINE)
    if not selected or f"MOVE slot {selected[1]} Move_Ground target XYZ " not in report:
        sys.exit(f"The minimap press did not move the selected unit\n{report}")
    orders = king + [key(103, 10), key(112, 19), click(320, 185), None, key(115, 22)]
    report = check(command, "guard, patrol and stop", orders + [None] * 90, None,
                   "UnitCommand Guard mode 7", "UnitCommand Patrol mode 9", "UnitCommand Stop mode 1")
    selected = re.search(r"^Selected slot (\d+)", report, re.MULTILINE)
    if not selected or f"ORDER slot {selected[1]} Patrol target XYZ 42991616,4063232,199229440" not in report:
        sys.exit(f"The patrol order did not reach the selected unit\n{report}")

    # A press released over a different order must leave the default ground move intact.
    attack = click(543, 201)
    patrol = click(611, 166)
    dragged = king + [attack[:2], None, patrol[::2], click(320, 185)]
    check_arrival(check(command, "cancel command drag", dragged + [None] * 90, None))
    # A press and release on the same button dispatches to the selected unit across frames.
    issued = king + [patrol[:2], None, patrol[2:], click(320, 185)]
    report = check(command, "patrol button", issued + [None] * 10, None)
    selected = re.search(r"^Selected slot (\d+)", report, re.MULTILINE)
    if not selected or f"ORDER slot {selected[1]} Patrol target XYZ 42991616,4063232,199229440" not in report:
        sys.exit(f"The command panel did not send the patrol order\n{report}")

    pause = key(1073741896, 72)
    menu = key(1073741882, 58)
    # Opening the menu interrupts an unfinished press but preserves the selected unit.
    interrupted = king + [patrol[:2], menu, None, key(27, 41), None, patrol[2:], click(320, 185)]
    report = check(command, "menu interrupts patrol press", interrupted + [None] * 90, None,
                   "F2Menu closed at tick")
    check_arrival(report)
    steps = start + [select_all, None, click(224, 405), secondary(160, 185), click(320, 185)]
    steps += [pause, menu] + [None] * 10 + [click(436, 278)] + [None] * 10 + [pause]
    report = check(command, "menu while paused", steps + [None] * 90 + [secondary(180, 190)],
                   None, "Placement cancelled.", "F2Menu at ", "Selected local units: 0.")
    ticks = re.findall(r"(?:Paused|opened|closed|Resumed) at tick (\d+)\.", report)
    if len(ticks) != 4 or len(set(ticks)) != 1:
        sys.exit(f"The dialog did not preserve the paused simulation clock\n{report}")
    check_arrival(report)


def construction(command):
    """A refused site leaves the tower armed for a second try."""
    steps = [None, click(121, 298), click(563, 432), None, click(256, 185), None, None]
    steps += [click(224, 405), click(256, 185), click(160, 185)[:1], click(160, 185)]
    report = check(command, "place tower", steps + [None] * 100, None, "Building site refused.")
    king = re.search(r"^LIVE slot (\d+) ARAKING ", report, re.MULTILINE)
    if not king or f"Place ARAAT from slot {king[1]}" not in report:
        sys.exit(f"Could not choose a tower for the selected king\n{report}")
    site = "33030144,4063232,199753728"
    order = f"ORDER slot {king[1]} MobileBuild target XYZ {site}"
    if report.count("MobileBuild") != 1 or report.find(order) < report.index("Building site refused."):
        sys.exit(f"The king did not issue one build after the refusal\n{report}")
    started = re.search(rf"^Construction slot (\d+) ARAAT XYZ {site} by slot {king[1]} "
                        r"remaining ([0-9.]+) at tick (\d+)", report, re.MULTILINE)
    if not started or started[1] == king[1] or not 0 < float(started[2]) < 1:
        sys.exit(f"No construction progress on the tower at the ordered site\n{report}")


def production(command):
    """Use both sets of portraits, then select and move the unit outside the Barracks."""
    king = [None, click(121, 298), click(563, 432), None, click(256, 185), None, None]
    ctrl = key(1073742048, 224)
    shift = key(1073742049, 225)
    one = key(49, 30)
    store = [ctrl[0]] + one + [ctrl[1]]
    add = [ctrl[0], shift[0]] + one + [shift[1], ctrl[1]]
    factories = [ctrl[0]] + key(102, 9) + [ctrl[1]]
    monarchs = [ctrl[0], shift[0]] + key(109, 16) + [shift[1], ctrl[1]]
    build = king + [store, click(352, 405), click(144, 185)] + [None] * 2400
    selected = build + [secondary(260, 205), click(144, 170), None]
    sword = click(96, 405)
    remove = secondary(96, 405)
    # Clear the entire request before the next tick, then train a single unit.
    train = selected + [sword + remove, None, sword] + [None] * 1100
    corner, _, release = click(194, 346)
    march = [click(86, 264)[:2], [corner], [release], None, click(295, 302)] + [None] * 220
    # Add the stored king to the soldier, replace with factories, add monarchs, recall the king.
    steps = train + march + [add, factories, monarchs, one]
    report = check(command, "Barracks and Swordsman", steps, None, snapshot=True)
    # The menu seeds a fresh match. Follow the actual builder and product slots.
    monarch = re.search(r"^LIVE slot (\d+) ARAKING ", report, re.MULTILINE)
    if not monarch or f"Place ARAKEEP from slot {monarch[1]}" not in report:
        sys.exit(f"The commander did not choose the Barracks\n{report}")
    site = "31981568,4063232,199229440"
    if f"ORDER slot {monarch[1]} MobileBuild target XYZ {site}" not in report:
        sys.exit(f"The Barracks order missed the selected site\n{report}")
    builder = re.search(rf"^Construction slot (\d+) ARAKEEP XYZ {site} by slot {monarch[1]} "
                        r"remaining ([0-9.]+) at tick (\d+)", report, re.MULTILINE)
    if not builder or not 0 < float(builder[2]) < 1:
        sys.exit(f"The Barracks did not start construction\n{report}")
    soldier = re.search(rf"^Construction slot (\d+) ARASWORD XYZ \S+ by slot {builder[1]} "
                        r"remaining ([0-9.]+) at tick (\d+)", report, re.MULTILINE)
    if not soldier or not 0 < float(soldier[2]) < 1 or int(soldier[3]) <= int(builder[3]):
        sys.exit(f"The Barracks did not start training the Swordsman\n{report}")
    # Queue five, subtract three, then drag a fourth subtraction off its portrait.
    batch = [shift[0]] + sword + [shift[1]]
    queue = selected + [batch, remove, remove, remove, remove[:2], None, secondary(160, 405)[::2]]
    report_queue = check(command, "adjust the Barracks queue", queue + [None] * 2400, None)
    keep = re.search(r"^Construction slot (\d+) ARAKEEP ", report_queue, re.MULTILINE)
    produced = re.findall(r"^Construction slot (\d+) ARASWORD XYZ \S+ by slot (\d+) ",
                          report_queue, re.MULTILINE)
    if (not keep or len(produced) != 2 or len(set(produced)) != 2 or
            any(factory != keep[1] for _, factory in produced)):
        sys.exit(f"Expected two Swordsmen from the selected Barracks\n{report_queue}")

    chosen = []
    for event in report.splitlines():
        if event.startswith("Selected local units: "):
            chosen.append(set())
        elif event.startswith("Selected slot "):
            chosen[-1].add(event.split()[-1])
    king_slot, keep_slot, sword_slot = monarch[1], builder[1], soldier[1]
    if (len({king_slot, keep_slot, sword_slot}) != 3 or
            chosen != [{king_slot}, set(), {keep_slot}, {sword_slot}, {king_slot, sword_slot},
                       {keep_slot}, {keep_slot, king_slot}, {king_slot}]):
        sys.exit(f"Unexpected selections during production {chosen}\n{report}")
    move = f"MOVE slot {soldier[1]}"
    arrived = re.search(rf"^{move} final XYZ \S+ arrived at tick (\d+)$", report, re.MULTILINE)
    if (f"{move} Move_Ground target XYZ 41353216,4063232,206897152" not in report or
            not arrived or int(arrived[1]) <= int(soldier[3])):
        sys.exit(f"The trained Swordsman did not reach the destination\n{report}")


def attack(flight, command):
    """Reach the other monarch, centre both in view and target him by mouse."""
    moves = json.loads(Path(flight).read_text(encoding="utf-8"))["moves"]
    steps = [{"frame": 3102, "events": key(1073741903, 79) * 111 + key(1073741906, 82) * 129},
             {"frame": 3104, "events": click(263, 208)},
             {"frame": 3106, "events": click(152, 215)}]
    check([*command, "--terrain", "Inner Circle", "--seed", "7",
           "--resolution", "640x480", "--match-ticks", "3106"],
          "attack the opposing monarch", [None], None, "Selected slot 54",
          "ORDER slot 54 Attack_Chase target XYZ 138936320,4128768,38666240 target slot 277",
          "FINAL slot 54 ARAKING #14 XYZ 146204885,4128768,39029336 ",
          "FINAL slot 277 TARNECRO #59 XYZ 138936319,4128768,39321599 ",
          display={"steps": steps, "moves": moves}, snapshot=True)


# Full PPM and OAT1 hashes for the same seed and move queue, including the
# last tick when a result interrupts a longer request.
BASE_TRACE = "4179e5e7f92b12182dca8c0de3d0ac311356b9254036a6052258f6b5dabf894f"
FRAMES = {
    "target-barracks": (900, 54, "38bd8bf1603b2e1325504e044d161dd8cef33f8569d9f77429425e142979670d",
                        "a95fe7726fdacaa7456345515528ab0fff674eec3990c13f016c6aa4f120b0ee"),
    "target-tower": (900, 54, "509411875a700d7b9f79ee58b5e9cefa54ae31276db55ae0c99aaf7307c25eaf",
                     "223eb5d531d5e00566061a7e87dc37e97cd778e8b049657c479e9b7b76d29e52"),
    "target-cleared": (1800, 54, "71d4e364b5f564e68b06610d835dc0814ef887ea8376a66fe1ac8ffbdeaa8ed4",
                       "f51369b314ec97e97ed27fcb305b0ef53a7549e4cb2e3846bf3b319d06d5ed3f"),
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
    if name.startswith("target-"):
        barracks = name == "target-barracks"
        if barracks:
            moves[0]["build"] = "ARAKEEP"
        count = 2 if name == "target-cleared" else 1
        target = "108 ARAKEEP" if barracks else "98 ARAAT"
        frame(command, name, moves, f"Selected local units: {count}.", f"FINAL slot {target} ",
              select_visible=True)
    elif name in ("aramon", "taros", "factory"):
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
              click(224, 404)[2:], None, click(160, 185)]
    steps += [None] * 100 + [escape, click(78, 432)]
    report = check(command, "skirmish restart", steps, None, "OA screen mainmenu1")
    for fact in ("Ready for play.", "Skirmish battle at tick 1, visible units 1.",
                 " ARAKING #14 XYZ ", " TARNECRO #59 XYZ "):
        if report.count(fact) != 2:
            sys.exit(f"Expected two starts with {fact!r}\n{report}")
    check_arrival(report)
    king = re.search(r"^LIVE slot (\d+) ARAKING ", report, re.MULTILINE)
    if ("UnitCommand Attack" not in report or "UnitCommand Move" not in report or
            f"ORDER slot {king[1]} Suppress target XYZ 44040192,4063232,199229440" not in report):
        sys.exit(f"The commander did not receive the attack and move bindings\n{report}")
    second = re.findall(r"^LIVE slot (\d+) ARAKING ", report, re.MULTILINE)[-1]
    if (report.count("Place ") != 1 or f"Place ARAAT from slot {second}" not in report or
            f"ORDER slot {second} MobileBuild target XYZ 33030144,4063232,199753728" not in report):
        sys.exit(f"The second commander did not receive the tower order\n{report}")

    # Cross a frame boundary with the button held. The box starts on empty
    # ground and ends beyond the commander, so neither corner can select him.
    start = [None, click(121, 298), play, None]
    down = click(202, 119)[:2]
    crossing, _, release = click(308, 236)
    held = start + [down, [crossing]]
    before = check(command, "held selection box", held, None)
    if "Selected slot " in before or "MOVE slot " in before:
        sys.exit(f"Drag changed the selection or gave an order before release\n{before}")
    marched = check(command, "box and march", held + [[release], click(320, 185)] + [None] * 90,
                    None, "Selected local units: 1.")
    check_arrival(marched)


def check_arrival(report):
    """Check both the queued destination and the commander's final position."""
    king = re.search(r"^LIVE slot (\d+) ARAKING ", report, re.MULTILINE)
    if not king or f"Selected slot {king[1]}\n" not in report:
        sys.exit(f"Could not select the local commander\n{report}")
    move = f"MOVE slot {king[1]}"
    final = re.search(rf"^{move} final XYZ (-?\d+),(-?\d+),(-?\d+) arrived at tick [1-9]\d*$",
                      report, re.MULTILINE)
    if f"{move} Move_Ground target XYZ 42991616,4063232,199229440" not in report or not final:
        sys.exit(f"The commander did not reach the requested ground area\n{report}")
    x, y, z = map(int, final.groups())
    # The click is four map cells east. The walker stops within a cell of its goal.
    cell = 16 * 65536
    if abs(x - 42991616) > cell or y != 4063232 or abs(z - 199229440) > cell:
        sys.exit(f"The arrival report is outside the target cell's neighbourhood\n{report}")


if __name__ == "__main__":
    if sys.argv[1] == "--controls":
        controls(sys.argv[2:])
    elif sys.argv[1] == "--build":
        construction(sys.argv[2:])
        production(sys.argv[2:])
    elif sys.argv[1] == "--attack":
        attack(sys.argv[2], sys.argv[3:])
    elif sys.argv[1] in ("--contact", "--hover"):
        contact(sys.argv[2:], sys.argv[1] == "--hover")
    elif sys.argv[1] == "--frame":
        battle_frame(sys.argv[2], sys.argv[3], sys.argv[4:])
    elif sys.argv[1] in ("--defeat", "--victory"):
        result(sys.argv[2], sys.argv[3:], sys.argv[1] == "--victory")
    else:
        main(sys.argv[1:])
