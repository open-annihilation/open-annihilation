#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play Darien orders from the installed chapter book using the battle controls."""

import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from battle_steps import click, darien_steps, key, secondary
from check_native_campaign import scroll


def crossing_steps():
    """One order takes Joreth to the shore trigger; the ship loads him and sails north."""
    steps = dict(enumerate(darien_steps() + [key(13, 40)], 1))
    left, top = 80, 244

    def pan(x, z):
        nonlocal left, top
        dx, dz = x - left, z - top
        left, top = x, z
        return ((scroll(79 if dx > 0 else 80, abs(dx)) if dx else []) +
                (scroll(81 if dz > 0 else 82, abs(dz)) if dz else []))

    # Trigger 1 is (113, 81) radius 10. One order to that cell. The ship
    # leaves Wait only when he enters it. The click is (240, 224) once the
    # view origin is at (x - 15, z - 16), the offset this desktop uses.
    move = key(109, 16) + click(240, 224)
    steps[25] = click(240, 60) + pan(113 - 15, 81 - 16) + move

    # He is inside the trigger well before these frames. Select the ship,
    # press Load, and click Joreth. Then clear the headland and sail into
    # the north rectangle, which ends the battle.
    steps[2005] = pan(103, 73)
    steps[2010] = click(291, 378)
    # Load on its own frame. The cursor changes on the next frame, so the
    # click has to follow. Joreth's body is above his ground cell (112.6, 81)
    # once the view origin is (103, 73): ground pixel (154, 96), body near (146, 74).
    steps[2012] = key(108, 15)
    steps[2014] = click(146, 74)
    steps[2505] = pan(129, 87) + move
    steps[3205] = pan(135, 24) + move
    steps[4505] = [dict(kind="pointer_move", x=246, y=231)]
    # The result panel is up by the time the book used to reopen. Proceed
    # returns to the book on chapter 4. Victory Proceed is 534,407 39x51.
    steps[4600] = click(553, 432)
    return [dict(frame=frame, events=events) for frame, events in steps.items()]


def formation_steps():
    """Send one drake north, then bring both into formation to attack the tower."""
    ctrl = key(1073742048, 224)
    shift = key(1073742049, 225)
    alt = key(1073742050, 226)
    one, two, empty = key(49, 30), key(50, 31), key(48, 39)
    store = [ctrl[0]] + one + [ctrl[1]]
    add = [ctrl[0], shift[0]] + one + [shift[1], ctrl[1]]
    form = [alt[0]] + two + [alt[1]]
    group = [ctrl[0]] + two + [ctrl[1]]

    # Save the southern drake, move the other away and add the saved one
    # to the selection. The drakes are well outside their attack spacing.
    events = darien_steps() + [key(13, 40), click(256, 211), store, empty, click(160, 98)]
    events += [key(109, 16) + scroll(82, 75) + click(245, 128)] + [None] * 390
    events += [add, form, scroll(80, 61) + scroll(81, 40), key(97, 4) + click(240, 215)]

    # Release the formation while they are closing, then restore it.
    # Both drakes should still belong to group two after one breaks off.
    events += [None] * 10 + [group] + [None] * 15 + [form] + [None] * 100 + [empty, two]
    return [dict(frame=i, events=step) for i, step in enumerate(events, 1) if step]


def outpost_steps():
    """Train a Dark Mason, cross the ford and raise a second Cabal in Black Peace."""
    steps = dict(enumerate(darien_steps() + [key(13, 40)], 1))
    move = key(109, 16)
    centre = move + click(240, 208)
    left, right, down, up = 80, 79, 81, 82
    ctrl = key(1073742048, 224)
    select_all = [ctrl[0]] + key(97, 4) + [ctrl[1]]
    for tick, events in (
        (1, click(368, 160)), (10, click(288, 403)),
        # Two Aramon swordsmen reach the south bank near tick 5900 and would
        # kill the Mason at the unfinished Cabal. Send the starting army ahead
        # to stand east of the site, at cell (86, 97), then return the view.
        # That order also moves the Cabal's rally point, so give the Cabal a
        # rally point of its own at cell (96.75, 35.75) for the Mason.
        (20, select_all + scroll(left, 18) + scroll(down, 66) + move + click(420, 224) +
         scroll(up, 66) + scroll(right, 18)),
        (24, click(368, 160)), (26, move + click(300, 300)),
        (870, scroll(down, 10)),
        # The finished Mason waits at the rally point. Click his body there.
        (950, click(300, 140)),
        # Head west, then follow the shallow strip across the river.
        (1200, scroll(left, 11) + scroll(up, 4) + centre),
        (1500, scroll(left, 7) + scroll(down, 3) + centre),
        (1760, scroll(down, 15) + centre), (2040, scroll(down, 23) + centre),
        (2400, scroll(down, 19) + centre),
        # Walk east to clear the footprint, then build and use the new Cabal.
        (2680, move + click(400, 210)), (3000, click(160, 403)), (3030, click(272, 240)),
        # A patrolling knight finds the site near tick 3800 and attacks it, so
        # the Cabal is finished later, near tick 5450, and is already damaged.
        # A click on it with the Mason selected would be a repair order:
        # deselect him first, then select the Cabal and give it its orders.
        (5500, secondary(16, 16)), (5510, click(272, 240)), (5520, move + click(411, 374)),
        (5530, click(160, 403)), (5535, click(160, 403)),
        (6400, [dict(kind="pointer_move", x=230, y=155)]),
    ):
        steps[tick + 5] = events
    return [dict(frame=frame, events=events) for frame, events in steps.items()]


def play(program, chapter, steps, book="book of darien.tdf"):
    """Open a returning player's chapter and drive the battle to the last input."""
    with tempfile.TemporaryDirectory() as home:
        inputs = Path(home) / "orders.json"
        inputs.write_text(json.dumps(dict(steps=steps)), encoding="utf-8")
        result = subprocess.run(
            [program, "--chapter", book, str(chapter), inputs, "live", "-",
             "--skip-intro", "--mute"],
            env=dict(os.environ, HOME=home, CFFIXED_USER_HOME=home, SDL_VIDEO_DRIVER="dummy",
                     SDL_AUDIO_DRIVER="dummy"),
            stdout=subprocess.PIPE,
        )
    report = result.stdout.decode("cp1252", "replace").replace("\r\n", "\n")
    if result.returncode:
        print(report)
        sys.exit(result.returncode)

    return report


def crossing(program):
    """Start with chapter three available and require the crossing to unlock four."""
    report = play(program, 3, crossing_steps())
    ship = re.search(r"^LIVE slot (\d+) VERTRANS .* seat 0\b", report, re.MULTILINE)
    hero = re.search(r"^LIVE slot (\d+) NPCJOR2 .* seat 0\b", report, re.MULTILINE)
    if not ship or not hero or not re.search(
            rf"^ORDER slot {ship[1]} Ground_Pickup .* target slot {hero[1]}$", report, re.MULTILINE):
        sys.exit(f"The ship did not receive the order to load Joreth\n{report}")
    if (f"MOVE slot {ship[1]} final XYZ" not in report or "Victory at tick " not in report or
            "Book of Darien, chapter 4: The Wedge" not in report or
            "Playable through chapter 4." not in report):
        sys.exit(f"The crossing did not unlock The Wedge\n{report}")


def formation(program):
    """Check that the two attackers remain in the same control group."""
    report = play(program, 4, formation_steps())
    # The drakes do not see the tower yet, so the order names the ground it stands on.
    tower = re.search(r"^LIVE slot \d+ VERAT #\d+ XYZ (\d+),\d+,(\d+) .* seat 1\b", report, re.MULTILINE)
    if not tower:
        sys.exit(f"Missing Verunan tower in The Wedge\n{report}")
    attacks = [slot for slot, x, z in re.findall(
        r"^ORDER slot (\d+) AirToGroundHover target XYZ (\d+),\d+,(\d+)$", report, re.MULTILINE)
        if max(abs(int(x) - int(tower[1])), abs(int(z) - int(tower[2]))) < 1 << 20]
    selections = report.split("Selected local units: ")
    recalled = re.findall(r"^Selected slot (\d+)$", selections[-1], re.MULTILINE)
    if (len(set(attacks)) != 2 or "Tick 500:" not in report or len(selections) < 3 or
            not selections[-2].startswith("0.") or sorted(recalled) != sorted(attacks)):
        sys.exit(f"Expected to recall both drakes after the formation broke off\n{report}")


def outpost(program):
    """Require both Executioners to come from the Mason's new Cabal across the river."""
    report = play(program, 5, outpost_steps())
    home = re.search(r"^LIVE slot (\d+) TARCASTL .* seat 0\b", report, re.MULTILINE)
    if not home:
        sys.exit(f"Missing starting Cabal in Black Peace\n{report}")
    mason = re.search(rf"^Construction slot (\d+) TARTB .* by slot {home[1]} ", report, re.MULTILINE)
    if not mason or f"Selected slot {mason[1]}\n" not in report:
        sys.exit(f"The starting Cabal did not train the Dark Mason, or he was not selected\n{report}")
    # The open site on the south bank is at cell (77, 98).
    site = re.search(r"^Construction slot (\d+) TARCASTL XYZ 80740352,5242880,102760448 "
                     rf"by slot {mason[1]} ", report, re.MULTILINE)
    if not site or site[1] == home[1] or f"ORDER slot {site[1]} QMove " not in report:
        sys.exit(f"The new Cabal did not accept a rally point\n{report}")
    troops = re.findall(rf"^Construction slot (\d+) TARTROOP .* by slot {site[1]} ", report,
                        re.MULTILINE)
    if len(set(troops)) != 2:
        sys.exit(f"Expected two Executioners from the new Cabal\n{report}")


def scenery(program):
    """Attack the scenery at (73, 201) with the starting army in Black Peace."""
    ctrl = key(1073742048, 224)
    select_all = [ctrl[0]] + key(97, 4) + [ctrl[1]]
    events = darien_steps() + [key(13, 40), select_all, scroll(80, 20) + scroll(81, 171),
                               key(97, 4) + click(240, 208)]
    # The ground order resolves the feature footprint on a later simulation tick.
    events += [None] * 100 + [[dict(kind="pointer_move", x=250, y=215)]]
    steps = [dict(frame=i, events=step) for i, step in enumerate(events, 1) if step]
    report = play(program, 5, steps)
    army = re.findall(r"^LIVE slot (\d+) (?:TARZOM|TARBLACK) .* seat 0$", report, re.MULTILINE)
    orders = re.findall(r"^ORDER slot (\d+) Suppress target XYZ 76546048,5242880,210763776$",
                        report, re.MULTILINE)
    if not army or sorted(orders) != sorted(army) or "Tick 100:" not in report:
        sys.exit(f"Expected the starting army to attack the scenery in Black Peace\n{report}")


def order(tick, slot, x=None, z=None, **kind):
    """One timed order: a move to a cell, or a build, attack, unload, activate or cloak order."""
    move = dict(tick=tick, slot=slot, **kind)
    if x is not None:
        move.update(x=x, z=z)
    return move


def win(program, book, chapter, ticks, moves):
    """Play a chapter for a number of ticks with timed orders and return its report.

    A move is (tick, slot, x, z) or an order() record. The orders go through the
    same order routines a click on the ground or a unit's command button uses.
    """
    door, player, ok, start = darien_steps()
    if book != "book of darien.tdf":
        player = player + click(368, 236)
    steps = [door, player, ok, start]
    script = dict(steps=[dict(frame=i, events=step) for i, step in enumerate(steps, 1)],
                  moves=[m if isinstance(m, dict) else order(*m) for m in moves])
    with tempfile.TemporaryDirectory() as home:
        inputs = Path(home) / "orders.json"
        inputs.write_text(json.dumps(script), encoding="utf-8")
        result = subprocess.run(
            [program, "--chapter", book, str(chapter), inputs, str(ticks), "-",
             "--skip-intro", "--mute"],
            env=dict(os.environ, HOME=home, CFFIXED_USER_HOME=home, SDL_VIDEO_DRIVER="dummy",
                     SDL_AUDIO_DRIVER="dummy"),
            stdout=subprocess.PIPE,
        )
    report = result.stdout.decode("cp1252", "replace").replace("\r\n", "\n")
    if result.returncode:
        print(report)
        sys.exit(result.returncode)
    return report


def escape(program):
    """Collapse: Thirsha alone walks east past the line the mission names and wins."""
    # Thirsha (ZONHURT) starts at cell (160, 177). The mission is won when she
    # passes x 384, and lost if she dies; the hordes come from behind.
    opening = win(program, "book of darien.tdf", 41, 1, [])
    thirsha = re.search(r"^LIVE slot (\d+) ZONHURT .* seat 0\b", opening, re.MULTILINE)
    if not thirsha:
        sys.exit(f"Thirsha is not a local unit in Collapse\n{opening}")
    report = win(program, "book of darien.tdf", 41, 6000,
                        [(30, int(thirsha[1]), 392, 177)])
    if ("Victory at tick " not in report or "Book of Darien, chapter 42: Escape" not in report or
            "Playable through chapter 42." not in report):
        sys.exit(f"Thirsha's escape did not win Collapse and open Escape\n{report}")


def ambush(program):
    """The Ether's Fury: the new cannons stop every Tarosian in the pass with no orders."""
    report = win(program, "book of darien.tdf", 12, 16000, [])
    if ("Victory at tick " not in report or "Book of Darien, chapter 13: Madness and Disease" not in report or
            "Playable through chapter 13." not in report):
        sys.exit(f"The cannons did not hold the pass in The Ether's Fury\n{report}")


def drag(left, top, right, bottom):
    """Draw a selection box with the primary button."""
    path = [dict(kind="pointer_move", x=left + (right - left) * i // 6, y=top + (bottom - top) * i // 6)
            for i in range(1, 7)]
    return ([dict(kind="pointer_move", x=left, y=top), dict(kind="button_down")] + path +
            [dict(kind="button_up")])


def fleet_steps():
    """Box the fleet with its troops aboard, land them, then take one back aboard."""
    door, player, ok, start = darien_steps()
    steps = {1: door, 2: player + click(368, 236), 3: ok, 4: start, 5: key(13, 40)}
    # The opening view shows the head of the fleet, troops aboard.
    steps[40] = drag(20, 20, 500, 420)
    # The beach of the island to the west is cell (236, 22): bring it to the
    # middle of the view, press Unload and click it.
    steps[50] = scroll(80, 69) + scroll(81, 6) + key(117, 24)
    steps[52] = click(240, 224)
    # The troops are ashore by then. Box the beach, then bring the ships at
    # its foot into view, box one of them and load a knight that landed.
    steps[2400] = drag(10, 10, 500, 300)
    steps[2405] = scroll(81, 5)
    steps[2410] = drag(90, 320, 225, 420)
    steps[2412] = key(108, 15)
    steps[2413] = [dict(kind="pointer_move", x=155, y=45)]
    steps[2416] = click(155, 45)
    # Some stand higher up the beach than the ships' view shows.
    steps[3598] = scroll(82, 5)
    steps[3600] = drag(10, 10, 500, 360)
    steps[3620] = [dict(kind="pointer_move", x=600, y=10)]
    return [dict(frame=frame, events=events) for frame, events in steps.items()]


def fleet(program):
    """Dark Hulls: troops aboard the Verunan fleet cannot be boxed, land on the beach and reboard."""
    report = play(program, 2, fleet_steps(), "the iron plague.tdf")
    local = dict(re.findall(r"^LIVE slot (\d+) (\S+) .* seat 0\b", report, re.MULTILINE))
    aboard = set(re.findall(r"^LIVE slot (\d+) \S+ .* seat 0 orders BeCarried$", report, re.MULTILINE))
    picks = [set(re.findall(r"^Selected slot (\d+)$", part.split("\n\n")[0], re.MULTILINE))
             for part in report.split("Selected local units: ")[1:]]
    if len(aboard) < 10 or len(picks) != 4:
        sys.exit(f"Expected the fleet's troops aboard and four selections\n{report}")
    ships, ashore, carrier, last = picks
    if not ships or ships & aboard or not any(local.get(slot) == "VERMAN" for slot in ships):
        sys.exit(f"The box over the fleet chose troops aboard, or no transport\n{report}")
    for slot in ships:
        if local[slot] == "VERMAN" and not re.search(rf"^ORDER slot {slot} Ground_Unload ", report,
                                                     re.MULTILINE):
            sys.exit(f"Transport {slot} was not told to unload\n{report}")
    if len(ashore) < 5 or not ashore <= aboard:
        sys.exit(f"Expected the troops that were aboard to stand on the beach\n{report}")
    pickup = re.search(r"^ORDER slot (\d+) Ground_Pickup .* target slot (\d+)$", report, re.MULTILINE)
    if (len(carrier) != 1 or not pickup or {pickup[1]} != carrier or local[pickup[1]] != "VERMAN" or
            pickup[2] not in ashore):
        sys.exit(f"Expected one transport to take a landed knight back aboard\n{report}")
    if pickup[2] in last or not (ashore - {pickup[2]}) <= last:
        sys.exit(f"Expected only the knight taken aboard to leave the beach\n{report}")
    if "Playable through chapter 2." not in report:
        sys.exit(f"Dark Hulls did not play to its last input\n{report}")


def local_slots(report, unit, seat=0):
    """Slots of a unit type at the start of a chapter, in slot order."""
    return [int(slot) for slot in re.findall(rf"^LIVE slot (\d+) {unit} .* seat {seat}\b", report, re.MULTILINE)]


def final_cell(report, slot):
    """Cell (x, z) of a unit at the end of a run, or None when it is gone."""
    found = re.search(rf"^FINAL slot {slot} \S+ #\d+ XYZ (-?\d+),-?\d+,(-?\d+) ", report, re.MULTILINE)
    return (int(found[1]) >> 20, int(found[2]) >> 20) if found else None


def won(report, page, title):
    """Whether the report shows a victory that opened the next page."""
    return ("Victory at tick " in report and f"{title}" in report and
            f"Playable through chapter {page}." in report)


def death_squads(program):
    """Death Squads: two demons hunt down each of the eight guards patrolling the walls."""
    opening = win(program, "book of darien.tdf", 30, 1, [])
    demons = local_slots(opening, "TARDEMON")
    guards = local_slots(opening, "ARASWORD", 1) + local_slots(opening, "ARABOW", 1) + \
        local_slots(opening, "ARAARCH", 1)
    # The guards in the order the demons meet them on their patrols.
    hunt = [298, 362, 386, 231, 333, 279, 263, 282, 263, 282, 279]
    if len(demons) != 2 or sorted(guards) != sorted(set(hunt)):
        sys.exit(f"Death Squads does not start with two demons and eight guards\n{opening}")
    ticks = [30, 600] + [1500 + 600 * i for i in range(len(hunt) - 2)]
    moves = [order(t, demon, target=guard) for t, guard in zip(ticks, hunt) for demon in demons]
    report = win(program, "book of darien.tdf", 30, 12000, moves)
    if not won(report, 31, "Book of Darien, chapter 30: Death Squads"):
        sys.exit(f"The demons did not clear the guards in Death Squads\n{report}")


def jungle_towers(program):
    """Jungle Screams: land on the beach and have the Priestesses raise four guard towers there."""
    opening = win(program, "book of darien.tdf", 6, 1, [])
    ship, = local_slots(opening, "VERTRANS")
    flagship, = local_slots(opening, "VERFLAG")
    scouts = local_slots(opening, "VERSCOUT")
    priestesses = local_slots(opening, "VERLIEGE")
    army = local_slots(opening, "VERSWORD") + local_slots(opening, "VERARCH")
    if len(scouts) != 2 or len(priestesses) != 2 or len(army) != 20:
        sys.exit(f"Jungle Screams does not start with its landing force\n{opening}")
    # The fleet sails down the river and round the bend into the inlet by the beach.
    moves = [(30, ship, 248, 185), (30, flagship, 240, 195), (30, scouts[0], 245, 200),
             (30, scouts[1], 245, 180)]
    # All three ships unload on the beach. The mission counts guard towers
    # in the rectangle (147, 119)-(269, 210).
    moves += [order(3200, ship, 232, 178, unload=True), order(3200, scouts[0], 226, 176, unload=True),
              order(3200, scouts[1], 228, 170, unload=True)]
    moves += [(3400, soldier, 205, 145) for soldier in army]
    towers = [(4300, 200, 160), (4300, 194, 170), (7000, 207, 168), (7000, 188, 160)]
    moves += [order(t, priestesses[i % 2], x, z, build="VERAT") for i, (t, x, z) in enumerate(towers)]
    report = win(program, "book of darien.tdf", 6, 14000, sorted(moves, key=lambda m: m["tick"]
                                                                  if isinstance(m, dict) else m[0]))
    if not won(report, 7, "Book of Darien, chapter 6: Jungle Screams") or \
            len(re.findall(r"^FINAL slot \d+ VERAT .* seat 0\b", report, re.MULTILINE)) < 4:
        sys.exit(f"Four guard towers on the beach did not win Jungle Screams\n{report}")


def roiling_oceans(program):
    """Roiling Oceans: floating towers around the flagship hold out for the thirty minutes."""
    opening = win(program, "book of darien.tdf", 15, 1, [])
    flagship, = local_slots(opening, "VERFLAG")
    towers = [(190, 325), (190, 337), (182, 318), (197, 345), (180, 332), (198, 312), (175, 342)]
    moves = [order(30 + 2500 * i, flagship, x, z, build="VERFLTWR") for i, (x, z) in enumerate(towers)]
    moves.append((17500, flagship, 186, 327))
    report = win(program, "book of darien.tdf", 15, 56000, moves)
    if not won(report, 16, "Book of Darien, chapter 15: Roiling Oceans") or \
            "Victory at tick 54000." not in report:
        sys.exit(f"The towers did not hold Roiling Oceans for thirty minutes\n{report}")


def alliance(program):
    """Alliance: Heligrin walks round the spider towers to Thirsha in the jungle."""
    opening = win(program, "the iron plague.tdf", 15, 1, [])
    heligrin, = local_slots(opening, "TARHEL")
    # Started any sooner, the second leg meets the defenders and Heligrin dies.
    route = [(30, 130, 200), (1100, 125, 105), (2100, 55, 100), (2900, 30, 60), (3450, 26, 45)]
    report = win(program, "the iron plague.tdf", 15, 8000, [(t, heligrin, x, z) for t, x, z in route])
    if not won(report, 16, "The Iron Plague, chapter 15: Alliance"):
        sys.exit(f"Heligrin did not reach Thirsha in Alliance\n{report}")


def unseen_hands(program):
    """Unseen Hands: Heket strikes the Head Alchemist from dagger range and slips out to the east."""
    opening = win(program, "book of darien.tdf", 9, 1, [])
    heket, = local_slots(opening, "NPCHEKET")
    alchemist, = local_slots(opening, "NPCALCH", 1)
    # The alchemist rests at (29, 66) from tick 4800, between two watch towers
    # (range 500). The dagger reaches 500 too: from (30, 96) he is in reach and
    # both towers are not. The way out at (100, 95) passes no tower.
    moves = [order(3700, heket, cloak=True), (3710, heket, 30, 96), order(4900, heket, target=alchemist),
             order(5500, heket, cloak=True), (5510, heket, 100, 95), (6500, heket, 144, 44)]
    report = win(program, "book of darien.tdf", 9, 9000, moves)
    if not won(report, 10, "Book of Darien, chapter 9: Unseen Hands") or \
            final_cell(report, alchemist) is not None:
        sys.exit(f"Heket did not kill the Head Alchemist and escape in Unseen Hands\n{report}")


def city_gate(program):
    """Precious Cargo: the city gate stays shut to the wagon until the player opens it."""
    opening = win(program, "book of darien.tdf", 43, 1, [])
    wagon, = local_slots(opening, "NPCWAGON")
    gates = local_slots(opening, "TARNGATE")
    if len(gates) != 2:
        sys.exit(f"Precious Cargo does not start with the two city gates\n{opening}")
    # The gates stand in the south wall, on the cells from z 120 to 123.
    shut = win(program, "book of darien.tdf", 43, 3000, [(600, wagon, 110, 140)])
    opened = win(program, "book of darien.tdf", 43, 3000,
                 [order(30, gate, activate=True) for gate in gates] + [(600, wagon, 110, 140)])
    stopped, passed = final_cell(shut, wagon), final_cell(opened, wagon)
    if not stopped or stopped[1] >= 120 or not passed or passed[1] < 126:
        sys.exit(f"The wagon should stop at the shut gate and pass the opened one: {stopped} {passed}\n"
                 f"{opened}")


def special(program):
    """Collapse: Ctrl+F3 readies Thirsha's special weapon, and an attack order uses it."""
    ctrl_down, ctrl_up = key(1073742048, 224)
    select_all = [ctrl_down] + key(97, 4) + [ctrl_up]
    special_weapon = [ctrl_down] + key(1073741884, 60) + [ctrl_up]
    door, player, ok, start = darien_steps()
    # Attack the ground at cell (221, 247), the nearest enemy, through the radar.
    events = [door, player, ok, start, key(13, 40)] + [None] * 25 + [select_all, None, None,
              special_weapon, None, None, key(97, 4) + click(582, 91)] + [None] * 60
    events.append([dict(kind="pointer_move", x=600, y=10)])
    report = play(program, 41, [dict(frame=i, events=step) for i, step in enumerate(events, 1) if step])
    thirsha = re.search(r"^LIVE slot (\d+) ZONHURT .* seat 0\b", report, re.MULTILINE)
    if not thirsha:
        sys.exit(f"Thirsha is not a local unit in Collapse\n{report}")
    # Her third weapon is the special one; the report counts weapons from zero.
    if (f"Selected spell 2 for slot {thirsha[1]}.\n" not in report or
            "UnitCommand SpecialWeapon" not in report or
            not re.search(rf"^ORDER slot {thirsha[1]} Suppress target XYZ ", report, re.MULTILINE)):
        sys.exit(f"Thirsha did not take an attack order with her special weapon ready\n{report}")


def iron_steps(shift):
    """Open the Iron Plague's last page and press Play, with Shift held or not."""
    door, player, ok, start = darien_steps()
    shift_down, shift_up = key(1073742049, 225)
    play = [shift_down] + start + [shift_up] if shift else start
    steps = [door, player + click(368, 236), ok, play, key(13, 40)] + [None] * 30
    return [dict(frame=i, events=step) for i, step in enumerate(steps, 1) if step]


def alternate(program):
    """Shift held on Play at the Iron Plague's last chapter starts the other ending."""
    plain = play(program, 25, iron_steps(False), "the iron plague.tdf")
    for fact in ("Campaign file: camps/the iron plague.tdf", "Campaign mission: missions/takx25_dh.ota",
                 "Terrain: takx25_dh.ota,", "Campaign seat 0 ARAMON "):
        if fact not in plain:
            sys.exit(f"Play without Shift did not start Perilous Balance: {fact}\n{plain}")
    other = play(program, 25, iron_steps(True), "the iron plague.tdf")
    for fact in ("Campaign file: camps/IPalt.tdf", "Campaign mission: missions/takx26_dh.ota",
                 "Terrain: takx26_dh.ota,", "Campaign seat 0 CREON "):
        if fact not in other:
            sys.exit(f"Play with Shift did not start the other ending: {fact}\n{other}")
    if "takx25_dh.ota," in other.split("OA screen bod")[-1]:
        sys.exit(f"Play with Shift still loaded Perilous Balance\n{other}")


if __name__ == "__main__":
    scenarios = {"crossing": crossing, "formation": formation, "outpost": outpost, "scenery": scenery,
                 "alternate": alternate, "escape": escape,
                 "ambush": ambush, "fleet": fleet, "special": special, "death-squads": death_squads,
                 "jungle-towers": jungle_towers, "roiling-oceans": roiling_oceans, "alliance": alliance,
                 "city-gate": city_gate, "unseen-hands": unseen_hands}
    scenarios[sys.argv[2]](sys.argv[1])
