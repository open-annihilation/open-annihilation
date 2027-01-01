#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Point at the king's build pictures with Build cards off and on.

The card stands over the row of pictures, inside the battlefield and clear of the picture under
the pointer. Off draws nothing, and every sample outside the card is the same with it and without.
"""

from concurrent.futures import ThreadPoolExecutor
import os
import re
import sys

from battle_steps import check, click, key

PAUSE = key(1073741896, 72)
CARD = re.compile(r"^Build card at (-?\d+),(-?\d+) size (\d+)x(\d+): (.*)$", re.M)
SETTING = "open-annihilation.build-cards"
# Pictures of the row by their middle, and what each card says the unit does: a wall, which has
# no such line, the lodestone, the watch tower, the barracks and the last.
PICTURES = {32: None, 160: "Produces mana", 224: "Weapons: Arrow",
            352: "Builds units. Produces mana", 416: "Weapons: Magical Sword, Earthquake"}
ROW, ROW_TOP = 405, 380
# The battlefield left of the order panel.
FIELD = (512, 432)


def battle(command, name, way, pointer, **more):
    """The king's row with the pointer at a place: the card's report and the picture."""
    steps = [None, click(121, 298), click(564, 137), click(563, 432), None, click(256, 185), None,
             PAUSE, [{"kind": "pointer_move", "x": pointer[0], "y": pointer[1]}], None, None]
    preferences = {SETTING: way} if way else {}
    preferences.update(more.pop("preferences", {}))
    pictures = []
    report = check(command, name, steps, None, "Selected local units: 1.", snapshot=True,
                   pictures=pictures, preferences=preferences, timeout=180, **more)
    found = CARD.search(report)
    return found, pictures[0].split(b"\n", 3)[3]


def outside(body, box):
    """A 640x480 picture's samples with a rectangle taken out."""
    x, y, width, height = box
    rows = []
    for at in range(480):
        row = body[at * 640 * 3:(at + 1) * 640 * 3]
        rows.append(row[:x * 3] + row[(x + width) * 3:] if y <= at < y + height else row)
    return b"".join(rows)


def over_a_picture(command, x):
    """One picture of the row with the card off and on."""
    found, plain = battle(command, f"no card at {x}", None, (x, ROW))
    if found:
        sys.exit(f"Build cards is not off by default: {found[0]}")
    found, body = battle(command, f"card at {x}", "1", (x, ROW))
    if not found:
        sys.exit(f"no card at {x}")
    left, top, width, height = (int(word) for word in found.groups()[:4])
    if left < 0 or top < 0 or left + width > FIELD[0] or top + height > ROW_TOP:
        sys.exit(f"the card leaves the battlefield or covers the row: {found[0]}")
    told = re.findall(r"\[([^\]]*)\]", found[5])
    does = " ".join(told[1:told.index("Mana")]) or None
    if does != PICTURES[x] or "Build time" not in told:
        sys.exit(f"the card at {x} says {found[5]}, not {PICTURES[x]!r}")
    if outside(body, (left, top, width, height)) != outside(plain, (left, top, width, height)):
        sys.exit("the card changed the picture outside itself")
    if body == plain:
        sys.exit("the card is not in the picture")
    print(found[0])


def away(command):
    """The battlefield and the order panel have no card."""
    for pointer in (300, 100), (600, 300):
        found, _ = battle(command, f"no picture at {pointer}", "1", pointer)
        if found:
            sys.exit(f"a card was drawn with the pointer at {pointer}: {found[0]}")


def in_french(command):
    """The card's own words are in the player's language."""
    found, _ = battle(command, "a card in French", "1", (224, ROW),
                      preferences={"open-annihilation.language": "fr"})
    if not found or "construction]" not in found[5]:
        sys.exit(f"the French card says {found and found[5]}")


def main():
    # The battle names each card it draws.
    os.environ["OA_KINGDOMS_POINTER_CURSOR"] = "1"
    command = sys.argv[1:]
    jobs = [lambda x=x: over_a_picture(command, x) for x in PICTURES]
    jobs += [lambda: away(command), lambda: in_french(command)]
    with ThreadPoolExecutor(max_workers=4) as pool:
        for done in [pool.submit(job) for job in jobs]:
            done.result()


if __name__ == "__main__":
    main()
