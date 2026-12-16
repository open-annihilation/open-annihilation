#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive both installed books from the main menu, including the opening encounter in Darien."""

from pathlib import Path
import re
import sys
import tempfile

from battle_steps import DARIEN_FRAME, check, click, darien_steps, key


def main(command):
    """Use fresh profiles so that no test relies on another's progress."""
    door, player, ok, start = darien_steps()
    back = click(78, 432)
    read = click(425, 215)
    darien = [door, player, ok]
    iron = [door, player + click(368, 236), ok]
    report = check(
        command, "chooser", [door, player],
        "2ac83abaaa766380d18944d3129b2ecebf7d8bb250c1c8bfbb1492a85ee960e4",
        "OA screen playerdialogue", "Book of Darien: 48 chapters",
        "1. All Hell Broken Loose (takmission01_mt.ota)",
        "48. The Heavens Will Quake (takmission47_ph.ota)", "The Iron Plague: 25 chapters",
        "1. Blood and Gold (takx01_dh.ota)", "25. Perilous Balance (takx25_dh.ota)",
    )
    if len(re.findall(r"^\d+\. .*\(.*\.ota\)$", report, re.MULTILINE)) != 73 or "OA screen bod" in report:
        sys.exit("Incomplete book listing or unexpected acceptance")
    report = check(command, "empty name", [door, ok], "773f8b1105c00ac0a3c8956816c95da04fd609d5747c7d9d6f3ff39d0ff63db6", "OA screen playerdialogue")
    if "OA screen bod" in report:
        sys.exit("Accepted an empty player")
    check(command, "Darien", darien, "f2cd2485322f97d2e17cdd54034eeb0631f5a14ef97fd79c2e0b8ebdb06e054f", "Book of Darien, chapter 1: All Hell Broken Loose")
    check(command, "Iron", iron, "d10c4ff44d1c7e46625f39a71f78efd7f48cb1cc8b5170aa3f3718e2cb15e226", "The Iron Plague, chapter 1: Blood and Gold")
    # Reopen the chooser and change books twice without retyping the active name.
    change = click(143, 431)
    switch = darien + [change, key(1073741905, 81), ok]
    check(command, "switch to Iron", switch,
          "d10c4ff44d1c7e46625f39a71f78efd7f48cb1cc8b5170aa3f3718e2cb15e226",
          "All Hell Broken Loose\nOA screen bod\nOA screen playerdialogue\nThe Iron Plague, chapter 1")
    check(command, "switch back to Darien", switch + [change, key(1073741906, 82), ok],
          "f2cd2485322f97d2e17cdd54034eeb0631f5a14ef97fd79c2e0b8ebdb06e054f",
          "Blood and Gold\nOA screen bod\nOA screen playerdialogue\nBook of Darien, chapter 1")
    check(command, "keyboard briefing", darien + [[read[0]], key(98, 5)],
          "2747b73c766e527f3159b311c71dabd80b232db251f4feb12fdfd759903e03f0",
          "Protect Emen at all costs.")
    check(command, "cancel", darien + [click(143, 431), click(368, 236), click(140, 372)],
          "28be798bb68c7586abd9aac12782f6785199dc9c7636aaa9e4522728102ac11d", "OA screen bod\nOA screen playerdialogue\nBook of Darien, chapter 1")
    preview = darien + [key(1073741903, 79), start]
    report = check(command, "locked preview", preview, "288a17c2eaa9bd4fb22d37a7cdd71ad95dbc616a27e6ef87a6f8b3a6ed4c2937", "chapter 2: Victims, Not Victors")
    if "Campaign mission:" in report:
        sys.exit("Preview started a locked mission")
    for steps, title, digest, orders in (
        (darien, "Darien briefing", "2747b73c766e527f3159b311c71dabd80b232db251f4feb12fdfd759903e03f0", "Get Emen to the well on the East side of town."),
        (iron, "Iron briefing", "86dfd27a3a32b44862b00adbdf106fdccbcb8448f79a46d62f28a89dedd28092", "The Cult of Lokken ship cannot be destroyed."),
    ):
        report = check(command, title, steps + [read], digest, orders)
        if "Loading:" in report:
            sys.exit("Preview started the match")
    started = ("Loading: Walk, 200 units per seat", "Match phase: 3", "Ready for play.")
    darien_start = check(command, "Darien start", darien + [start, [read[0]]],
          "2747b73c766e527f3159b311c71dabd80b232db251f4feb12fdfd759903e03f0",
          "Mission objectives: 1 victory, 1 defeat.", "MoveUnitToRadius NPCEMEN at 130,76 radius 15",
          "Campaign file: camps/book of darien.tdf", "Movie not played: movies/takmission01_mt.bik",
          "missions/takmission01_mt.ota, 61 unit placements, 1 markers, 0 features",
          r"Movie not played: Movies\ARAMON.bik", "Terrain loaded: 148 sections, 36864 plots, 9216 sight words.",
          "StartPos1: 77,173 cells", "missions/takmission01_mt.tnt, 9216 graphic cells",
          "missions/takmission01_mt.cob, 1443 bytes, 3 entries, program bound",
          "Campaign seat 0 ARAMON colour 3 active 1", "Campaign seat 1 TAROS colour 1 active 1",
          "Campaign seat 9 ARAMON colour 8 active 0", "Mission started. Live units: 62.",
          "Map triggers: 2", "Trigger 0 at 130,76 radius 25", "Trigger 1 at 32,46 to 112,84",
          "NPCEMEN #8 XYZ 76546048,5242880,181403648 facing 32768 health 1840",
          "ARASWORD #4 XYZ 72351744,5242880,183500800 facing 55523 health 2500", *started)
    if len(re.findall(r"^LIVE slot [0-9]+ TARZOM ", darien_start, re.MULTILINE)) != 50:
        sys.exit("Darien's Taros placements differ")
    iron_start = check(command, "Iron start", iron + [start, [read[0]]],
          "86dfd27a3a32b44862b00adbdf106fdccbcb8448f79a46d62f28a89dedd28092",
          "Mission objectives: 1 victory, 1 defeat.", "KillAllOfType VERTRANS", "AllUnitsKilledOfType TARCSHIP",
          "Campaign file: camps/the iron plague.tdf", "Mission description: Destroy Verunan ships",
          "missions/takx01_dh.ota, 22 unit placements, 2 markers, 0 features",
          r"Movie not played: Movies\TAROS.bik", "Terrain loaded: 76 sections, 43200 plots, 10800 sight words.",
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
          *(f"Renderer ladder: {name}, 0 differing pixels."
            for name in ("software", "hardware-2d", "legacy-3d", "full-3d")))
    live = check(command, "play and abandon",
          darien + [start, key(13, 40), click(192, 216), click(260, 180), key(27, 41), back],
          "5b92702a280da947a00fcae47ef9a33d5b29e257aa005a59241581f7e4e8c35f",
          "Campaign battle at tick 1, visible units 12.", "OA screen mainmenu1")
    emen = re.search(r"^LIVE slot (\d+) NPCEMEN ", live, re.MULTILINE)
    if (not emen or f"Selected slot {emen[1]}\n" not in live or
            f"MOVE slot {emen[1]} Move_Ground target XYZ 81002496,5242880,179044352" not in live):
        sys.exit("The live campaign did not select and move Emen")
    ticks = check([*command, "--match-ticks", "306", "--seed", "7"], "return", darien + [start, key(27, 41), back], "5b92702a280da947a00fcae47ef9a33d5b29e257aa005a59241581f7e4e8c35f", "OA screen mainmenu1",
          "Requested match seed: 7", "Mission started. Live units: 62.", "Ticks run: 306 of 306.")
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

    # Sending Emen ahead without the escort gets him killed. Saving the
    # displayed frame must not change a tick, including the random streams.
    with tempfile.TemporaryDirectory() as folder:
        traces = []
        # Return the pointer to the same point as in the opening book check.
        for mode, digest in (("display", "f2cd2485322f97d2e17cdd54034eeb0631f5a14ef97fd79c2e0b8ebdb06e054f"),
                             ("no snapshot", None)):
            trace = Path(folder) / (mode + ".oat")
            loss = check([*command, "--match-ticks", "900", "--seed", "7", "--trace-digest", trace],
                         "unescorted " + mode, darien + [start, [ok[0]]], digest, "Defeat at tick ",
                         moves=[(1, 110, 81, 116)])
            if loss.count("Book of Darien, chapter 1: All Hell Broken Loose") != 2 or "Victory at tick" in loss:
                sys.exit("Defeat did not return to the opening chapter")
            traces.append(trace.read_bytes())
        if not traces[0] or traces[0] != traces[1]:
            sys.exit("Saving a picture changed the unescorted mission trace")


if __name__ == "__main__":
    main(sys.argv[1:])
