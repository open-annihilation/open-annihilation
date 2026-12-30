#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive both installed books from the main menu, through their opening battles."""

import hashlib
import os
import re
import sys
import tempfile
from pathlib import Path

from battle_steps import DARIEN_FRAME, LADDER, check, click, darien_steps, key, leave_battle, secondary
from check_native_start import VERSION_BAND


def scroll(scan, cells):
    """Hold an arrow key while panning across the map."""
    down, up = key(1073741824 + scan, scan)
    return [down] * cells + [up]


def intercept_steps():
    """Sail the Cult ship south to meet the transports, then run down the one that slips past."""
    door, player, ok, start = darien_steps()
    steps = [door, player + click(368, 236), ok, start, key(13, 40)]
    # Opening view (3296, 0). The ship is the click at (288, 115). Seventy
    # cells down, the order lands on cell (213, 86): the transports that stop
    # to fight are inside the ship's range there and it is outside theirs.
    # Seven waves of three leave the south shore, the last at tick 2200.
    # The fight is close: from the cell to the west, (212, 86), the chapter
    # is lost at tick 3240 whatever the later orders.
    steps.append(click(288, 115) + scroll(81, 70) + key(109, 16) + click(112, 226))
    # A transport that was not sunk at its first halt sails west for the
    # lighthouse. The ship is still selected: follow along that course, to
    # cell (82, 124), and sink it on the way.
    steps.extend([None] * (3200 - len(steps)))
    steps.append(scroll(80, 139) + scroll(81, 40) + key(109, 16) + click(240, 200))
    # The last transport is sunk on the second course, at tick 5100, before
    # a third order is needed.
    steps.extend([None] * (6500 - len(steps)))
    # The result panel stays up. Proceed returns to the book, then Play opens the next chapter.
    # Victory Proceed is 534,407 39x51, so its centre is 553,432.
    return steps + [click(553, 432), start, key(13, 40)] + [None] * 105


def escort_steps():
    """Send the eight escorts north, then give Emen one order to the well."""
    # Return to the opening camera after each order so the next unit can
    # be picked by its model. All eight leave on the same simulation tick.
    up, down = 82, 81
    orders = []
    for x, y, to_x, to_y in (
        (336, 136, 336, 232), (336, 232, 304, 248),
        (176, 168, 272, 184), (112, 168, 352, 184),
        (128, 248, 320, 168), (272, 264, 304, 136),
        (192, 280, 272, 104), (128, 312, 304, 168),
    ):
        orders += click(x, y) + scroll(up, 50) + click(to_x, to_y) + scroll(down, 50)
    steps = darien_steps() + [key(13, 40), orders]

    # Opening view (976, 2520). A click at (240, 200) floors to the named cell.
    # (118, 84) is inside the radius of 15 around the well at (130, 76).
    # One order, after the escorts have left.
    view_x, view_y = 976, 2520
    sx = 240
    cell_x, cell_z = 118, 84
    dx = (cell_x * 16 - sx - view_x) // 16
    dy = (cell_z * 16 - 232 - view_y) // 16
    events = click(192, 216)
    if dx:
        events += scroll(79 if dx > 0 else 80, abs(dx))
    if dy:
        events += scroll(81 if dy > 0 else 82, abs(dy))
    events += key(109, 16) + click(sx, 200)
    tick = 250
    steps.extend([None] * (tick + 4 - len(steps)))
    steps.append(events)
    return steps


def check_name(command, name, steps, hidden, visible, *facts, preferences=None):
    """Require both pictures of the name box, whichever half of the blink comes first."""
    pictures = []
    # The caret changes every eight draws. Leave the keyboard idle between samples.
    for idle in (0, 8):
        report = check(command, name, steps + [None] * idle, None, "OA screen playerdialogue",
                       *facts, snapshot=True, pictures=pictures, preferences=preferences)
    actual = [hashlib.sha256(picture).hexdigest() for picture in pictures]
    if set(actual) != {hidden, visible}:
        sys.exit(f"{name}: frames {actual}, expected {hidden} and {visible} in either order")
    return report


def main(command):
    """Use fresh profiles so that no test relies on another's progress."""
    door, player, ok, start = darien_steps()
    back = click(78, 432)
    illustration = click(425, 215)
    darien = [door, player, ok]
    iron = [door, player + click(368, 236), ok]
    walk = "2ac83abaaa766380d18944d3129b2ecebf7d8bb250c1c8bfbb1492a85ee960e4"
    before_k = "0da06eb856d76e15649e1dfbfbd0b6e9d4a070f1105a0882ef6288102e913255"
    report = check_name(
        command, "chooser", [door, player],
        walk, "f403da956effeee9e8cde5c71fa1d32136b0438ed48b3864da0e2cfbceac0521",
        "Book of Darien: 48 chapters",
        "1. All Hell Broken Loose (takmission01_mt.ota)",
        "48. The Heavens Will Quake (takmission47_ph.ota)", "The Iron Plague: 25 chapters",
        "1. Blood and Gold (takx01_dh.ota)", "25. Perilous Balance (takx25_dh.ota)",
    )
    if len(re.findall(r"^\d+\. .*\(.*\.ota\)$", report, re.MULTILINE)) != 73 or "OA screen bod" in report:
        sys.exit("Incomplete book listing or unexpected acceptance")
    # The second press on an installed campaign accepts the edited name.
    def twice(y):
        move, press, release = click(368, y)
        return [[move, press, release], [move, dict(press, clicks=2), dict(release, clicks=2)]]

    check(command, "open book by double click", [door, player, *twice(236), start, key(13, 40)],
          None, "OA screen bod", "The Iron Plague, chapter 1: Blood and Gold",
          "Terrain: takx01_dh.ota,", "Campaign battle at tick 0,")
    for reason, steps in (("no player", [door, *twice(236)]),
                          ("below books", [door, player, *twice(284)])):
        report = check(command, reason, steps, None, "OA screen playerdialogue")
        if "OA screen bod" in report:
            sys.exit("Campaign double click accepted with " + reason)
    # Type "Wxxk", then replace the middle pair and compare with the original chooser.
    shift_down, shift_up = key(1073742049, 225)
    left = key(1073741904, 80)
    corrected = (click(199, 138) + [shift_down] + key(119, 26) + [shift_up]
                 + key(120, 27) * 2 + key(107, 14) + left + [shift_down]
                 + left * 2 + [shift_up] + key(97, 4) + key(108, 15))
    check_name(command, "correct player", [door, corrected], walk, before_k)
    # The same name and caret with the ends reached by Home and End.
    home, end = key(1073741898, 74), key(1073741901, 77)
    ends = (click(199, 138) + key(97, 4) + key(108, 15) + key(107, 14) + home + [shift_down]
            + key(119, 26) + [shift_up] + end + left)
    check_name(command, "home and end in the name", [door, ends], walk, before_k)
    # Select just "al" in "Walk". The selection ends before the k.
    middle = player + left + [shift_down] + left * 2 + [shift_up]
    check_name(command, "selected letters", [door, middle],
               "b723822d9cfeae50d06c17f1f74da590c6a127f32bdc7104e0680aa80c1beb6e",
               "4610c447df861bc9cfd2aa4d05d02deed1c8e3d0002e86a097a05bda820efc1d")
    check_name(command, "caret before k", [door, player + left] + [None] * 7, walk, before_k)
    report = check_name(command, "empty name", [door, ok],
                        "773f8b1105c00ac0a3c8956816c95da04fd609d5747c7d9d6f3ff39d0ff63db6",
                        "0335ee520186f158efb5d9a6f7fef3649236bb282a8379e5104debb2ae9f0ef9")
    if "OA screen bod" in report:
        sys.exit("Accepted an empty player")
    # The accepted player's name and earned page limits remain on the book,
    # including after a switch, cancel or defeat.
    darien_book = "23930748dc4766a18d184e033f28b10a2e0c8ace450983363d0b6c0a4edab856"
    iron_book = "14fda60e2f9a0d115dd68f57e8e15b8fc61a3e07f245c30f773ec816ee17ac3e"
    check(command, "Darien", darien, darien_book, "Book of Darien, chapter 1: All Hell Broken Loose")
    check(command, "Iron", iron, iron_book, "The Iron Plague, chapter 1: Blood and Gold")
    # Hover and double-click the unavailable row. OK must still choose Darien.
    missing = [door, player + click(368, 236) + click(368, 236)]
    report = check_name(command, "missing expansion", missing,
                        "692f30b05511db749e8a5377e8d26504f9837a3fa7f0b26a70c8460da9a89b9d",
                        "da4b5edfa12aa1d32fdd84a3adf04f6a8f6e1c3bd66861d7ceeef60a01aae462",
                        "Book of Darien: 48 chapters",
                        preferences={"PretendNoExpansion": 1,
                                     "IronPlagueNoticeFolder": os.environ["OA_KINGDOMS_GAME_DIR"]})
    if "The Iron Plague: 25 chapters" in report or "OA screen bod" in report:
        sys.exit("An unavailable campaign was listed as playable or accepted")
    check(command, "base book", missing + [ok],
          darien_book,
          "Book of Darien, chapter 1: All Hell Broken Loose",
          preferences={"PretendNoExpansion": 1,
                       "IronPlagueNoticeFolder": os.environ["OA_KINGDOMS_GAME_DIR"]})
    # Reopen the chooser and change books twice without retyping the active name. Change User
    # is drawn pressed in until it was used once, and raised from then on, as in the original.
    change = click(143, 431)
    # A press on a row leaves the keyboard with the name; Tab gives it to the campaigns.
    tab = key(9, 43)
    switch = darien + [change, click(368, 215), tab, key(1073741905, 81), ok]
    check(command, "switch to Iron", switch,
          "127d191cdf08d9cba9c4ba6cd8d526e08e1c48d450be9fb393a5ecd8305b760d",
          "All Hell Broken Loose\nChapter takmission01_mt\nOA screen bod\nPlayerCampaignDialogue\nOA screen playerdialogue\nThe Iron Plague, chapter 1")
    check(command, "switch back to Darien", switch + [change, click(368, 236), tab, key(1073741906, 82), ok],
          "7f295c29875bd6b0e52c05938b0b1e114acde3eda9c26893914ea76e1e108bf8",
          "Blood and Gold\nChapter takx01_dh\nOA screen bod\nPlayerCampaignDialogue\nOA screen playerdialogue\nBook of Darien, chapter 1")
    check(command, "cancel", darien + [click(143, 431), click(368, 236), click(140, 372)],
          "6b9bf250f606152d67c8798b65912aed8fb5224497db71335f40a7e5ff965459", "OA screen bod\nPlayerCampaignDialogue\nOA screen playerdialogue\nBook of Darien, chapter 1")
    # The chapter picture and the keyboard leave the same book visible.
    # Return the pointer to its position on entry for the two pinned book pictures.
    for steps, title, digest, orders in (
        (darien, "Darien", darien_book, "Get Emen to the well on the East side of town."),
        (iron, "Iron", iron_book, "The Cult of Lokken ship cannot be destroyed."),
    ):
        # The arrows turn no page: the next chapter is not open.
        for name, action in (("picture", illustration), ("B", key(98, 5)), ("F2", key(1073741883, 59)),
                             ("Right", key(1073741903, 79)), ("Left", key(1073741904, 80))):
            report = check(command, f"{title} {name}", steps + [action, [ok[0]]], digest, "OA screen bod")
            if "Loading:" in report or orders in report:
                sys.exit(f"{title} {name} started the match or showed orders over the book")
    check([*command, "--match-ticks", "1", "--seed", "7"], "Darien one tick",
          darien + [start], None, "Requested match seed: 7", "Mission started. Live units: 62.",
          "Ticks run: 1 of 1.")
    # Both chapters open by themselves and wait at tick 0 under their aims.
    started = ("Loading: Walk, 200 units per seat", "Match phase: 3", "Ready for play.",
               "Loading screen: 41% to 75%, movie picture 154 of 234")
    darien_start = check(command, "Darien start", darien + [start, [illustration[0]]],
          "706e02db58eca7444736a244ab98929539412af4ae82b49dd3beb4e20e13e2d0",
          "Mission objectives: 1 victory, 1 defeat.", "MoveUnitToRadius NPCEMEN at 130,76 radius 15",
          "Campaign file: camps/book of darien.tdf",
          "missions/takmission01_mt.ota, 61 unit placements, 1 markers, 0 features",
          "Terrain loaded: 148 sections, 36864 plots, 9216 sight words.",
          "StartPos1: 77,173 cells", "missions/takmission01_mt.tnt, 9216 graphic cells",
          "missions/takmission01_mt.cob, 1443 bytes, 3 entries, program bound",
          "Campaign seat 0 ARAMON colour 3 active 1", "Campaign seat 1 TAROS colour 1 active 1",
          "Campaign seat 9 ARAMON colour 8 active 0", "Mission started. Live units: 62.",
          "Map triggers: 2", "Trigger 0 at 130,76 radius 25", "Trigger 1 at 32,46 to 112,84",
          "NPCEMEN #8 XYZ 76546048,5242880,181403648 facing 32768 health 1840",
          "ARASWORD #4 XYZ 72351744,5242880,183500800 facing 55523 health 2500", *started)
    if len(re.findall(r"^LIVE slot [0-9]+ TARZOM ", darien_start, re.MULTILINE)) != 50:
        sys.exit("Darien's Taros placements differ")
    iron_start = check(command, "Iron start", iron + [start, [illustration[0]]],
          "d55ecb73077f76f37f75ea3a7332a44fcfa58854fd8106881fb9f4e27811d4ed",
          "Mission objectives: 1 victory, 1 defeat.", "KillAllOfType VERTRANS", "AllUnitsKilledOfType TARCSHIP",
          "Campaign file: camps/the iron plague.tdf", "Mission description: Destroy Verunan ships",
          "missions/takx01_dh.ota, 22 unit placements, 2 markers, 0 features",
          "Terrain loaded: 76 sections, 43200 plots, 10800 sight words.",
          "missions/takx01_dh.tnt, 10800 graphic cells",
          "missions/takx01_dh.cob, 1856 bytes, 3 entries, program bound",
          "Campaign seat 0 TAROS colour 1 active 1", "Campaign seat 1 VERUNA colour 0 active 1",
          "Mission started. Live units: 22.", "Map triggers: 1", "Trigger 1 at 17,42 radius 20",
          *started)
    if len(re.findall(r"^LIVE slot [0-9]+ VERMAN ", iron_start, re.MULTILINE)) != 13:
        sys.exit("Iron Plague's Veruna placements differ")
    check([*command, "--match-ticks", "100", "--seed", "7", "--check-renderer-ladder"],
          "Darien battle", darien + [start],
          DARIEN_FRAME,
          "Map ticks: 100, trigger hits: 22, victory checks: 4, defeat checks: 4.",
          "Battle view: 640x480 at 976,2512 pixels, visible units: 12.",
          *LADDER)
    chapter = darien_steps() + [key(13, 40), click(192, 216), click(260, 180)]
    pause = key(1073741882, 58)
    # F2, the installed briefing key, covers the battle with the chapter's game
    # information on its briefing page. Escape returns to the same battle,
    # where F1 opens the battle menu.
    briefing = darien_steps() + [key(13, 40), key(1073741883, 59), None, key(27, 41), None, pause, None]
    check(command, "briefing key in a chapter", briefing, None,
          "Briefing at tick 1.", "Game information page gameinfobriefing", "Game information closed", "F2Menu at ")
    save_button = click(424, 204)
    save = [pause, save_button, key(102, 9), key(13, 40), key(27, 41)]
    # A loaded chapter waits under its aims for a key, as a new one does.
    begin = key(32, 44)
    resume = [None, None, pause, click(340, 204), key(13, 40), begin]
    check([*command, "--seed", "7"], "resume a chapter while Emen is moving",
          chapter + save + resume + [None] * 12, None,
          "OA screen savegame", "Saved chapter to ", os.path.join("Walk", "f.tak"), "F2Menu closed at tick 3.",
          "OA screen loadgame", "Restored chapter at tick 3.", "Campaign battle at tick 3,")
    # Leave for the main menu and open the journal again, cancel the file list,
    # then load without starting a fresh battle.
    book_load = click(496, 432)
    escape = key(27, 41)
    reopen = [*leave_battle(), door, player, ok]
    east = click(639, 230)[:1]
    reopened = check([*command, "--seed", "7"], "load from the campaign book",
                     chapter + save + [*reopen, book_load, escape, book_load, east, key(13, 40), begin, None, None],
                     None, "Saved chapter to ", "Restored chapter at tick 3.",
                     "Campaign battle at tick 3,", "Scrolled view to 1008,2512 at tick 5.")
    if reopened.count("OA screen loadgame") != 2 or reopened.count("Campaign battle at tick 0,") != 1:
        sys.exit(f"Expected cancellation to leave the book open and a single fresh start\n{reopened}")
    # A preview is independent of the mission saved in the file. Switch books before loading.
    # The book's own word opens every chapter, and its arrow turns to the next one.
    unlock = [event for letter in "wasabi" for event in key(ord(letter), ord(letter) - 93)]
    switch_book = [*reopen, change, click(368, 236), ok, unlock, click(620, 370)]
    resumed = check([*command, "--seed", "7"], "load Darien while browsing Dark Hulls",
                    chapter + save + switch_book + [book_load, key(13, 40), begin, None, *reopen],
                    None, "The Iron Plague, chapter 2: Dark Hulls", "Restored chapter at tick 3.",
                    "Campaign battle at tick 3,")
    if "Scrolled view" in resumed:
        sys.exit("Loading from the middle of the book moved the camera")
    if "Book of Darien, chapter 1: All Hell Broken Loose" not in resumed.split("Restored chapter")[-1]:
        sys.exit(f"Leaving the loaded mission did not return to its own page\n{resumed}")
    check([*command, "--seed", "7"], "resume the flying escort in Iron Plague",
          iron + [start, key(13, 40)] + [None] * 12 + save + resume + [None] * 15, None,
          "Mission started. Live units: 22.", "Restored chapter at tick 13.",
          "Campaign battle at tick 13,")
    # Accept Load from the keyboard while the pointer remains on the east edge.
    check([*command, "--seed", "7"], "scroll after loading a chapter",
          chapter + save + resume[:-2] + [east, key(13, 40), begin, None, None], None,
          "OA screen loadgame", "Restored chapter at tick 3.", "Scrolled view to ")
    # Save owns the clicks, but releasing an arrow or moving to an edge
    # still determines whether the camera pans when play resumes.
    right = key(1073741903, 79)
    cancel = key(27, 41)
    paused = darien_steps() + [key(13, 40), pause]
    dismiss = [cancel, cancel, None, None]
    released = check(command, "release the arrow inside Save",
                     paused + [[right[0]], save_button, [right[1]]] + dismiss,
                     None, "OA screen savegame", "F2Menu closed at tick 1.")
    if "Scrolled view" in released:
        sys.exit("The camera kept moving after the arrow was released inside Save")
    # The right button presses OK as the left one does, and the battle menu is next.
    check(command, "secondary click on Save and move to the edge",
          paused + [save_button, key(102, 9), secondary(436, 350), click(639, 230)[:1]] + dismiss[1:],
          None, "OA screen savegame", "Saved chapter to ", "F2Menu closed at tick 1.", "Scrolled view to ")
    live = check(command, "play and abandon",
          darien + [start, key(13, 40), click(192, 216), click(260, 180), *leave_battle(), back[:1]],
          "5aa95a76e67d5624d7856fe2000aac1c4662d4a90f72433d1239c8c842382c5a",
          "Campaign battle at tick 0, visible units 12.", "OA screen mainmenu1",
          cover=VERSION_BAND)
    # The starting view touches the south edge. Its origin moves from
    # (976, 2512) to (784, 2224), keeping the bottom of the map visible.
    larger = check([*command, "--resolution", "1024x768"], "larger chapter desktop",
          darien + [start, key(13, 40), click(384, 504), click(452, 468),
                              *leave_battle(192, 144), back[:1]],
          None, "Play area: 896x720 pixels.", "OA screen mainmenu1")
    for chapter in (live, larger):
        emen = re.search(r"^LIVE slot (\d+) NPCEMEN ", chapter, re.MULTILINE)
        if (not emen or f"Selected slot {emen[1]}\n" not in chapter or
                f"MOVE slot {emen[1]} Move_Ground target XYZ 81002496,5242880,179044352" not in chapter):
            sys.exit(f"The live campaign did not select and move Emen\n{chapter}")
    # Previous leaves the pointer over Exit. The help line stays empty until
    # the pointer moves on the main menu, as it does in "play and abandon".
    ticks = check([*command, "--match-ticks", "306", "--seed", "7"], "return",
          darien + [start, key(27, 41), back],
          "a594d57da4994a977331b48824caaa274bc50e978cd54ae724795a70aeb90b1e", "OA screen mainmenu1",
          "Requested match seed: 7", "Mission started. Live units: 62.", "Ticks run: 306 of 306.",
          cover=VERSION_BAND)
    checks = re.search(r"Map ticks: 306, trigger hits: (\d+), victory checks: (\d+), defeat checks: (\d+)\.", ticks)
    if not checks or min(map(int, checks.groups())) <= 1:
        sys.exit("Darien did not keep evaluating triggers and both mission conditions")

    for side in ("Victory", "Defeat"):
        condition = re.search(rf"{side} condition 1: (\d+) queries, satisfied 0, celebrated 0\.", ticks)
        if not condition or int(condition.group(1)) <= 1:
            sys.exit(f"{side} condition was not checked repeatedly or differs from the original save")

    # The original save is paused at this tick. Compare Emen by type and
    # position, since the unit pool can assign different slots on each run.
    if not re.search(r"^FINAL slot \d+ NPCEMEN #\d+ XYZ 76546048,5242880,181403648 facing 32768 health 1840 seat 0\b",
                     ticks, re.MULTILINE):
        sys.exit("Emen differs from the opening Darien save")

    def zombies(phase):
        rows = re.findall(rf"^{phase} slot (\d+) TARZOM #\d+ XYZ ([-\d,]+) ", ticks, re.MULTILINE)
        return dict(rows)

    before, after = zombies("LIVE"), zombies("FINAL")
    if len(before) != 50 or not any(before[slot] != after[slot] for slot in before.keys() & after.keys()):
        sys.exit("No surviving Taros zombie moved during the opening encounter")

    # Sending Emen ahead without the escort gets him killed. He outruns the
    # zombies to the rocks, stands there, and they catch him: the order
    # arrives, then the mission is lost. Saving the displayed frame must not
    # change a tick, including the random streams.
    def lost_after_arrival(name, report):
        """The walk arrived within a cell of its goal and the only result is a later defeat."""
        final = re.search(r"^MOVE slot 72 final XYZ (-?\d+),5242880,(-?\d+) arrived at tick (\d+)$",
                          report, re.MULTILINE)
        results = re.findall(r"^(Victory|Defeat) at tick (\d+)\.", report, re.MULTILINE)
        cell = 16 * 65536
        if (not final or abs(int(final[1]) - 84934656) > cell or abs(int(final[2]) - 121634816) > cell or
                len(results) != 1 or results[0][0] != "Defeat" or not int(final[3]) < int(results[0][1])):
            sys.exit(f"{name}: expected Emen to arrive and then be lost\n{report}")
        return int(results[0][1])

    with tempfile.TemporaryDirectory() as folder:
        traces = []
        # Return the pointer to the same point as in the opening book check.
        for mode, digest in (("display", darien_book),
                             ("no snapshot", None)):
            trace = Path(folder) / (mode + ".oat")
            # The window must outlast the walk, the fight at the rocks and the banner.
            loss = check([*command, "--match-ticks", "1200", "--seed", "7", "--trace-digest", trace],
                         "unescorted " + mode, darien + [start, [ok[0]]], digest,
                         moves=[(1, 72, 81, 116)])
            lost_after_arrival("unescorted " + mode, loss)
            if loss.count("Book of Darien, chapter 1: All Hell Broken Loose") != 2:
                sys.exit("Defeat did not return to the opening chapter")
            traces.append(trace.read_bytes())
        if not traces[0] or traces[0] != traces[1]:
            sys.exit("Saving a picture changed the unescorted mission trace")

    # The same order through the desktop. The walk reaches the rocks and is
    # lost there afterwards, at tick 930.
    opening = darien + [start, key(13, 40)]
    move = [click(192, 216), key(1073741906, 82) * 50, click(320, 104)]
    early = opening + move
    ordered = ("Selected slot 72", "MOVE slot 72 Move_Ground target XYZ 84934656,5242880,121634816")
    lost = lost_after_arrival("unescorted arrival",
                              check([*command, "--seed", "7"], "unescorted arrival",
                                    early + [None] * (1100 - len(early)), None, *ordered))
    if lost != 930:
        sys.exit(f"unescorted arrival: expected the defeat at tick 930, not {lost}")
    # The battle goes on for 120 ticks under the banner, which is still up 1054 frames
    # from the menu, and the result panel opens on frame 1055. It stays up until
    # Proceed: the chapter is not left early.
    for frames, opened in ((1054, False), (1055, True)):
        report = check([*command, "--seed", "7"], f"live defeat frame {frames}",
                       early + [None] * (frames - len(early)), None, *ordered,
                       'text "Defeat": its text is drawn.')
        lost = lost_after_arrival(f"live defeat frame {frames}", report)
        if (report.count("Book of Darien, chapter 1: All Hell Broken Loose") != 1 or
                report.count("Ready for play.") != 1 or "\nProceed\n" in report or
                lost != 930 or "Campaign battle at tick 930," not in report or
                "Tick 1000: state " not in report or ("Opened guis/Defeat.gui" in report) != opened):
            sys.exit(f"The defeat left the chapter before Proceed on frame {frames}\n{report}")
    # Escape or a gamepad's B under "Defeat" opens the panel at once, and the next press
    # leaves it for the main menu.
    pad_b = [{"kind": "pad_down", "button": "b"}, {"kind": "pad_up", "button": "b"}]
    asked = 1000
    for name, press in (("Escape", key(27, 41)), ("B", pad_b)):
        shown = early + [None] * (asked - len(early)) + [press, None, None]
        report = check([*command, "--seed", "7"], f"live defeat {name}", shown, None, *ordered,
                       'text "Defeat": its text is drawn.', "Opened guis/Defeat.gui")
        if "OA screen mainmenu1" in report.split("Opened guis/Defeat.gui", 1)[-1]:
            sys.exit(f"{name} under Defeat went past the results\n{report}")
        report = check([*command, "--seed", "7"], f"live defeat {name} twice", [*shown, press, None],
                       None, *ordered, "Opened guis/Defeat.gui", "\nMainMenu\n")
        after = report.split("Opened guis/Defeat.gui", 1)[-1]
        if "OA screen mainmenu1" not in after or "Ready for play." in after:
            sys.exit(f"{name} on the results did not open the main menu\n{report}")
    # Proceed on the next frame plays the chapter again, without the book.
    # Defeat Proceed is 534,407 36x51, so its centre is 552,432.
    restart = early + [None] * (1055 - len(early)) + [click(552, 432) + key(27, 41)]
    report = check([*command, "--seed", "7"], "live defeat restart",
                   restart, None, *ordered,
                   "Campaign battle at tick 930,", 'text "Defeat": its text is drawn.',
                   "\nProceed\n")
    lost = lost_after_arrival("live defeat restart", report)
    after = report.split("\nProceed\n", 1)[-1]
    if (report.count("Book of Darien, chapter 1: All Hell Broken Loose") != 1 or
            report.count("Ready for play.") != 2 or
            "Ready for play." not in after or
            "OA screen bod" in after or
            "Aims at 1,46 opened at tick 0." not in after or
            "Campaign movie Movies\\ARAMON.bik: skipped" not in after or
            lost != 930):
        sys.exit(f"Defeat did not replay the chapter\n{report}")

    # Let the victory banner expire, press Proceed, then start the newly unlocked chapter.
    # The second mission has a different set of slots and a different goal.
    escorted = escort_steps()
    # The one order is at frame 254 and the chapter is won at tick 1260.
    # Leave time for the banner to expire and the result panel to open.
    # Proceed returns to the book, then Play starts chapter 2.
    # Victory Proceed is 534,407 39x51, so its centre is 553,432.
    escorted.extend([None] * (1500 - len(escorted)))
    escorted += [click(553, 432), start, key(13, 40), None, click(336, 296), click(336, 232)]
    escorted.extend([None] * 100)
    won = check([*command, "--seed", "7"], "escort and advance", escorted, None,
                "Selected slot 72", 'text "Victory": its text is drawn.',
                "Campaign progress SavedGames/Walk/highwater.tak",
                "Book of Darien, chapter 2: Victims, Not Victors",
                "Campaign mission: missions/takmission02_mt.ota, 105 unit placements",
                "MoveUnitToRadius NPCEMEN at 128,34 radius 16",
                "missions/takmission02_mt.cob, 719 bytes, 3 entries, program bound",
                "Mission started. Live units: 106.", "LIVE slot 65 NPCEMEN ",
                "Selected slot 65", "MOVE slot 65 Move_Ground target XYZ 22020096,5242880,173539328")
    # The split-leg walk won at 3510 and the next order arrived at 68.
    # One order, after the eight escorts have left, reaches the well at tick
    # 1255 and the chapter is won at 1260. The chapter-2
    # order then arrives at tick 54.
    results = re.findall(r"^(Victory|Defeat) at tick (\d+)\.", won, re.MULTILINE)
    arrival = re.search(r"^MOVE slot 65 final XYZ .* arrived at tick (\d+)$", won, re.MULTILINE)
    if (results != [("Victory", "1260")] or won.count("Campaign battle at tick 0,") != 2 or not arrival or
            arrival[1] != "54"):
        sys.exit(f"Expected a single victory and a live move in the next mission\n{won}")

    # The ship outranges the transports and its flying escort follows it. It
    # sinks what comes to it and catches the last one on the second course.
    # Proceed returns to the book, then play the start of Dark Hulls.
    naval = check([*command, "--seed", "7"], "intercept and advance", intercept_steps(), None,
                  "The Iron Plague, chapter 1: Blood and Gold", "MakeSelectable,VTOL_Follow",
                  "MOVE slot 162 Move_Ground", "MOVE slot 162 final", "Victory at tick",
                  "Campaign progress SavedGames/Walk/highwaterEXPthe iron plague.tdf.tak",
                  "The Iron Plague, chapter 2: Dark Hulls", "Campaign mission: missions/takx02_ph.ota",
                  timeout=120)
    results = re.findall(r"^(Victory|Defeat) at tick (\d+)\.", naval, re.MULTILINE)
    if results != [("Victory", "5100")] or naval.count("MOVE slot 162 Move_Ground") != 2:
        sys.exit(f"Expected two orders to the ship and a single victory at tick 5100\n{naval}")
    if naval.count("Campaign battle at tick 0,") != 2 or naval.count("Tick 100:") != 2:
        sys.exit(f"Expected both Iron Plague battles to run through tick 100\n{naval}")


if __name__ == "__main__":
    main(sys.argv[1:])
