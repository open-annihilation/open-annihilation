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

from battle_steps import check, click, key, secondary


def fixed_start():
    """Select fixed starts before Play so the camera and ground orders use the same locations."""
    return [None, click(121, 298), click(564, 137), click(563, 432), None]


def random_monarch():
    """Select the commander with the default starts used for the caption pictures."""
    return [None, click(121, 298), click(563, 432), None, click(256, 185), None, None]


def controls(command):
    """Scroll from the start, then exercise the live selection and modal controls."""
    start = fixed_start()
    right = key(1073741903, 79)

    camera = start + [click(639, 230)[:1], None, click(300, 185)[:1], [right[0]], [right[1]]]
    check(command, "scroll and centre", camera + [secondary(565, 89)], None,
          "Scrolled view to 368,2824 at tick 3.", "Scrolled view to 400,2824 at tick 4.",
          "Scrolled view to 448,2824 at tick 6.", "Radar view at 1632,2439.")

    ctrl = key(1073742048, 224)
    # Store before each edge scroll. Recalling a slot and scrolling one step
    # should reach that same point again, even when recalled out of order.
    slots = [key(1073741824 + scan, scan) for scan in range(62, 66)]
    saves = [[ctrl[0]] + slot + [ctrl[1]] for slot in slots]
    saves[0] = click(639, 230)[:1] + saves[0]
    order = [1, 3, 0, 2]
    report = check(command, "camera bookmarks", start + saves + [slots[i] for i in order], None)
    stops = re.findall(r"^Scrolled view to ([-0-9]+,[-0-9]+) at tick", report, re.MULTILINE)
    if len(stops) != 8 or len(set(stops[:4])) != 4 or stops[4:] != [stops[i] for i in order]:
        sys.exit(f"Camera bookmarks lost their positions: {stops}")

    select_all = [ctrl[0]] + key(97, 4) + [ctrl[1]]
    king = start + [click(256, 185), None, None]
    caption_steps = random_monarch()
    french = {r"InterfaceOptions\Language": "french"}
    # The selected king's action follows the saved language while the move is in progress.
    check(command, "French move caption", caption_steps + [click(320, 185), None, None], None,
          "MOVE slot 127 Move_Ground target", preferences=french,
          region=(240, 439, 141, 19, "8cbf5ca03ac25e601a39f55bb9df08dc88723b325b1092d1bfae1fb27b0e525b"))

    # Hovering the standing stones replaces the name, gauges and action without deselecting.
    stones = caption_steps + [click(122, 327)[:1], None]
    for name, point, digest in (
        ("Menhirs", (87, 339), "88b28472159548eef058937ecca0560dea80e17894b7101b462c8f2ebe0c75c9"),
        ("back to the monarch", (300, 185), "f8aed1a77a75cb8ad6c896af28af210d16e7235c3dbacfb6160abae4acc90edf"),
    ):
        check(command, name, stones + [click(*point)[:1], None, None], None, "Selected slot 127",
              preferences=french, region=(114, 439, 267, 33, digest))

    # The build strip covers part of the map. Follow the help box from the
    # Barracks name and cost to a stance, a spell and back to the mana total.
    # The map alone shows 2069/5000 at this point in the opening refill.
    hover = list(caption_steps)
    for label, x, y, picture in (
        ("Barracks", 352, 405, "3b07768599aa10ec41ab40ca90940dd5c929dfb3514b90b9c6016fb7d8853d25"),
        ("Offensive", 545, 362, "13bb3433c4303a792b488e14023535d139764dd18c8ea66a61bbbfe43cc74fea"),
        ("Lightning", 543, 322, "ec196866b8b80bac1c49948724ea36d7d36bb33327c8a3a1ac43c296a17097a3"),
        ("Mana", 256, 185, "c8e7078abe5eaea219e9ed5fef33762e223cd3e3cfe3af232d9f7b5d5ed7e757"),
    ):
        hover += [click(x, y)[:1], None]
        check(command, f"{label} help", hover, None, region=(526, 397, 104, 34, picture))

    # Change stance during a move, then rebuild the panel from the selected king.
    # The installed row has three 29-pixel buttons with six pixels between them.
    stances = (
        ("offensive", [545], "9367ac7c5ed206b97ae1cf86e1dd57ac3aaa57878f7675867390012a52c1d067"),
        ("passive", [613], "c858ffdeac23dc21cd8d362726a0666d6583f8068edae013190d7c4c74d22955"),
        ("defensive", [545, 613, 578], "4d5e455b5143d8a836ee8822b74b0aa4acaee2ba83ad4b2c16cac687a2c957fc"),
    )
    for stance, buttons, row in stances:
        steps = king + [click(320, 185), None, None]
        for x in buttons:
            steps += [click(x, 362), None, None, None]
        steps += [None] * 60 + [secondary(171, 189), None, select_all, None, None]
        report = check(command, f"{stance} stance", steps, None, "Selected local units: 0.",
                       region=(529, 349, 99, 29, row))
        check_arrival(report)

    # In the other interface mode, a left click on open ground deselects.
    # Select the king again before giving the move with the secondary button.
    def check_secondary_move(name, before_move, **profile):
        move = [click(320, 185), None, click(256, 185), None, secondary(320, 185)]
        report = check(command, name, king + before_move + move + [None] * 90, None, **profile)
        counts = re.findall(r"^Selected local units: (\d+)\.", report, re.MULTILINE)
        # Closing the menu reports the current selection again.
        expected = ["1", "1", "0", "1"] if before_move else ["1", "0", "1"]
        if counts != expected or report.count("Move_Ground target") != 1:
            sys.exit(f"Unexpected right-click interface orders in {name}\n{report}")
        check_arrival(report)

    check_secondary_move("secondary move", [],
                         preferences={r"InterfaceOptions\UseLeftClickIface": 0})
    # Open F1 Options with the king selected, scroll down in Controls, turn
    # off Left-click orders and accept. Escape resumes the same battle.
    # The order row stays on the shared Controls page, beside Save and Load.
    with tempfile.TemporaryDirectory() as folder:
        profile = Path(folder) / "preferences.conf"
        scroll = click(412, 290)[:1] + [dict(kind="wheel", dx=0, dy=-9)]
        change = [key(1073741882, 58), click(88, 204), scroll,
                  click(518, 268), click(518, 377), key(27, 41)]
        check_secondary_move("change order button", change, preferences_file=profile)
        check_secondary_move("reload order button", [], preferences_file=profile)

    # An accepted interface change must reach the very first order and survive Restart.
    for initial in (0, 1):
        for accept in (False, True):
            edit = [click(490, 420), click(447, 289), click(500, 368) if accept else click(139, 368)]
            order = [None, click(256, 185), None, None, click(320, 185), None, None]
            restart = [key(1073741882, 58), click(256, 204), click(325, 200)]
            # The installed options screen belongs to the editable room. The landed
            # room's Options button opens the shell settings page.
            report = check(command, f"interface {initial} accept {accept}",
                           [None, *edit, *start[2:4], *order, *restart, *order], None,
                           preferences={r"InterfaceOptions\UseLeftClickIface": initial},
                           menu="battlemenusingle")
            battles = report.split("Skirmish battle at tick 1,")[1:]
            if len(battles) != 2:
                sys.exit(f"Expected two starts with the edited room\n{report}")
            move = bool(initial) != accept
            for battle in battles:
                counts = re.findall(r"^Selected local units: (\d+)\.", battle, re.MULTILINE)
                if counts != (["1"] if move else ["1", "0"]) or battle.count("Move_Ground target") != int(move):
                    sys.exit(f"Wrong interface after Options or Restart\n{report}")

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

    attack = click(543, 201)
    patrol = click(611, 166)
    # Move off Patrol without pressing. A new help field replaces the previous caption.
    over_patrol = caption_steps + [patrol[:1], None]
    for name, point, digest in (
        ("En patrouille", patrol, "08a925ed7f26c5f3378ee9926c62fbb3c9671eeda4baf6018e3dc16afe8ea131"),
        ("Eclair", click(543, 322), "9e9bbde2df64f4a29b09f048264cedaece73930aca0ff8da59ea54fb80271c70"),
        ("crystal rates", click(578, 449), "347f10993347387ebd039c4039e16acbb205a7cb41a1f39fc528b7fe67f804b2"),
        ("button gap", click(593, 165), "bd1fd0f8b3f4bb65895942a8d298a1d2ca55a55e20903b5ec7f42a68f6b2302c"),
    ):
        check(command, name, over_patrol + [point[:1], None, None], None, "Selected slot 127",
              preferences=french, region=(526, 397, 104, 34, digest))

    # A press released over a different order must leave the default ground move intact.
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
    paused = caption_steps + [menu, None]
    check(command, "Reprendre partie", paused + [click(436, 278)[:1], None, None], None,
          "F2Menu at 13,116 opened at tick 5.", preferences=french,
          region=(137, 279, 238, 35, "33d787ed6dcdab17e5be288530feea90e43ec965b60f1d3512e3245271e27355"))
    check(command, "Quitter partie", paused + [click(255, 201), None, click(255, 202)[:1], None, None],
          None, "Exit menu at 124,126 opened at tick 5.", preferences=french,
          region=(210, 271, 89, 31, "1ba3d22939009aacfb58e3b2d6510e040dda5f03d4211823f9071fdd2eb16f02"))

    # A paused camera resumes at the pointer's current position. Check both
    # directions, including motion handled by Settings while it covers the menu.
    edge = click(639, 230)[:1]
    cancel = key(27, 41)
    steps = start + [edge, menu, click(436, 278), None, None]
    report = check(command, "resume away from edge", steps, None, "Scrolled view to ",
                   "F2Menu closed at tick")
    if "Scrolled view to " in report.split("F2Menu closed at tick")[1]:
        sys.exit(f"Camera kept scrolling after clicking Resume\n{report}")
    steps = start + [menu, click(88, 204), edge, cancel, cancel, None]
    report = check(command, "resume at edge", steps, None, "OA screen oa_settings",
                   "F2Menu closed at tick")
    if "Scrolled view to " not in report.split("F2Menu closed at tick")[1]:
        sys.exit(f"Camera missed the pointer at the edge after Settings\n{report}")
    # Opening the menu interrupts an unfinished press but preserves the selected unit.
    interrupted = king + [patrol[:2], menu, None, cancel, None, patrol[2:], click(320, 185)]
    report = check(command, "menu interrupts patrol press", interrupted + [None] * 90, None,
                   "F2Menu closed at tick")
    check_arrival(report)
    # A release inside a dialog belongs to that dialog. The first order after
    # Resume must work even when it uses the opposite mouse button.
    for layout, press, order in (
        (1, secondary(565, 89), click(320, 185)),
        (0, click(320, 185), secondary(320, 185)),
    ):
        steps = king + [press[:2], menu, press[2:], cancel, order]
        report = check(command, f"release during pause, layout {layout}", steps + [None] * 90,
                       None, "F2Menu closed at tick",
                       preferences={r"InterfaceOptions\UseLeftClickIface": layout})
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
    steps = random_monarch()
    tower = click(224, 405)
    preview = steps + [tower[:1], None]
    language = {r"InterfaceOptions\Language": "french"}
    check(command, "Tour de guet and cost", preview + [None] * 3, None, "Selected slot 127",
          preferences=language,
          region=(526, 397, 104, 34, "b44829f4d0fa672db6969ee8d226925a087295b142da303d82b295d5cc7fe27e"))
    check(command, "French monarch name", preview + [None] * 3, None, "Selected slot 127",
          preferences=language,
          region=(114, 439, 126, 20, "e34829ea3a67889d2449326ac440322fa3f94f460551079bb6b40ec5e948eee1"))
    check(command, "mana after leaving the build menu", preview + [click(300, 185)[:1], None, None],
          None, "Selected slot 127", preferences=language,
          region=(526, 397, 104, 34, "687462f4952db6d3e38d31b0b119eb16edf3a5be3555d03cad9c9b2a354a1446"))
    steps = fixed_start() + [click(256, 185), None, None]
    steps += [tower, click(256, 185), click(160, 185)[:1], click(160, 185)]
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
    king = fixed_start() + [click(256, 185), None, None]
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
    # He is selectable in the lower-left of the play area about 450 frames
    # after the train click. By 700 frames he has walked out of the window,
    # and the birth box (125, 200)-(185, 320) never contains him.
    # A press on the left edge of the play area scrolls the camera, so the
    # later click would order a cell two columns west of (295, 302).
    train = selected + [sword + remove, None, sword] + [None] * 450
    corner, _, release = click(200, 400)
    march = [click(32, 240)[:2], [corner], [release], None, click(295, 302)] + [None] * 220
    # Add the stored king to the soldier, replace with factories, add monarchs, recall the king.
    # The searched walk reaches the click at tick 3101, after those selections.
    steps = train + march + [add, factories, monarchs, one] + [None] * 400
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
    # The Swordsman face should now match two ordinary clicks. Once both
    # leave the Barracks the portrait must match its empty state again.
    two = "3888eddffecd76ffe9009f459497434d682f47bddb50e559f793b40e71081731"
    empty = "0c99b0f7f10288e0039ca4dd95e2f8fc309055031ad78e814360c13ba4ddd6b6"
    check(command, "two Swordsmen queued", queue + [None], None, region=(64, 384, 64, 48, two))
    report_queue = check(command, "adjust the Barracks queue", queue + [None] * 2400, None,
                         region=(64, 384, 64, 48, empty))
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


def mind_control(command):
    """Train a Mind Mage, switch to Area Mind Control and catch the expanding purple rings."""
    # The hall raised at tick 1 is slot 131. The mage it trains is slot 11.
    # He finishes at the left of the opening view: model anchor (13, 166),
    # sprite covering about (0, 139) to (50, 192). A click on the hall misses him.
    moves = [dict(tick=1, slot=54, x=34, z=164, build="TARHELL"),
             dict(tick=12510, slot=131, x=41, z=164, build="TARMIND")]
    steps = [dict(frame=20900, events=click(30, 165)), dict(frame=20910, events=click(578, 322)),
             dict(frame=20915, events=key(97, 4)), dict(frame=20920, events=click(402, 265))]
    # The eastern arcs cross open ground, clear of the caster, buildings and pointer.
    check([*command, "--terrain", "Inner Circle", "--resolution", "640x480", "--match-ticks", "21110"],
          "Area Mind Control", [None], None, "Selected spell 1 for slot 11.",
          "ORDER slot 11 Suppress target XYZ 38928384,4128768,177209344", "FINAL slot 11 TARMIND ",
          "Ticks run: 21110 of 21110.",
          display=dict(sides=dict(player="Taros", computer="Aramon"), random_start_locations=False,
                       steps=steps, moves=moves),
          region=(420, 200, 60, 132, "76ae365cacc0e604e462c774321524569441adc62cd5022c8e97aef9d2e2a013"))


def conversion(command):
    """Capture two enemy Liches with one Area Mind Control, then send them in opposite directions."""
    # The lodestone on the sacred site south of the start pays for the hall
    # and the mage. The hall is slot 109 and the mage it trains is slot 119;
    # he waits beside the start, inside the opening view. The computer's first
    # raid walks north past the lodestone at tick 21100: two Liches side by
    # side, a Fire Mage and a Spout behind them.
    moves = [dict(tick=1, slot=54, x=200, z=106, build="tarlode"),
             dict(tick=1200, slot=54, x=206, z=89, build="TARHELL"),
             dict(tick=7000, slot=109, x=213, z=89, build="TARMIND"),
             dict(tick=9000, slot=119, x=196, z=96)]
    down = key(1073741905, 81)
    steps = [
        # Select the mage and Area Mind Control once he has the mana for it.
        dict(frame=11500, events=click(223, 297)), dict(frame=11510, events=click(578, 322)),
        # Eight cells down brings the raid into view. The spell lands on the
        # ground just north of the two Liches, so the order is not an attack.
        dict(frame=21100, events=[down[0]] * 8 + [down[1]]),
        dict(frame=21102, events=key(97, 4) + click(267, 342)),
        # Both Liches change sides at tick 21200. One goes west, the other east.
        dict(frame=21204, events=click(244, 350)), dict(frame=21207, events=click(120, 250)),
        dict(frame=21210, events=click(292, 376)), dict(frame=21213, events=click(420, 250)),
    ]
    cast = (209387520, 112001024)
    west, east = (199753728, 105971712), (219414528, 105971712)
    report = check([*command, "--terrain", "Mud Fern Lakes", "--resolution", "640x480",
                    "--match-ticks", "21450"], "command captured units", [None], None,
                   "Selected slot 119", "Selected spell 1 for slot 119.",
                   f"ORDER slot 119 Suppress target XYZ {cast[0]},4063232,{cast[1]}",
                   "Ticks run: 21450 of 21450.",
                   display=dict(sides=dict(player="Taros", computer="Taros"), random_start_locations=False,
                                steps=steps, moves=moves), snapshot=True)
    built = dict(re.findall(r"^Construction slot (\d+) (\S+) XYZ \S+ by slot \d+ ", report, re.MULTILINE))
    if built.get("109") != "TARHELL" or built.get("119") != "TARMIND":
        sys.exit(f"The hall did not train the Mind Mage\n{report}")
    # The computer trained both Liches in its own slots. After the spell no
    # Lich is left there, and the two the player holds were never built by him.
    trained = sorted(slot for slot, name in built.items() if name == "TARLICH")
    final = {slot: (name, int(x), int(z)) for slot, name, x, z in re.findall(
        r"^FINAL slot (\d+) (\S+) #\d+ XYZ (\d+),\d+,(\d+) ", report, re.MULTILINE)}
    held = sorted(slot for slot, unit in final.items() if unit[0] == "TARLICH")
    if (len(trained) != 2 or any(int(slot) <= 150 for slot in trained) or
            any(slot in final for slot in trained)):
        sys.exit(f"The enemy still has a captured unit\n{report}")
    if len(held) != 2 or any(int(slot) > 150 or slot in built for slot in held):
        sys.exit(f"Expected two captured Liches in the player's slots\n{report}")
    orders = re.findall(r"^Selected slot (\d+)\nMOVE slot (\d+) Move_Ground target XYZ (\d+),4063232,(\d+)$",
                        report[report.index(" Suppress target "):], re.MULTILINE)
    if (len(orders) != 2 or sorted(slot for slot, _, _, _ in orders) != held or
            any(slot != moved for slot, moved, _, _ in orders) or
            [(int(x), int(z)) for _, _, x, z in orders] != [west, east]):
        sys.exit(f"The captured Liches did not take one order each\n{report}")
    # Each stops within a cell of its own goal, on opposite sides of the spell.
    cell = 16 * 65536
    for (slot, _, x, z) in orders:
        _, at_x, at_z = final[slot]
        if abs(at_x - int(x)) > cell or abs(at_z - int(z)) > cell:
            sys.exit(f"Captured slot {slot} did not reach its goal\n{report}")
    if not final[orders[0][0]][1] < cast[0] < final[orders[1][0]][1]:
        sys.exit(f"The captured Liches did not part\n{report}")
    if not re.search(rf"^MOVE slot {orders[1][0]} final XYZ \S+ arrived at tick \d+$", report, re.MULTILINE):
        sys.exit(f"The second captured Lich did not report its arrival\n{report}")


def attack(flight, command):
    """Reach the other monarch, centre both in view and target him by mouse."""
    moves = json.loads(Path(flight).read_text(encoding="utf-8"))["moves"]
    # The camera starts on (192, 2408). The searched march is beside the enemy
    # monarch at tick 3105, then leaves him for cell (160, 39). A click after
    # that arrival no longer draws him. 113 right and 127 up at frame 3120 put
    # the view at (2000, 376): the king's sprite centre is (308, 201) and the
    # enemy's is (239, 142). The fight then ends at tick 4890. No feature is
    # drawn in that view, so the landmark is the view itself.
    right, up = key(1073741903, 79), key(1073741906, 82)
    steps = [{"frame": 3120, "events": right * 113 + up * 127},
             {"frame": 3122, "events": click(308, 201)},
             {"frame": 3123, "events": click(239, 142)}]
    report = check([*command, "--terrain", "Inner Circle", "--seed", "7",
                    "--resolution", "640x480", "--match-ticks", "8000"],
                   "attack the opposing monarch", [None], None, "Selected slot 54",
                   "ORDER slot 54 Attack_Chase target XYZ 146735104,4128768,35979264 target slot 277",
                   "Victory at tick 4890.", "Ticks run: 4890 of 8000.",
                   "FINAL slot 54 ARAKING #14 XYZ 143309171,4128768,35073329 ",
                   "Battle view: 640x480 at 2000,376 pixels, visible units: 1.",
                   display={"steps": steps, "moves": moves, "random_start_locations": False}, snapshot=True)
    if "FINAL slot 277 " in report:
        sys.exit(f"The attacked monarch is still in the field\n{report}")


# Full PPM and OAT1 hashes for the same seed and move queue, including the
# last tick when a result interrupts a longer request.
BASE_TRACE = "80cfb2ccab0c8c12a262029024ef3f553c288deda60767743e65c0f819020e8a"
FRAMES = {
    "target-barracks": (900, 54, "1d75100cac8124ed5e07c169ddeb2b98d1a6d1a534f3a6c6364fed784e331ed2",
                        "5374d8a8f778500c5fd08ee3fb4ea369304f06047924ed0a5502fe7f6aad302c"),
    "target-tower": (900, 54, "9ebc1dbed8c669aefb1596a863cb6871d0e72e5fbd3333371ef363154f228ca6",
                     "cb2534579711a81aec529724a40b681541db364f10e88e065fe74e3b16519002"),
    "target-cleared": (1800, 54, "417601d9651e84810285d69dec3b07b488de76e539a1de341dd8bdde314efbd6",
                       "273f7fa1cd50bea727a7844111861a5521ee6b3e013799c047e75676283f9416"),
    "spells-early": (10, None, "0d2ef73eee365e0bb6a15ebcf4b8db9b16c02b65461677c33c8e3976674e5f23",
                     "b7cbbfaf578fba8404d005438fe58a40fdc3b20e76403f9c1f13f5beb46ee2c5"),
    "spells-ready": (2400, None, "9af7103fc61d863b24a017efeaca5859e2d72b5e02e986fda702beb3299b9718",
                     "bdb7c5f1aa29fa39adf0a66662b012ded2fd33f6f365d26c7dd2cb499b36c344"),
    "aramon": (3000, 54, "e9fce093db84524a4db280829c88a7d79feeb256d0f8cf026019eda577a31c88", BASE_TRACE),
    "taros": (3000, 277, "e6b1addd838329f14f57deb2f63713663ef9628ad86ed955de83d6f572a13fff", BASE_TRACE),
    "factory": (6000, 54, "f471f7391a8e07ecda88f884dcf571b89d69a532f606787650124b2f005554fc",
                "7254a6b0d54eeb2a16d58684db48b5eba6764275cc2c69a0058c1a6b30f4eaea"),
    # The gate at (161, 55) is slot 78. A shot is in flight toward it at tick
    # 6000. It falls at tick 6342, where the wreck first replaces it.
    "siege": (6000, 78, "b048a64cf07452fbff6ff2b72bb27cac4a57a347743fed6b4567bc2485afd2cb",
              "0dae9733ffc16c7b24c152fe5d207bf9a1e04cdc6a611aa44d50c6dee1660e83"),
    "duel": (6342, 277, "fbc704740e30b26a26053e4e22274bbd5db14d4af62609f8dfa6f1af32e5ba67",
             "5007dffdfae382d026ab756e2e379dc94d54581f85b5165852f9c19ea4ff8e3a"),
    "remains": (6350, 277, "850d5070386e088470e99cf135a88d93805aec8836e143ba424f1d25cb85d71c",
                "ef3ccfe78a24cb91ad6c7d416aa4c7171298bb0887773b40ca5ae8e53902cf28"),
    "ruins": (12400, 277, "291e02beb1f260e76f836d27f1673e3e6463a0393862baa62cbe961dac2d0252",
              "223ab4c0eb67c28d91df65a9685047920ab2cc6752a0ab8916ef50cd91207ffb"),
    # The tower at (161, 55) and the king, inside his own range at (149, 47),
    # drop the enemy monarch at tick 5370. The picture is that finish.
    "Victory": (5370, None, "a8c8e65c083f3de27456429dda1c28a3c98b1b5f1e6a99ae3c092a11c9931142",
                "5c214e92ab665cf8f0503e9b47384e31dd9f1ac61afabe95fa48fca9fab8e5f1"),
    "Defeat": (5160, None, "b2de349e94bffea32c9014f1e25064b9ca30a65ca7d77741d97e0de723ef200f",
               "1a490804cf28f438c7903e4e0915e272b15fe486f488b984e6bc769182b1fde3"),
}


def frame(command, name, moves, *facts, terrain="Inner Circle", **options):
    """The camera can change without changing a single tick of either route."""
    ticks, focus, picture, digest = FRAMES[name]
    display = dict(options)
    if moves:
        # These routes and cameras use the fixed-start Inner Circle battle.
        display.update(moves=moves, random_start_locations=False)
    requested = 8000 if name in ("Victory", "Defeat") else ticks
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
        # The tower order is slot 81. The barracks on the same cell is slot 42.
        target = "42 ARAKEEP" if barracks else "81 ARAAT"
        frame(command, name, moves, f"Selected local units: {count}.", f"FINAL slot {target} ",
              select_visible=True)
    elif name in ("aramon", "taros"):
        frame(command, name, moves, "FINAL slot 81 ARAAT ", "FINAL slot 210 tarlode ",
              "FINAL slot 245 TARBLACK ", "FINAL slot 267 TARCASTL ",
              "FINAL slot 277 TARNECRO ", "FINAL slot 280 TARZOM ")
    elif name == "factory":
        # By tick 6000 the computer has its first castle, a black knight, a
        # trooper and a builder in the field. The ordered tower still stands.
        frame(command, name, moves, "FINAL slot 81 ARAAT ", "FINAL slot 267 TARCASTL ",
              "FINAL slot 245 TARBLACK ", "FINAL slot 289 TARTROOP ", "FINAL slot 208 TARTB ")
    elif name == "siege":
        frame(command, name, moves, "FINAL slot 78 ARANGATE ",
              "Tick 6000: state 5f32ad60, units 7, players 2, projectiles 1",
              "Model slot 78 at 256,216")
    else:
        report = frame(command, name, moves, "FINAL slot 54 ARAKING ", "FINAL slot 277 TARNECRO ")
        fallen_gate(report, name)


# The gate's origin in world pixels. Its ground is 62 high, which lifts the
# picture 31 rows: the wreck is drawn at (2576, 849) less the view's origin.
GATE_SITE = (2576, 849)


def fallen_gate(report, name):
    """No gate of any slot is left, and its wreck is drawn on the gate's own site."""
    if re.search(r"^FINAL slot \d+ ARANGATE ", report, re.MULTILINE):
        sys.exit(f"The fallen gate is still present\n{report}")
    view = re.search(r"^Battle view: 640x480 at (\d+),(\d+) pixels", report, re.MULTILINE)
    x, y = GATE_SITE[0] - int(view[1]), GATE_SITE[1] - int(view[2])
    wreck = re.search(rf"^Feature model \d+ at {x},{y} layers (-?\d+),(-?\d+)\.\.(-?\d+),(-?\d+) ",
                      report, re.MULTILINE)
    if not wreck:
        sys.exit(f"No wreck is drawn on the gate's site at {x},{y}\n{report}")
    left, top, right, bottom = map(int, wreck.groups())
    # By the last view the enemy monarch has come back to the site, and the
    # whole wreck is inside the 512 by 432 play area.
    if name == "ruins" and not (0 <= left and right < 512 and 0 <= top and bottom < 432):
        sys.exit(f"The wreck is not inside the play area\n{report}")


def result_orders(flight, victory):
    """Fight near the enemy monarch and leave a retreat after the result."""
    moves = json.loads(Path(flight).read_text(encoding="utf-8"))["moves"]
    # The approach parks short of the old yard, so the last order never
    # decided the match. A tower just south of that park kills the enemy
    # monarch. Stepping onto the castle gets the local monarch killed.
    # The retreat stays later and does not run.
    retreat = dict(moves[-1])
    retreat["tick"] = 7500
    if victory:
        # The flight's last three orders walk onto the castle. With the search
        # connected the army kills him there, Defeat at 5280, and the tower
        # never lands the shot. Stop on the ridge, raise the tower on the same
        # cell the old order used, then step into range. The tower stays at
        # full health and fires for the whole fight; the king is the closer
        # target, so he is the one shot back. Both are alive when the monarch
        # falls, at tick 5370, and the retreat does not run.
        del moves[3:]
        moves.append({"tick": 2000, "slot": 54, "x": 161, "z": 55, "build": "ARAAT"})
        moves.append({"tick": 4200, "slot": 54, "x": 149, "z": 47})
    else:
        moves.append({"tick": 3600, "slot": 54, "x": 164, "z": 45})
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
    if not moves[-1]["tick"] < ticks < retreat["tick"] or f"Order after tick {retreat['tick']}:" in report:
        sys.exit(f"The battle did not end between the last two orders\n{report}")
    if f"FINAL slot {fallen} " in report:
        sys.exit(f"The losing monarch survived\n{report}")


def contact(command, hover):
    """Leave the tower early and meet the computer's defenders at their factory."""
    if hover:
        x, z, ticks = 21, 162, 6000
        # The computer now raises its castle at (88, 29) and its monarch
        # stays beside it. The old last step, (133, 36), is out of everyone's
        # reach. The last step goes on west along the same road to the castle
        # yard, where the monarch and the castle's troops kill him.
        route = [(690, 154, 164), (1969, 154, 135), (2299, 162, 131), (2459, 162, 36), (3499, 95, 36)]
        # A frame is two steps: he falls on the first, and the second still runs.
        facts = ("Defeat at tick 5580.", "Ticks run: 5581 of 6000.", "FINAL slot 277 TARNECRO ",
                 "FINAL slot 198 TARCASTL ")
    else:
        # The old walk ends on (162, 36). With the search connected he stands
        # in the army and dies at 4830, while the castle is still a nanoframe
        # and no ship has been launched. A tower off that road lets the
        # computer finish the castle and the ship. The later step reaches
        # their fire: at tick 6000 he is wounded, a projectile is in flight,
        # and both buildings are still there.
        x, z, ticks = 100, 120, 6000
        route = [(4000, 150, 60)]
        facts = ("FINAL slot 237 TARCASTL ", "FINAL slot 197 TARSHIP ", "Ticks run: 6000 of 6000.")
    orders = [{"tick": 1, "slot": 54, "x": x, "z": z, "build": "ARAAT"}]
    orders.extend(dict(tick=t, slot=54, x=col, z=row) for t, col, row in route)
    report = check([*command, "--terrain", "Inner Circle", "--seed", "7", "--match-ticks", str(ticks),
                    "--resolution", "640x480"], "hover" if hover else "stationary attack", [None], None,
                   "Order after tick 1: BUILD ARAAT", *facts,
                   display={"moves": orders, "random_start_locations": False}, snapshot=True)
    if hover:
        if "FINAL slot 54 " in report:
            sys.exit(f"The defeated commander survived the hover route\n{report}")
        return
    # He reaches the yard at tick 5547. The shot is in the air at the last sample.
    if not re.search(r"^Tick 6000: .*projectiles [1-9]\d*$", report, re.MULTILINE):
        sys.exit(f"No projectile in flight at tick 6000\n{report}")
    health = re.findall(r"^(?:LIVE|FINAL) slot 54 ARAKING .* health (\d+)$", report, re.MULTILINE)
    if len(health) != 2 or not 0 < int(health[1]) < int(health[0]):
        sys.exit(f"Expected a surviving wounded commander\n{report}")


def main(command):
    """Start twice with the same seed and follow each commander through the menu."""
    play = click(563, 432)
    escape = key(27, 41)
    # Choose fixed starts, change maps and return, then restore random starts after play.
    locations = click(564, 138)
    setup = [None, click(121, 298), locations, click(257, 309), click(257, 287)]
    starts = check(command, "start locations", setup + [play, None, escape, locations, play, None], None)
    slots = re.findall(r"^LIVE slot (\d+) (ARAKING|TARNECRO) ", starts, re.MULTILINE)
    if slots != [("54", "ARAKING"), ("277", "TARNECRO"), ("127", "ARAKING"), ("244", "TARNECRO")]:
        sys.exit(f"Unexpected fixed and random starts\n{starts}")

    steps = fixed_start() + [click(256, 185), None, None, key(97, 4), click(336, 185)]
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
    # The menus keep their own coordinates. On a taller desktop the tower icon
    # moves down with the build grid while the king stays centred in the play area.
    wide = fixed_start() + [click(336, 245), None, None]
    wide += [click(224, 524), None, click(240, 245), None, escape, click(78, 432)]
    larger = check([*command, "--resolution", "800x600"], "resized tower order", wide, None,
                   "Play area: 672x552 pixels.", "OA screen mainmenu1")
    for battle in (report, larger):
        builder = re.findall(r"^LIVE slot (\d+) ARAKING ", battle, re.MULTILINE)[-1]
        if (battle.count("Place ") != 1 or f"Place ARAAT from slot {builder}" not in battle or
                f"ORDER slot {builder} MobileBuild target XYZ 33030144,4063232,199753728" not in battle):
            sys.exit(f"The commander did not receive the tower order\n{battle}")

    # Cross a frame boundary with the button held. The box starts on empty
    # ground and ends beyond the commander, so neither corner can select him.
    start = fixed_start()
    down = click(202, 119)[:2]
    crossing, _, release = click(308, 236)
    held = start + [down, [crossing]]
    before = check(command, "held selection box", held, None)
    if "Selected slot " in before or "MOVE slot " in before:
        sys.exit(f"Drag changed the selection or gave an order before release\n{before}")
    marched = check(command, "box and march", held + [[release], click(320, 185)] + [None] * 90,
                    None, "Selected local units: 1.")
    check_arrival(marched)


def key_families(command):
    """Press one installed key from each family through the battle input."""
    start = fixed_start()
    ctrl = key(1073742048, 224)
    one = key(49, 30)
    zero = key(48, 39)
    king = start + [click(256, 185), None, None]

    # Store the king, drop the selection with an empty group, then recall him.
    store = [ctrl[0]] + one + [ctrl[1]]
    recalled = check(command, "recall squad", king + [store, zero, one], None)
    counts = re.findall(r"^Selected local units: (\d+)\.", recalled, re.MULTILINE)
    if counts != ["1", "0", "1"]:
        sys.exit(f"The squad key did not restore the selection {counts}\n{recalled}")

    # The same move without the monarch key leaves the camera where it started.
    move = [key(109, 16), click(320, 185)] + [None] * 90
    parked = check(command, "move without tracking", king + move, None,
                   without=("Followed view to ",))
    check_arrival(parked)

    # Ctrl+M is SelectUnits Monarch, TrackUnit. The king is selected and the
    # camera follows him. The click then lands on different ground, because the
    # view has already moved, so this run does not share the parked arrival cell.
    monarch = [ctrl[0]] + key(109, 16) + [ctrl[1]]
    tracked = check(command, "monarch tracks", start + [monarch, None] + move, None,
                    "UnitCommand Move", "Tracking slot ", "Followed view to ")
    slot = re.search(r"^Tracking slot (\d+)$", tracked, re.MULTILINE)
    views = re.findall(r"^Followed view to (-?\d+),(-?\d+) at tick", tracked, re.MULTILINE)
    arrived = None
    if slot:
        arrived = re.search(
            rf"^MOVE slot {slot[1]} final XYZ -?\d+,-?\d+,-?\d+ arrived at tick [1-9]\d*$",
            tracked, re.MULTILINE)
    if (not slot or f"Selected slot {slot[1]}\n" not in tracked or
            len(views) < 2 or views[0] == views[-1] or arrived is None or
            f"MOVE slot {slot[1]} Move_Ground target XYZ " not in tracked):
        sys.exit(f"The monarch key did not select him and follow the move {views}\n{tracked}")

    check(command, "pause", start + [key(1073741896, 72)], None, "Paused at tick")
    # Ctrl+S opens the file list. Name the save, then Ctrl+L loads it back.
    save = [ctrl[0]] + key(115, 22) + [ctrl[1]]
    load = [ctrl[0]] + key(108, 15) + [ctrl[1]]
    check(command, "save and load", start + [save, key(102, 9), key(13, 40), None, load,
                                             key(13, 40)] + [None] * 4, None,
          "OA screen savegame", "Saved battle to ", "OA screen loadgame",
          "Restored chapter at tick ")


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
    if sys.argv[1] == "--keys":
        key_families(sys.argv[2:])
    elif sys.argv[1] == "--controls":
        controls(sys.argv[2:])
    elif sys.argv[1] == "--build":
        construction(sys.argv[2:])
        production(sys.argv[2:])
    elif sys.argv[1] == "--mind-control":
        mind_control(sys.argv[2:])
    elif sys.argv[1] == "--conversion":
        conversion(sys.argv[2:])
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
