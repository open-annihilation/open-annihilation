#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Two Kingdoms engines on one machine play a network battle and use Diplomacy.

The host and the guest meet through the connection screen and the battle
room, as two players would, at addresses of their own where the system allows
it, so another game on the machine cannot enter the room. At tick 100 of the
match the host presses D, the installed DiplomacyMenu key. The dialog lists
the guest, Join, on the first row: Chat ticked (he is a named player),
ShareUnits clear, and the mana and sight boxes greyed, since the two players
are not allied. The host clears Chat, finds the greyed sight box unchanged
when pressed, and presses Ok. Ok applies each row as the game does: for the
remote guest it sends the directed team record with the sight box's value
(withheld), and the guest's engine applies it. The host opens the dialog once
more and Escape closes it by its Cancel. A second battle allies the players. The host
shares mana automatically and gives mana through chat. Both players record
the battle and play it back.
"""

import re
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import check_native_lan_match
import kingdoms_lan
from battle_steps import click, key, typed

TICKS = "300"
MANA_TICKS = 3000


def play(command, folder, plan, ticks, arguments=lambda _folder: [], room=None):
    """Plays the host's steps against a guest and returns both games' output and log paths.

    room holds what both press in the battle room before the last button.
    """
    return kingdoms_lan.play(
        command, folder,
        lambda home, _name: ["--user-folder", str(home / "user"), "--seed", "7", "--match-ticks", str(ticks),
                             *arguments(home)],
        battle=([dict(tick=tick, events=events) for tick, events in plan], None), room=(room, room),
        past_end=room is not None)


def mana(command, folder):
    """Ally the seats, enable sharing in Diplomacy and give mana through the chat line."""
    ticks = MANA_TICKS
    steps = [(5, key(100, 7)), (10, click(315, 138)), (15, click(437, 350)),
             (100, key(13, 40)), (101, typed("+GiveMana 1 50")), (102, key(13, 40))]
    # The two allies win together. The clock runs on through the final gift.
    texts, logs = play(command, folder, steps, ticks, lambda home: ["--net-record", str(home / "match.tkd")],
                       room=[click(347, 71)])
    host, guest = texts
    if "Diplomacy AutoShareMana" not in host or "Console command GiveMana 1 50" not in host:
        kingdoms_lan.fail("the host did not use both ways of sharing mana", logs)
    if not all(f"Ticks run: {ticks} of {ticks}." in text for text in texts):
        kingdoms_lan.fail("sharing ended the battle early", logs)
    # The guest starts full. It sends the unspent gift back with one fewer hop.
    sent = re.compile(r"^Kingdoms sent frame [0-9a-f]{8}(28[0-9a-f]{10}) sealed ", re.M)
    gifts, replies = sent.findall(host), sent.findall(guest)
    if gifts.count("280300004842") != 1 or "280200004842" not in replies:
        kingdoms_lan.fail("the 50 mana gift or its return was missing", logs)
    # A full pool of 5,000 yields 25 every 30 ticks. The closing frame can
    # leave before the final reply arrives.
    if gifts.count("28030000c841") != ticks // 30 or "28020000c841" not in replies:
        kingdoms_lan.fail("the host did not share its surplus with the guest", logs)
    digest = check_native_lan_match.check_recordings(command, folder, texts, logs, ticks)
    print(f"kingdoms diplomacy: mana shared, gift returned, both games and recordings agree on {digest}")


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: check_native_diplomacy.py GAME")
    command = [sys.argv[1], "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check"]
    plan = [[100, key(100, 7)], [105, click(205, 138)], [107, click(422, 138)],
            [110, click(437, 350)], [115, key(100, 7)], [118, key(27, 41)]]
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-diplomacy-") as scratch:
        (host, join), _logs = play(command, Path(scratch) / "match", plan, TICKS)
        mana(command, Path(scratch) / "allies")
    ran = f"Ticks run: {TICKS} of {TICKS}."
    for fact in (
        "Diplomacy opened at tick 99. Diplomacy at 13,44: Cancel@76,350 Ok@437,350 [0 Join "
        "ShareUnits@368,138=3 ShareMapAndLOS@422,138=0 Chat@205,138=4 AutoShareMana@315,138=0]",
        "Diplomacy Chat at tick 104. Diplomacy at 13,44: Cancel@76,350 Ok@437,350 [0 Join "
        "ShareUnits@368,138=3 ShareMapAndLOS@422,138=0 Chat@205,138=3 AutoShareMana@315,138=0]",
        "Diplomacy ShareMapAndLOS at tick 106. Diplomacy at 13,44: Cancel@76,350 Ok@437,350 [0 "
        "Join ShareUnits@368,138=3 ShareMapAndLOS@422,138=0 Chat@205,138=3",
        "Diplomacy Ok at tick 109.", "Sight withheld from seat 1 at tick 109.",
        "Diplomacy closed at tick 109.", "Diplomacy opened at tick 114.",
        "Diplomacy Cancel at tick 117.", "Diplomacy closed at tick 117.", ran,
    ):
        if fact not in host:
            sys.exit(f"the host's log has no {fact!r}\n--- host ---\n{host}\n--- join ---\n{join}")
    if ran not in join or "Diplomacy" in join or "Sight from seat 1 withheld at tick " not in join:
        sys.exit(f"the guest did not receive the sight record\n--- join ---\n{join}")
    print("kingdoms diplomacy: opened, Chat cleared, sight greyed, Ok sent the sight record, Escape cancelled")


if __name__ == "__main__":
    main()
