#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Start a skirmish twice through the menu and follow the local commander."""

from contextlib import closing
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import sys
import tempfile

from battle_steps import (LADDER, UNSMOOTHED, check, click, fixed_start, key, leave_battle, native_offline, scrolled,
                          secondary)
from check_native_overlay import OK, Shown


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
    # The map alone shows 1897/5000 at this point in the opening refill: the
    # figure the frame starts with, before its own tick adds to it.
    hover = list(caption_steps)
    for label, x, y, picture in (
        ("Barracks", 352, 405, "3b07768599aa10ec41ab40ca90940dd5c929dfb3514b90b9c6016fb7d8853d25"),
        ("Offensive", 545, 362, "13bb3433c4303a792b488e14023535d139764dd18c8ea66a61bbbfe43cc74fea"),
        ("Lightning", 543, 322, "ec196866b8b80bac1c49948724ea36d7d36bb33327c8a3a1ac43c296a17097a3"),
        ("Mana", 256, 185, "dfa529900ac5ba78385eabcc1df1b4c8a1735e4c42777bd0c7dcc15b3572917e"),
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
    # Open Settings from the F1 menu with the king selected, turn off Left-click orders in
    # Controls and accept. Escape resumes the same battle.
    # The first run reads where the row and OK are, so rows added or left out above do not matter.
    settings = [key(1073741882, 58), click(76, 278)]
    os.environ["OA_NOTE_LIBRARY"] = "1"
    pictures = []
    report = check(command, "order button's place", king + settings + [None], None,
                   snapshot=True, pictures=pictures)
    del os.environ["OA_NOTE_LIBRARY"]
    shown = Shown("order button's place", report, pictures[0])

    def middle(control):
        x, y, width, height = shown.place(control)
        return click(x + width // 2, y + height // 2)

    with tempfile.TemporaryDirectory() as folder:
        profile = Path(folder) / "preferences.conf"
        change = [*settings, middle("settings.left-click-orders.off"), middle(OK), key(27, 41)]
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
                           [start[0], start[1], *edit, *start[2:4], *order, *restart, *order], None,
                           preferences={r"InterfaceOptions\UseLeftClickIface": initial})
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
    steps = start + [menu, click(76, 278), edge, cancel, cancel, None]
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
          region=(526, 397, 104, 34, "824423dfcdf37d0bb17451b995493db7e5324367501b34e8fab47eeffda6fc30"))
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
    # The hall raised at tick 1 is slot 22. The mage it trains is slot 117.
    # He is sent to cell (23, 164), in the opening view, and waits there.
    moves = [dict(tick=1, slot=54, x=34, z=164, build="TARHELL"),
             dict(tick=10100, slot=54, x=64, z=155, build="tarlode"),
             dict(tick=10500, slot=22, x=41, z=164, build="TARMIND"),
             dict(tick=12500, slot=54, x=60, z=158), dict(tick=18000, slot=117, x=23, z=164)]
    steps = [dict(frame=19500, events=click(180, 170)),
             dict(frame=19510, events=click(578, 322)),
             dict(frame=19520, events=key(97, 4) + click(402, 265))]
    # Two hundred ticks after the order two rings are out. Their eastern arcs
    # cross open ground, clear of the caster, buildings and pointer.
    check([*command, "--terrain", "Inner Circle", "--resolution", "640x480", "--match-ticks", "19720"],
          "Area Mind Control", [None], None, "Selected spell 1 for slot 117.",
          "ORDER slot 117 Suppress target XYZ 38928384,4128768,177209344", "FINAL slot 117 TARMIND ",
          "Ticks run: 19720 of 19720.",
          display=dict(sides=dict(player="Taros", computer="Aramon"), random_start_locations=False,
                       steps=steps, moves=moves),
          region=(420, 200, 60, 132, "35b050696392fb962a44bccf056a2bd6e521f63e56d27438a1dca3048cc68a79"))


def both_computers(command):
    """Let the computer play the first seat as well, and find that its base grows as its opponent's does."""
    seats = {}
    for asked in (False, True):
        report = check([*command, "--terrain", "Abnar's Terrace", "--match-ticks", "3000"],
                       "a computer in the first seat" if asked else "nobody in the first seat", [None], None,
                       f"Seat 0 ({'computer' if asked else 'local'}, ARA), slots 1-150:",
                       "Seat 1 (computer, TAR), slots 151-300:", "Ticks run: 3000 of 3000.",
                       display=dict(random_start_locations=False, play_past_end=True,
                                    sides=dict(player="Aramon", computer="Taros", both_computers=asked)))
        units = re.findall(r"^FINAL slot (\d+) (\S+) ", report, re.MULTILINE)
        seats[asked] = [name for slot, name in units if int(slot) <= 150]
        if len(units) - len(seats[asked]) < 2:
            sys.exit(f"The second seat's computer built nothing\n{report}")
    # Without a player's orders the king stands alone. Played by the
    # computer, the same seat has raised or trained units of its own side.
    if seats[False] != ["ARAKING"]:
        sys.exit(f"The first seat acted without orders: {seats[False]}")
    if (len(seats[True]) < 3 or "ARAKING" not in seats[True] or
            any(not name.upper().startswith("ARA") for name in seats[True])):
        sys.exit(f"The computer in the first seat did not build a base: {seats[True]}")


def conversion(command):
    """Capture a raid with one Area Mind Control, then send two of its units in opposite directions."""
    # The lodestone on the sacred site south of the start pays for the hall
    # and the mage. The hall is slot 30 and the mage it trains is slot 134;
    # he waits beside the start, inside the opening view. The computer's
    # first raid reaches the lodestone near tick 11400: an Executioner and
    # three TARBLACK trained at its castle, slots 268, 188, 213 and 281.
    moves = [dict(tick=1, slot=54, x=200, z=106, build="tarlode"),
             dict(tick=1200, slot=54, x=206, z=89, build="TARHELL"),
             dict(tick=7000, slot=30, x=213, z=89, build="TARMIND"),
             dict(tick=9000, slot=134, x=196, z=96),
             # The three the spell will capture (slots 36, 59 and 75) are
             # walked north as soon as they change sides.
             dict(tick=12150, slot=75, x=193, z=107), dict(tick=12150, slot=59, x=191, z=106),
             dict(tick=12150, slot=36, x=189, z=106)]
    raid = ("188", "213", "268", "281")
    down = key(1073741905, 81)
    steps = [
        # Select the mage and Area Mind Control before the raid arrives.
        dict(frame=10300, events=click(223, 297)), dict(frame=10310, events=click(578, 322)),
        # Fifteen cells down brings the raid into view. The spell lands on
        # the ground beside the raid, so the order is not an attack.
        dict(frame=11400, events=[down[0]] * 15 + [down[1]]),
        dict(frame=11450, events=key(97, 4) + click(310, 418)),
        dict(frame=12050, events=[down[0]] * 7 + [down[1]]),
        dict(frame=13200, events=click(112, 73)[:2]), dict(frame=13201, events=[click(160, 137)[0]]),
        dict(frame=13202, events=[click(160, 137)[2]]), dict(frame=13205, events=click(48, 169)),
        dict(frame=13220, events=click(16, 25)[:2]), dict(frame=13221, events=[click(112, 121)[0]]),
        dict(frame=13222, events=[click(112, 121)[2]]), dict(frame=13225, events=click(352, 137)),
        # Three of the raid change sides: two TARBLACK and an Executioner.
        # They are first walked north, and two of them stand there by tick
        # 13200. The TARBLACK goes west, the Executioner east. Each order
        # is a box over one unit, so each selection is the line before its
        # move.
    ]
    cast = (212205568, 124321792)
    west, east = (195035136, 115343360), (214958080, 113246208)
    report = check([*command, "--terrain", "Mud Fern Lakes", "--resolution", "640x480",
                    "--match-ticks", "15000"], "command captured units", [None], None,
                   "Selected slot 134", "Selected spell 1 for slot 134.",
                   f"ORDER slot 134 Suppress target XYZ {cast[0]},4063232,{cast[1]}",
                   "Ticks run: 15000 of 15000.",
                   display=dict(sides=dict(player="Taros", computer="Taros"), random_start_locations=False,
                                steps=steps, moves=moves), snapshot=True)
    raised = r"^Construction slot (\d+) (\S+) XYZ \S+ by slot \d+ "
    built = dict(re.findall(raised, report, re.MULTILINE))
    # The castle trains a ship into slot 213 once its first owner is gone.
    raiders = dict(re.findall(raised, report[:report.index(" Suppress target ")], re.MULTILINE))
    if built.get("30") != "TARHELL" or built.get("134") != "TARMIND":
        sys.exit(f"The hall did not train the Mind Mage\n{report}")
    # Beside his own monarch, slot 54, the three the player holds were never
    # built by him: two TARBLACK of the raid and its Executioner. None of
    # the raid is left in the computer's slots.
    final = {slot: (name, int(x), int(z)) for slot, name, x, z in re.findall(
        r"^FINAL slot (\d+) (\S+) #\d+ XYZ (\d+),\d+,(\d+) ", report, re.MULTILINE)}
    held = sorted(slot for slot in final if int(slot) <= 150 and slot != "54" and slot not in built)
    if (sorted(final[slot][0] for slot in held) != ["TARBLACK", "TARBLACK", "TARTROOP"] or
            sorted(raiders.get(slot) for slot in raid) != ["TARBLACK", "TARBLACK", "TARBLACK", "TARTROOP"]):
        sys.exit(f"Expected two TARBLACK of the raid and its Executioner in the player's slots\n{report}")
    if any(slot in final and final[slot][0] == raiders[slot] for slot in raid):
        sys.exit(f"The enemy still has a captured unit\n{report}")
    orders = re.findall(r"^Selected slot (\d+)\nMOVE slot (\d+) Move_Ground target XYZ (\d+),4063232,(\d+)$",
                        report[report.index(" Suppress target "):], re.MULTILINE)
    if (len(orders) != 2 or any(slot not in held for slot, _, _, _ in orders) or
            any(slot != moved for slot, moved, _, _ in orders) or
            [final[slot][0] for slot, _, _, _ in orders] != ["TARBLACK", "TARTROOP"] or
            [(int(x), int(z)) for _, _, x, z in orders] != [west, east]):
        sys.exit(f"The captured units did not take one order each\n{report}")
    # Each stands within a cell of its own goal, on opposite sides of the spell.
    cell = 16 * 65536
    for (slot, _, x, z) in orders:
        _, at_x, at_z = final[slot]
        if abs(at_x - int(x)) > cell or abs(at_z - int(z)) > cell:
            sys.exit(f"Captured slot {slot} did not reach its goal\n{report}")
    if not final[orders[0][0]][1] < cast[0] < final[orders[1][0]][1]:
        sys.exit(f"The captured units did not part\n{report}")
    if not re.search(rf"^MOVE slot {orders[1][0]} final XYZ \S+ arrived at tick \d+$", report, re.MULTILINE):
        sys.exit(f"The captured unit sent east did not report its arrival\n{report}")


def attack(flight, command):
    """Reach the other monarch, centre both in view and target him by mouse."""
    # The flight's first four orders bring the king up the east road to
    # (162, 36), beside the enemy monarch, where he arrives at tick 2796.
    # Standing there the two trade fire and the king falls at tick 4440,
    # the monarch left with 1043 health. Ordered onto the monarch at frame
    # 2850 or 2900 he chases him and wins, at tick 4470 or 4620. The fight
    # is close: ordered later the king walks onto the monarch's cell
    # instead of attacking him.
    moves = json.loads(Path(flight).read_text(encoding="utf-8"))["moves"][:4]
    # The camera starts on (192, 2408). 130 right and 134 up at frame 2848
    # put the view at (2272, 264): the king stands at (327, 281) and the
    # enemy monarch at (289, 283), their pictures overlapping. Each click
    # is on the part of one picture the other does not cover. The king is
    # the one unit left in that view.
    right, up = key(1073741903, 79), key(1073741906, 82)
    # F4 turns the scorecard on before the fight; the leader board drawn at the
    # end counts the monarch the king killed.
    scorecard = key(1073741885, 61)
    steps = [{"frame": 2847, "events": scorecard},
             {"frame": 2848, "events": right * 130 + up * 134},
             {"frame": 2850, "events": click(340, 275)},
             {"frame": 2851, "events": click(268, 280)}]
    report = check([*command, "--terrain", "Inner Circle", "--seed", "7",
                    "--resolution", "640x480", "--match-ticks", "8000"],
                   "attack the opposing monarch", [None], None, "Selected slot 54",
                   "ORDER slot 54 Attack_Chase target XYZ 166461440,4128768,37683200 target slot 277",
                   "Victory at tick 4470.", f"Ticks run: {4470 + FINISH_WAIT} of 8000.",
                   "FINAL slot 54 ARAKING #14 XYZ 166340554,4128768,41464410 ",
                   "Battle view: 640x480 at 2272,264 pixels, visible units: 1.",
                   "Leader board at 250,0: [Player 1 0 151] [(AI Matt) 0 1 0]",
                   display={"steps": steps, "moves": moves, "random_start_locations": False}, snapshot=True)
    if "FINAL slot 277 " in report:
        sys.exit(f"The attacked monarch is still in the field\n{report}")


# Full PPM and OAT1 hashes for the same seed and move queue, including the
# last tick when a result interrupts a longer request. The hash of a match with a
# result is of the ticks up to that result.
BASE_TRACE = "494b5632f098f304659dc30aad595e3a21c139c17cf94c97ae62d9823a286598"
# The pictures with a Taros player moved when the bottom bar's unit-info
# group began aligning on its card windows: seven pixels left.
FRAMES = {
    "target-barracks": (900, 54, "685ab5471606b4621c156ea652bcf87e47cf89a469b09c30a6a75f5c20f47ae2",
                        "3f2489d74250be0b5e3fb5f40c3b20f42eee9a177315249ddf68f91781c610b3"),
    "target-tower": (900, 54, "acb2711ff643a62c4d23fa620aa3c5f36e5864cebd7c3a65a3308cfecb3e2ea5",
                     "74ce2516b9ab31a9d239b2a2b5ee17942ce102d6d2fd634d7b8a71c5f1dc3061"),
    "target-cleared": (1800, 54, "26c9c1bce96a47acbf3ce2d362894a15522811fa527c9e960a649dbfaca221a0",
                       "e518af0523e6cd4a3619a264cecb2faa14356f8c00b2b2e7f71fc29c2ede0e00"),
    "spells-early": (10, None, "21a65c13c84769ad45ae892d4c1b5b1a94f0fc211ac590a19b1f35b7a18ab9f4",
                     "e4823710fd37bf2a1810de493198d2e932d7543fda3af983313b1cb9891b62a8"),
    "spells-ready": (2400, None, "9af7103fc61d863b24a017efeaca5859e2d72b5e02e986fda702beb3299b9718",
                     "e568a42d25e071880bf15b144887b430961d6420d0d1082e1ce3ba6a6648f7c6"),
    "aramon": (3000, 54, "4515542b8197ac636790ba662c5dcd4ce6a2fa24d426f7bf374f6a53ecb93216", BASE_TRACE),
    "taros": (3000, 277, "45a70223cfb6efc304ab0227be0e15aae14b26e8091cae056e1792d00cfa9602", BASE_TRACE),
    "factory": (6000, 54, "d255b1e584e856afadcffe0abb4dcd165ad8e45a0c5632bb6b3e0c6d8e0eddf0",
                "d856f03a9afb679bdb88fce14dfd276421ff0e7564af08bbd1ab07a5f6b48b0f"),
    # The gate at (161, 55) is slot 74. The enemy monarch, south of it,
    # has a fireball in flight toward it at tick 5600. It falls at tick
    # 6439, where the wreck first replaces it. The enemy monarch then walks
    # north past the site, the whole wreck in his view from about tick 6500
    # to 6650, and comes back to stand by it from about tick 12750: at tick
    # 12950 it is whole inside his view again.
    "siege": (5600, 74, "c6507b1026a8bbf89ebcb3d517952c6c40dc4f774cc536e00f6952b1bbd7306e",
              "dff4bf31fb90c56e2aee3061a0763d6b3d9e4ccc3cab130ce6f8da6c2f84772e"),
    "duel": (6439, 277, "64f5c8ce9982e2045cca9e79723e0e0046a813fa7bb9728cf84d073bdb584a24",
             "0c48d12bba943ee0e6b30da90706be13a22ca40b881e155ed40fbb56677f6be9"),
    "remains": (6447, 277, "9545799053fd616d1b5f11616d160dba15b5e9a7f5dd16abce5bae501c2cc3b0",
                "7adfd8a80e2f9afc92ca2d2e56bf49bd00de2b2137aa5585c4b81f49fb869ad6"),
    "ruins": (12950, 277, "945a18f6faa4edb542cf4a3f8cbe6d8531c29af7255f8d232f121cb3ec9deab4",
              "d8ef865f335673135475323b512bb1ccc5c0198b5e8553429f7ca448c21f5f1e"),
    # The king, beside his tower at (161, 62) and stepped to (149, 47),
    # drops the enemy monarch at tick 6000. The picture is the last under the word.
    "Victory": (6000, None, "4efddf6762827018b1806d6634dbc26033e5b609c5aab5ad80dbd3c9a007c8a1",
                "18107d1cd221a0b119f82c0ef78e9cbc4f85d3dcda7731f7204f31780385abb1"),
    # The king, walked onto the computer's buildings and stepped to
    # (164, 45), falls at tick 4650.
    "Defeat": (4650, None, "c1d4facb84ad02ee76aba9fa462de1398fb5b981b98f8c8f8072b1cba0062931",
               "89e0f1d8f93d7a8e1adb4e3205d28c1c584391be642501f2cb87723293f3decb"),
}


# A decided match plays on under "Victory" or "Defeat" for this many ticks. The word stands for
# three seconds, and the result is looked at every 30 ticks. Then the result screen opens.
FINISH_WAIT = 120

# The views of these with a finished structure in them (UNSMOOTHED).
SMOOTHED = ("aramon", "factory", "siege", "duel", "remains", "ruins", "target-tower",
            "target-cleared")


def frame(command, name, moves, *facts, terrain="Inner Circle", **options):
    """The camera can change without changing a single tick of either route."""
    ticks, focus, picture, digest = FRAMES[name]
    display = dict(options)
    if moves:
        # These routes and cameras use the fixed-start Inner Circle battle.
        display.update(moves=moves, random_start_locations=False)
    decided = name in ("Victory", "Defeat")
    requested = 8000 if decided else ticks
    played = ticks + FINISH_WAIT if decided else ticks
    if focus is not None:
        display["view_unit"] = focus
    command = [*command, "--terrain", terrain, "--seed", "7", "--resolution", "640x480",
               "--match-ticks", str(requested)]
    ladder, compare = LADDER, ["--check-renderer-ladder"]
    if name in SMOOTHED:
        ladder, compare = (), []
        if name.startswith("target-"):
            # No other check draws these on the card.
            check([*command, "--check-renderer-ladder"], f"{name} unsmoothed", [None], None, *LADDER,
                  *facts, display=display, snapshot=True, preferences=UNSMOOTHED)
    with tempfile.TemporaryDirectory() as folder:
        trace = Path(folder) / "battle.oat"
        report = check([*command, *compare, "--trace-digest", trace], name, [None], picture,
                       f"Ticks run: {played} of {requested}.", *ladder, *facts, display=display)
        data = trace.read_bytes()
        actual = hashlib.sha256(data[:16 + 144 * ticks]).hexdigest()
        if len(data) != 16 + 144 * played or actual != digest:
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
        # The tower order is slot 22, and so is the barracks on the same cell.
        target = "22 ARAKEEP" if barracks else "22 ARAAT"
        frame(command, name, moves, f"Selected local units: {count}.", f"FINAL slot {target} ",
              select_visible=True)
    elif name in ("aramon", "taros"):
        # Five units are in the field at tick 3000: the king and his tower,
        # the enemy monarch, his lodestone and the hall he is raising on
        # the site his builder claimed, at (164, 40).
        frame(command, name, moves, "Tick 3000: state d003de29, units 5, players 2, projectiles 0",
              "FINAL slot 22 ARAAT #2 XYZ 36175872,4128768,172490752 ", "FINAL slot 54 ARAKING ",
              "FINAL slot 299 tarlode #54 XYZ 134217728,4128768,38797312 ",
              "FINAL slot 264 TARHELL #50 XYZ 171966464,4128768,41943040 ", "FINAL slot 277 TARNECRO ")
    elif name == "factory":
        # At tick 6000 the same five units are in the field. The computer's
        # hall has grown and the ordered tower still stands.
        frame(command, name, moves, "Tick 6000: state 0a8a100a, units 5, players 2, projectiles 0",
              "FINAL slot 22 ARAAT ", "FINAL slot 264 TARHELL #50 XYZ 171966464,4128768,41943040 ",
              "FINAL slot 299 tarlode ")
    elif name == "siege":
        frame(command, name, moves, "FINAL slot 74 ARANGATE ",
              "Tick 5600: state 90b945a2, units 4, players 2, projectiles 1",
              "Model slot 74 at 256,216")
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
    # In the last view the enemy monarch is passing the site, and the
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
        # falls, at tick 5310, and the retreat does not run.
        del moves[3:]
        moves.append({"tick": 2000, "slot": 54, "x": 161, "z": 55, "build": "ARAAT"})
        moves.append({"tick": 4200, "slot": 54, "x": 149, "z": 47})
    else:
        moves.append({"tick": 3600, "slot": 54, "x": 164, "z": 45})
    return moves, retreat


def outcome_orders(flight, victory):
    """The orders that end the match in the asked outcome, with the retreat left waiting."""
    # The computer raises its dungeon at (162, 42), beside the road north,
    # and every hit bleeds from the match generator. Alone the king
    # loses the duel with the enemy monarch on either route. The walk onto
    # the computer's buildings, with the step to (164, 45), ends in Defeat at
    # tick 4650. A tower at (161, 55) is destroyed while it is raised; one
    # seven cells further south, at (161, 62), stands, and with the king's
    # step to (149, 47) it drops the enemy monarch at tick 6000. The retreat
    # stays later and does not run.
    moves = json.loads(Path(flight).read_text(encoding="utf-8"))["moves"]
    retreat = dict(moves[-1])
    retreat["tick"] = 7500
    if victory:
        del moves[3:]
        moves.append({"tick": 2000, "slot": 54, "x": 161, "z": 62, "build": "ARAAT"})
        moves.append({"tick": 4200, "slot": 54, "x": 149, "z": 47})
    else:
        moves.append({"tick": 3600, "slot": 54, "x": 164, "z": 45})
    return moves, retreat


def result(flight, command, victory):
    """Play on under the first result and stop when it opens, even with a later order waiting."""
    moves, retreat = outcome_orders(flight, victory)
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
    """Leave the tower early and meet the computer's defenders at their castle."""
    if hover:
        x, z, ticks = 21, 162, 6000
        # No castle stands in the west. The last step goes into the enemy
        # yard beside his start, to (150, 36), where he arrives at tick 3633
        # and the monarch fires on him. The monarch kills him at tick 5190.
        # The lodestone west of the yard is the building left standing.
        route = [(690, 154, 164), (1969, 154, 135), (2299, 162, 131), (2459, 162, 36), (3499, 150, 36)]
        # A frame is two steps: he falls on the second, and no other runs.
        facts = ("Defeat at tick 5190.", f"Ticks run: {5190 + FINISH_WAIT} of 6000.", "FINAL slot 277 TARNECRO ",
                 "FINAL slot 299 tarlode ")
    else:
        # The tower order takes the king off the road to the enemy start
        # while the computer finishes its castle at (162, 43) and raises a
        # hall south of it, at (163, 68). The later step reaches the fire of
        # the units they trained: at tick 6200 he is wounded, projectiles
        # are in flight, and the castle and the hall are still there. He
        # falls at tick 7110.
        x, z, ticks = 100, 120, 6200
        route = [(4000, 150, 60)]
        facts = ("FINAL slot 152 TARCASTL ", "FINAL slot 293 TARHELL ", "Ticks run: 6200 of 6200.")
    orders = [{"tick": 1, "slot": 54, "x": x, "z": z, "build": "ARAAT"}]
    orders.extend(dict(tick=t, slot=54, x=col, z=row) for t, col, row in route)
    report = check([*command, "--terrain", "Inner Circle", "--seed", "7", "--match-ticks", str(ticks),
                    "--resolution", "640x480"], "hover" if hover else "stationary attack", [None], None,
                   "Order after tick 1: BUILD ARAAT", *facts,
                   display={"moves": orders, "random_start_locations": False}, snapshot=True)
    if hover:
        if "FINAL slot 54 " in report:
            sys.exit(f"The defeated commander survived the hover route\n{report}")
        # The victor did not come through the fight unhurt.
        health = re.search(r"^FINAL slot 277 TARNECRO .* health (\d+)$", report, re.MULTILINE)
        if not health or not 0 < int(health[1]) < 16000:
            sys.exit(f"The enemy monarch was not wounded on the hover route\n{report}")
        return
    # He reaches the yard at tick 6087. The shots are in the air at the last sample.
    if not re.search(rf"^Tick {ticks}: .*projectiles [1-9]\d*$", report, re.MULTILINE):
        sys.exit(f"No projectile in flight at tick {ticks}\n{report}")
    health = re.findall(r"^(?:LIVE|FINAL) slot 54 ARAKING .* health (\d+)$", report, re.MULTILINE)
    if len(health) != 2 or not 0 < int(health[1]) < int(health[0]):
        sys.exit(f"Expected a surviving wounded commander\n{report}")


def watch_recording(native, user, size, device):
    """Start the skirmish from the main menu's Replays tab with one input device."""
    from check_native_fark import Player, automation, connect
    from check_native_library_actions import activate, open_library, select_row, select_tab

    with tempfile.TemporaryDirectory() as folder:
        game = automation.Game(
            native, os.environ["OA_KINGDOMS_GAME_DIR"], Path(folder),
            ["--game", "kingdoms", "--user-folder", str(user), "--resolution", size],
            keeps_data=False)
        try:
            with closing(connect(game)) as client:
                player = Player(client, game)
                player.reach("mainmenu1", [])
                open_library(player, device)
                select_tab(player, "replays", device)
                select_row(player, device)
                activate(player, "action.watch", device)
                player.reach("battle")
                client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
                game.wait_end()
        finally:
            game.stop()
    print(f"Kingdoms {size} {device}: Watch opened the skirmish")


def skirmish_chunks(data):
    """Find the local records in a TKD file, skipping player names and other metadata."""
    at = struct.unpack_from("<H", data, 6)[0]
    while at < len(data):
        if data[at] == 8:
            yield at
        at += 16 + struct.unpack_from("<I", data, at + 12)[0]


def recorded_battle(command):
    """Compare both players' kills and the actual weapon events on Inner Circle."""
    from check_native_playback import WATCH_LISTED

    # Select Inner Circle in the room. Follow the east road as in attack(),
    # this time with the live camera and mouse. F4 shows the scores after the
    # king kills an enemy unit and the opposing monarch kills him.
    right, up, left = key(1073741903, 79), key(1073741906, 82), key(1073741904, 80)
    start = fixed_start()
    start.insert(3, scrolled(263, 305, -5) + click(263, 352))
    play = start + [click(256, 185)] + [None] * 4650

    def pan(frame, arrow, duration):
        play[frame] = [arrow[0]]
        play[frame + duration] = [arrow[1]]

    pan(10, right, 63)
    play[75] = click(256, 185)
    pan(1300, up, 14)
    play[1350] = click(256, 169)
    pan(1640, right, 4)
    pan(1646, up, 2)
    play[1680] = click(256, 169)
    pan(1750, up, 48)
    play[1840] = click(256, 185)
    pan(2870, up, 3)
    pan(2876, left, 2)
    play[2880] = key(1073741885, 61)
    play[2920] = click(268, 280)
    watch = [None] * 4650
    for frame, events in WATCH_LISTED:
        watch[frame - 1] = events

    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        user = home / "player"
        replay = user / "Recordings" / "default" / "battle.tkd"
        game = [*command, "--user-folder", str(user)]
        os.environ["OA_KINGDOMS_COMBAT"] = "1"
        live = check(game, "fight on Inner Circle", play, None, "Terrain: Inner Circle,",
                     "Defeat at tick ", extra=["--net-record", str(replay)], profile_home=home)
        seen = check(game, "watch the fight", watch, None, "Recording ended at tick ",
                     ordered=["OA screen oa_library", "Recorded battle at tick 1,"], profile_home=home)
        del os.environ["OA_KINGDOMS_COMBAT"]
        board = [line for line in live.splitlines() if line.startswith("Leader board at ")]
        players = re.findall(r"\[(.*?) (\d+) (\d+) (\d+)\]", board[-1]) if board else []
        if len(players) != 2 or any(kills != "1" or int(score) == 0 for _, kills, _, score in players):
            sys.exit(f"Expected both players to score a kill on Inner Circle: {board}")
        for name, kills, losses, score in players:
            player = name.strip("()")
            result = f"Recorded player {player} ended with {kills} kills, {losses} losses, score {score}."
            if result not in seen:
                sys.exit(f"Watch disagrees with {board[-1]}\n{seen}")
            print(result)
        data = replay.read_bytes()
        records = {data[at + 16] for at in skirmish_chunks(data)}
        for kind, label in ((0x0e, "script"), (0x0f, "aim"), (0x10, "fire"), (0x0b, "projectile")):
            if kind not in records:
                sys.exit(f"No {label} record in the skirmish.")
        for event in ("FireWeapon", "Projectile"):
            pattern = rf"^{event} slot (\d+) at tick (\d+)$"
            fired = re.findall(pattern, live, re.M)
            played = re.findall(pattern, seen, re.M)
            if not fired or played != fired:
                sys.exit(f"{event} live {fired}, watched {played}")
            print(f"{event} matched all {len(fired)} launches, first slot {fired[0][0]} at tick {fired[0][1]}")


def recording(command):
    """Watch a room's skirmish from the Library, with both monarchs on its map."""
    from battle_steps import without_seed
    from check_native_library_actions import INPUTS
    from check_native_playback import WATCH_LISTED, press_f1, STOP, click as press

    recorded_battle(command)

    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        user = home / "player"
        replay = user / "Recordings" / "default" / "skirmish.tkd"
        game = [*command, "--user-folder", str(user)]
        orders = fixed_start() + [click(256, 185), None, None, click(320, 185)]
        play = orders + [None] * 180 + leave_battle()
        report = check(game, "record a skirmish", play, None, "Skirmish battle at tick 1,",
                       extra=["--net-record", str(replay)], profile_home=home)
        check_arrival(report)
        if not replay.is_file():
            sys.exit("The skirmish did not leave a recording.")
        window = [word for word in without_seed(command) if word != "--headless-check"]
        for setting in ("default", "off"):
            root = home / setting
            prefs = {} if setting == "default" else {"open-annihilation.replays.record": "off"}
            check(window, f"recording {setting}", fixed_start() + [None] * 15, None,
                  "Skirmish battle at tick ", extra=["--user-folder", str(root)],
                  preferences=prefs)
            files = list((root / "Recordings" / "default").glob("*.tkd"))
            if len(files) != int(setting == "default"):
                sys.exit(f"Recording {setting} left {files}.")
        for size in ("640x480", "1920x1080"):
            for device in INPUTS:
                watch_recording(command[0], user, size, device)
        os.environ["OA_NOTE_LIBRARY"] = "1"
        watch = [None] * 245
        for frame, events in [*WATCH_LISTED, (233, press_f1()), (238, press(*STOP))]:
            watch[frame - 1] = events
        seen = check(game, "watch the skirmish", watch, None, "WATCH slot ",
                     " ARAKING #14 XYZ ", " TARNECRO #59 XYZ ", profile_home=home,
                     ordered=["OA screen oa_library", "Recorded battle at tick 1,",
                              "Recording ended at tick ", "Stop watching", "OA screen oa_library"])
        if not re.search(r"^Dialog value library\.row\.replay\.1 .* Skirmish ", seen, re.M):
            sys.exit("The Library did not identify the skirmish.")
        moved = re.search(r"^WATCH slot \d+ ARAKING #14 XYZ (-?\d+),(-?\d+),(-?\d+) ", seen, re.M)
        if not moved:
            sys.exit("The recorded commander did not appear.")
        check_destination(moved)

        # The first local record follows the player names. Zero is no player's seat.
        data = bytearray(replay.read_bytes())
        at = next(skirmish_chunks(data))
        data[at + 1] = 0
        replay.write_bytes(data)
        check(game, "watch a recording with no sender", watch[:25], None,
              "The recording is incomplete.", without=("Recorded battle at tick ",),
              profile_home=home)


def main(command):
    """Start twice with the same seed and follow each commander through the menu."""
    play = click(563, 432)
    setup_again = click(121, 298)
    # Choose fixed starts, change maps and return, then restore random starts after play.
    locations = click(564, 138)
    setup = [None, click(121, 298), locations, click(257, 309), click(257, 287)]
    starts = check(command, "start locations",
                   setup + [play, None, *leave_battle(), setup_again, locations, play, None], None)
    slots = re.findall(r"^LIVE slot (\d+) (ARAKING|TARNECRO) ", starts, re.MULTILINE)
    if slots != [("54", "ARAKING"), ("277", "TARNECRO"), ("127", "ARAKING"), ("244", "TARNECRO")]:
        sys.exit(f"Unexpected fixed and random starts\n{starts}")

    check([*command, "--match-ticks", "100"], "orders from the room", fixed_start(), None,
          "Order after tick 1: MOVE slot 54 Move_Ground target XYZ ",
          "MOVE slot 54 final XYZ ", "arrived at tick ", moves=[(1, 54, 41, 190)])

    steps = fixed_start() + [click(256, 185), None, None, key(97, 4), click(336, 185)]
    steps += [None] * 70 + [key(109, 16), click(320, 185)]
    steps += [None] * 90 + [*leave_battle(), None, setup_again, play, None,
                            click(256, 185), None, None]
    # Let go off the first icon, then press and release on the tower across two frames.
    steps += [click(32, 404)[:2], click(224, 404)[::2], click(224, 404)[:2],
              click(224, 404)[2:], None, click(160, 185)]
    steps += [None] * 100 + leave_battle()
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
    wide += [click(224, 524), None, click(240, 245), None, *leave_battle(80, 60)]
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
    from check_native_start import region_digest
    save = [ctrl[0]] + key(115, 22) + [ctrl[1]]
    load = [ctrl[0]] + key(108, 15) + [ctrl[1]]
    with tempfile.TemporaryDirectory() as home:
        check(command, "save and load", start + [save, key(102, 9), key(13, 40), None, load,
                                                 key(13, 40)] + [None] * 4, None,
              "OA screen savegame", "Saved battle to ", "OA screen loadgame",
              "Restored chapter at tick ", profile_home=home)
        # Only the filename or the language changes in the battle's save announcement.
        pictures = []
        for language, letter in (("english", "f"), ("english", "w"), ("german", "f")):
            check(command, "saved skirmish announcement", start + [
                save, key(ord(letter), 9 if letter == "f" else 26), key(13, 40), None], None,
                  "Saved battle to ", extra=["--language", language], snapshot=True, pictures=pictures)
        if len({region_digest(picture, 640, 0, 20, 220, 54) for picture in pictures}) != 3:
            sys.exit("The battle's save announcement did not show the filename in the chosen language")
        # A directory in place of the file rejects the write, and a box says so.
        with tempfile.TemporaryDirectory() as folder:
            (Path(folder) / "Saves" / "f.tak").mkdir(parents=True)
            check(command, "cannot write a skirmish", start + [
                save, key(102, 9), key(13, 40), None, key(13, 40), None, key(1073741882, 58)], None,
                  extra=["--user-folder", folder],
                  ordered=("OA screen savegame", "Could not save battle to ", "Message box ok",
                           "Message answer 1", "F2Menu at "))
            check(command, "failed save in German", start + [
                save, key(102, 9), key(13, 40), None, key(13, 40), None, key(1073741882, 58)], None,
                  extra=["--user-folder", folder, "--language", "german"],
                  ordered=("OA screen savegame", "Speichern fehlgeschlagen: f.tak", "Message box ok",
                           "Message answer 1", "F2Menu at "))
        # With no room for the whole file the write fails, and the old save and its note stay.
        with tempfile.TemporaryDirectory() as folder:
            again = start + [save, key(102, 9), key(13, 40), None]
            check(command, "save to write over", again, None, "Saved battle to ",
                  extra=["--user-folder", folder])
            kept, note = (Path(folder) / "Saves" / name for name in ("f.tak", "f.tak.oa-content"))
            before = kept.read_bytes(), note.read_bytes()
            if os.name == "posix":
                check(native_offline.with_room(command, len(before[0])), "no room for a save", again,
                      None, extra=["--user-folder", folder],
                      ordered=("OA screen savegame", "Could not save battle to ", "Message box ok"))
                if ((kept.read_bytes(), note.read_bytes()) != before or
                        sorted(kept.parent.iterdir()) != [kept, note]):
                    sys.exit("A save that failed did not leave the old files as they were")
        # A new room has never started this battle. Load from it, then press
        # Exit and Restart. The monarch takes orders again at the fixed start.
        resume = [None, click(121, 298), click(143, 434), key(13, 40), None, None]
        restart = [key(1073741882, 58), click(256, 204), click(325, 200), None, None]
        check(command, "restart loaded skirmish", resume + restart + [click(256, 185), None],
              None, profile_home=home, ordered=("Restored chapter at tick ", "Ready for play.",
                                               "Ready for play.", "Skirmish battle at tick 1,",
                                               "Selected slot "))


def installed_key_bytes():
    """The installation's key file, comments and line endings included."""
    root = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    for name in ("Keys.TDF", "Keys.tdf", "keys.tdf"):
        path = root / name
        if path.is_file():
            return path.read_bytes()
    sys.exit("The installed key file is missing")


def expect_keys(saved, source, changes):
    """The saved file is the source with these keys' values, and no other byte differs."""
    expected = source
    for name, command in changes.items():
        expected, found = re.subn(rb"(?im)^(\s*" + name + rb"\s*=)[^;\n]*;", rb"\1 " + command + b";",
                                  expected)
        if found != 1:
            sys.exit(f"The installed key file has {found} lines for {name}")
    if saved != expected:
        lines = [f"{left!r} -> {right!r}"
                 for left, right in zip(expected.splitlines(), saved.splitlines()) if left != right]
        sys.exit(f"The key file is not the one expected: {len(expected)} bytes, {len(saved)}\n"
                 + "\n".join(lines[:9]))


def held_key(modifier, pressed):
    """Hold a modifier around one key press."""
    return [modifier[0]] + pressed + [modifier[1]]


def last_dialog(report):
    """What the last of Open Annihilation's screens showed."""
    return report[report.rfind("\nDialog oa_"):]


def worked(command, steps, *presses, **options):
    """The steps, then a click on each control named; any other press is taken as it is."""
    for press in presses:
        if isinstance(press, str):
            shown = last_dialog(check(command, f"before {press}", [*steps, None], None, **options))
            place = re.search(rf"^Dialog control {re.escape(press)} (\d+) (\d+) (\d+) (\d+)$", shown,
                              re.MULTILINE)
            if not place:
                sys.exit(f"The screen has no {press}\n{shown}")
            x, y, width, height = map(int, place.groups())
            press = click(x + width // 2, y + height // 2)
        steps = [*steps, press]
    return steps


# The key editor's controls.
ROW, ADD, BACK = "key-editor.row.n0", "key-editor.detail.add", "key-editor.back"
USE, CONFIRM, SAVE = "key-editor.capture.ok", "key-editor.clash.confirm", "key-editor.save"


def custom_key(command):
    """Give Kingdoms' own commands other keys in the key editor, then use them in battle."""
    os.environ["OA_NOTE_LIBRARY"] = "1"
    source = installed_key_bytes()
    bind = key(98, 5)
    f6 = key(1073741887, 63)
    ctrl = key(1073742048, 224)
    ctrl_c = held_key(ctrl, key(99, 6))
    ctrl_j = held_key(ctrl, key(106, 13))
    primary = key(1073742051, 227) if sys.platform == "darwin" else ctrl
    exclamation = held_key(key(1073742049, 225), key(49, 30))
    battle = [click(256, 185), None, None]
    # A letter is one key, and the file has a line for it alone and one with Shift.
    both = {rb"LOWER_B": b"CopyUnitToClipboard", rb"UPPER_B": b"CopyUnitToClipboard"}
    # A command no action of the list does, so it stays a row of the table's.
    copied = ": CopyUnitToClipboard.\n"
    # Games, the last section but one, then the button of its last row but one.
    open_entry = (scrolled(153, 229, -9) + click(153, 317) + scrolled(400, 229, -30)
                  + click(510, 251))
    opened = [None, click(604, 36), open_entry]
    found = ["key-editor.search", [{"kind": "text", "text": "CopyUnitToClipboard"}]]

    with tempfile.TemporaryDirectory() as folder:
        player = Path(folder) / "player"
        player.mkdir()
        options = dict(extra=("--user-folder", str(player)), profile_home=folder)
        saved_path = player / "keys" / "Keys.tdf"
        page = check(command, "Kingdoms' keys in the key editor", [*opened, None], None,
                     ordered=("OA screen oa_settings", "OA screen oa_key-editor"), **options)
        if "Dialog value key-editor.category Kingdoms key bindings\n" not in last_dialog(page):
            sys.exit(f"The key editor did not open on Kingdoms' own keys\n{page}")
        another = worked(command, opened, *found, ROW, ADD, **options)

        # A key no line of the file is for is refused, and Save changes nothing.
        refused = check(command, "a key the file cannot hold",
                        [*another, held_key(key(1073742050, 226), key(106, 13)), None], None, **options)
        if "Dialog value key-editor.capture.status Choose another key\n" not in last_dialog(refused):
            sys.exit(f"Alt+J was not refused\n{refused}")
        check(command, "no key changed", worked(command, opened, SAVE, **options) + [None], None,
              "Key layout saved", without=("Keys saved",), **options)
        if saved_path.exists():
            sys.exit("A save that changed no key wrote the key file")

        change = worked(command, another, bind, USE, SAVE, **options)
        check(command, "save a custom key", [*change, None], None,
              ordered=("OA screen oa_key-editor", "Keys saved", "Key layout saved"), **options)
        expect_keys(saved_path.read_bytes(), source, both)
        after = check(command, "the custom key in the editor",
                      worked(command, opened, *found, **options) + [None], None, **options)
        if f"Dialog value {ROW} CopyUnitToClipboard B Ctrl+C\n" not in last_dialog(after):
            sys.exit(f"The editor does not list the key saved\n{after}")
        used = check(command, "use the custom key", fixed_start() + [*battle, ctrl_c, bind],
                     None, ordered=(copied, copied), **options)
        if used.count(copied) != 2:
            sys.exit(f"The battle did not take both keys\n{used}")

        keys = player / "keys"
        saved_path.write_bytes(source)
        # An administrator may write to any folder.
        if os.name == "nt" or os.geteuid() != 0:
            with native_offline.unwritable(keys):
                check(command, "read-only key folder", [*change, None], None,
                      "Could not save the key file.", without=("Kingdoms could not start", "Keys saved"),
                      **options)
                if saved_path.read_bytes() != source:
                    sys.exit("A read-only key folder was modified")
        # The editor tells of a file it cannot read as it opens, and again at Save.
        malformed = b"this is not a key file\n"
        saved_path.write_bytes(malformed)
        closed = [*opened, key(13, 40)]
        for when, steps, line in (
                ("opened", opened, "Keys\nCould not read the key file.\n"),
                ("saved", [*closed, *change[len(opened):]],
                 "The layout was not saved: Could not read the key file.\n")):
            told = last_dialog(check(command, f"malformed key file, {when}", [*steps, None], None,
                                     without=("Kingdoms could not start", "Keys saved"), **options))
            if not told.startswith("\nDialog oa_notice ") or line not in told:
                sys.exit(f"The malformed key file was not told when {when}\n{told}")
        if saved_path.read_bytes() != malformed:
            sys.exit("A malformed key file was replaced")

        # The player's own layout cannot be written, so the key file goes back
        # to what it was, or away.
        blocked = player / "Keys" / "own-oa-default"
        shutil.rmtree(blocked, ignore_errors=True)
        blocked.parent.mkdir(exist_ok=True)
        blocked.write_bytes(b"")
        for before in (source, None):
            saved_path.unlink()
            if before is not None:
                saved_path.write_bytes(before)
            check(command, "a layout that cannot be written", [*change, None], None,
                  "The layout was not saved: ", without=("Key layout saved",), **options)
            if (saved_path.read_bytes() if saved_path.exists() else None) != before:
                sys.exit("A save that failed left the key file changed")
            saved_path.write_bytes(source)

    with tempfile.TemporaryDirectory() as folder:
        player = Path(folder) / "player"
        player.mkdir()
        options = dict(extra=("--user-folder", str(player)), profile_home=folder, timeout=120)
        # The player's keys folder does not exist until the save makes it.
        same = check(command, "use the first save in the same run",
                     [*change, key(27, 41), None, *fixed_start(), *battle, bind], None,
                     ordered=("Keys saved", copied), **options)
        if same.count("Keys saved") != 1:
            sys.exit(f"The keys were saved more than once\n{same}")
        expect_keys((player / "keys" / "Keys.tdf").read_bytes(), source,
                    both)

    with tempfile.TemporaryDirectory() as folder:
        player = Path(folder) / "player"
        player.mkdir()
        options = dict(extra=("--user-folder", str(player)), profile_home=folder, timeout=120)
        # Settings opened over the battle: the key works as soon as it is closed,
        # with the battle's menu under it.
        over = [*fixed_start(), *battle, held_key(primary, key(44, 54)), open_entry]
        during = worked(command, over, *found, ROW, ADD, bind, USE, SAVE, "settings.cancel", **options)
        # Finding Cancel's place saved the key too.
        (player / "keys" / "Keys.tdf").unlink()
        check(command, "use a key saved during the battle", [*during, key(27, 41), None, bind, None],
              None,
              ordered=("OA screen oa_key-editor", "Keys saved", copied), **options)

    with tempfile.TemporaryDirectory() as folder:
        player = Path(folder) / "player"
        saved_path = player / "keys" / "Keys.tdf"
        saved_path.parent.mkdir(parents=True)
        options = dict(extra=("--user-folder", str(player)), profile_home=folder)
        # A file from before gives B to Move, which every game has. The key
        # moves the king, the editor counts one change, and Reset takes it back.
        old = re.sub(rb"(?m)^(\s*LOWER_B\s*=)[^;\n]*;", rb"\1 UnitCommand Move;", source)
        saved_path.write_bytes(old)
        moved = check(command, "a key of an old file",
                      fixed_start() + [*battle, bind, click(320, 185)] + [None] * 90, None,
                      "UnitCommand Move", **options)
        check_arrival(moved)
        # The category menu, from its last entry but one to All actions.
        every = worked(command, opened, "key-editor.category", key(1073741905, 81), key(13, 40),
                       **options)
        counted = last_dialog(check(command, "the changes of an old file",
                                    worked(command, every, "key-editor.category", **options) + [None],
                                    None, **options))
        if "Dialog value key-editor.filter.changed Changed (1)\n" not in counted:
            sys.exit(f"Move is not the one changed command\n{counted}")
        chosen = worked(command, every, "key-editor.search", [{"kind": "text", "text": "Move"}],
                        "key-editor.row.order.move", **options)
        given_back = check(command, "Reset of an old file's key",
                           worked(command, chosen, scrolled(313, 250, -9), "key-editor.detail.reset",
                                  SAVE, **options) + [None],
                           None, "Keys saved", **options)
        if "Dialog value key-editor.detail.chord.2 M\n" not in given_back:
            sys.exit(f"The details do not list the old file's two keys\n{given_back}")
        installed = re.search(rb"(?m)^\s*LOWER_B\s*=\s*([^;\n]*);", source)[1]
        expect_keys(saved_path.read_bytes(), old, {rb"LOWER_B": installed})

        # A clash of the player's layout with the file does not keep the
        # editor from the list its button names.
        stop = worked(command, every, "key-editor.search", [{"kind": "text", "text": "Stop"}],
                      "key-editor.row.order.stop", ADD, held_key(ctrl, key(115, 22)), USE, CONFIRM,
                      SAVE, **options)
        check(command, "Stop on Ctrl+S", [*stop, None], None, "Key layout saved", **options)
        saved_path.write_bytes(source)
        clash = last_dialog(check(command, "the button beside a clash", [*opened, None], None, **options))
        if "Dialog value key-editor.category Kingdoms key bindings\n" not in clash or \
                f"Dialog control {ROW} " not in clash:
            sys.exit(f"The key editor did not open on Kingdoms' own keys\n{clash}")

    with tempfile.TemporaryDirectory() as folder:
        player = Path(folder) / "player"
        player.mkdir()
        options = dict(extra=("--user-folder", str(player)), profile_home=folder)
        # A free key, a key the engine gives the camera, and the symbol Shift
        # types, which the file has a line of its own for. The editor goes to
        # the command that lost its key.
        steps = worked(command, another, ctrl_j, USE, ADD, f6, USE, CONFIRM, BACK, ROW, ADD,
                       exclamation, USE, CONFIRM, SAVE, **options)
        check(command, "rebind a function key and a control key", [*steps, None], None,
              "Keys saved", **options)
        expect_keys((player / "keys" / "Keys.tdf").read_bytes(), source,
                    {rb"CTRL_J": b"CopyUnitToClipboard", rb"CTRLSHIFT_J": b"CopyUnitToClipboard",
                     rb"F6": b"CopyUnitToClipboard", rb"SYMBOL_21": b"CopyUnitToClipboard"})
        used = check(command, "use the rebound function and control keys",
                     fixed_start() + [*battle, ctrl_j, f6, exclamation, ctrl_c],
                     None, ordered=(copied,) * 4, timeout=120, **options)
        if used.count(copied) != 4:
            sys.exit(f"The battle did not take the four keys\n{used}")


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
    check_destination(final)


def check_destination(final):
    """Check the destination in both the battle and the recording."""
    x, y, z = map(int, final.groups())
    # The click is four map cells east. The walker stops within a cell of its goal.
    cell = 16 * 65536
    if abs(x - 42991616) > cell or y != 4063232 or abs(z - 199229440) > cell:
        sys.exit(f"{x},{y},{z} is outside the target cell's neighbourhood.")


if __name__ == "__main__":
    if sys.argv[1] == "--keys":
        key_families(sys.argv[2:])
    elif sys.argv[1] == "--custom-key":
        custom_key(sys.argv[2:])
    elif sys.argv[1] == "--controls":
        controls(sys.argv[2:])
    elif sys.argv[1] == "--build":
        construction(sys.argv[2:])
        production(sys.argv[2:])
    elif sys.argv[1] == "--mind-control":
        mind_control(sys.argv[2:])
    elif sys.argv[1] == "--recording":
        recording(sys.argv[2:])
    elif sys.argv[1] == "--both-computers":
        both_computers(sys.argv[2:])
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
