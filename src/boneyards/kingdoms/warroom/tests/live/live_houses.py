#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Two engine copies found, join and leave a Crusades house on a running service.

Skips when OA_BY_LIVE_SERVER, OA_BY_USER, OA_BY_PASSWORD, OA_BY_JOIN_USER or
OA_BY_JOIN_PASSWORD is unset. Both players press through the War Room's dialogues
as a person does. Both take Honor's side, for a house takes in its own side only.
The host founds a house with a free crest and invites the joiner, who is told of
it and joins with their own answer. The joiner leaves, and the host, who is its
last member, disbands it. Both must read at the end that they are in no house.

A house that an earlier run left behind is left first, and a run that fails
leaves its own. The joiner goes back to Terror's side at the end, which the live
turn of the Crusades needs.

No account name or password is written to this process's output, a log, a file or
a command line.
"""

import argparse
import os
from pathlib import Path
import re
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import check_native_house_members as members  # noqa: E402
import check_native_warroom_launch as launch  # noqa: E402
from battle_steps import secondary  # noqa: E402
from check_native_fark import ESCAPE, Failure  # noqa: E402
from live_battle import NEEDED, SKIP, choose_side, front, press, redact, write  # noqa: E402

QUESTION = "Leave the house {}?"
LED_BY = re.compile(r"War Room: house members \d+ \(leader (.+)\)\.$")
DISBANDS = "\n\nYou are its only member, so the house is disbanded."
PEOPLE = 6  # the rows of the war room's people that are looked at, and the line over them


def offers(player, place, row, line):
    """Opens the menu of a row; whether it has a line. A menu without it is closed."""
    x, y = place
    player.client.ask("input", events=secondary(x, y + members.ROW_HEIGHT * row))
    time.sleep(0.3)
    if line in player.lines():
        return True
    if player.screen()["screen"].startswith("rc"):
        player.key(ESCAPE)
    return False


def in_no_house(player):
    """Asks for the player's house from the war room; whether there is none."""
    player.house()
    shown = player.until("answer about the house", lambda shown: shown["screen"] in (
        members.OUTSIDE, "byhouseconsole_honor", "byhouseconsole_terror"), members.WAIT)
    if shown["screen"] != members.OUTSIDE:
        return False
    press(player, "Cancel")
    player.reach(members.WAR_ROOM)
    return True


def leave(player):
    """Leaves the house whose console is open: a leader by their row, a member by the button."""
    deadline = time.monotonic() + members.WAIT
    while not (leaders := [found[1] for line in player.game.lines if (found := LED_BY.match(line))]):
        if time.monotonic() > deadline:
            raise Failure(f"the members of the {player.name}'s house did not come")
        time.sleep(0.1)
        player.game.take_output()
    if leaders[-1] == player.account[0]:
        press(player, members.MEMBERS)
        player.menu(members.MEMBER_ROW, 0, "Leave House")
    else:
        press(player, members.OVERVIEW)
        press(player, "ActionButton")
    player.reach("okcancel")
    asked = front(player)["Message"]["text"]
    press(player, "Ok")
    player.reach(members.OUTSIDE)
    press(player, "Cancel")
    player.reach(members.WAR_ROOM)
    return asked


def found(host, name):
    """Founds a house with the free crest that is closest to the first one shown."""
    host.house()
    host.reach(members.OUTSIDE)
    host.answers("CreateH")
    host.reach("byhcrestdialogue")
    write(host, name)
    press(host, "Submit")
    time.sleep(2)  # the crest found moves the sliders, and no other sign is given
    press(host, "OK")
    for texts in ("byhcreate1dialogue", "byhcreate2dialogue"):
        host.reach(texts)
        press(host, "OK")
    host.reach(members.HOUSE)
    host.lists(1, host.account[0])


def invite(host, joiner):
    """Invites the joiner from the war room's list of people, which tells no names.

    Only a person in no house has the line, and the question names them: nobody
    else is asked in.
    """
    line = "Invite into House"
    wanted = f"Invite {joiner.account[0]} into your House?"
    deadline = time.monotonic() + members.WAIT
    while time.monotonic() < deadline:
        for row in range(1, PEOPLE):
            if offers(host, members.PERSON_ROW, row, line):
                host.menu(members.PERSON_ROW, row, line)
                host.reach("okcancel")
                asked = front(host)["Message"]["text"].startswith(wanted)
                press(host, "Ok" if asked else "Cancel")
                if asked:
                    return
            host.reach(members.WAR_ROOM)
    raise Failure("nobody in the war room's list is the joiner")


def story(host, joiner, name):
    """The whole life of a house, from its founding to its last member's leaving."""
    host_name, joiner_name = host.account[0], joiner.account[0]
    found(host, name)
    print("founded: a house of one", flush=True)
    press(host, "WarRoom")
    host.reach(members.WAR_ROOM)
    invite(host, joiner)
    # Every player of the service has the rank that founds a house.
    invited = f"{host_name} has invited you to join the house {name}. {members.CREATING['en']}"
    joiner.reads(members.OUTSIDE, invited, None)
    joiner.answers("ChatRoom")
    joiner.reach(members.HOUSE)
    joiner.lists(2, host_name)
    print("accepted: the joiner is one of two members", flush=True)
    host.reads("ok", f"{joiner_name} has accepted your invitation to join the house {name}.")
    members.expect("the joiner's question", leave(joiner), QUESTION.format(name))
    print("left: the joiner", flush=True)
    host.house()
    host.reach(members.HOUSE)
    host.lists(1, host_name, host.heard())
    members.expect("the leader's question", leave(host), QUESTION.format(name) + DISBANDS)
    print("disbanded: the host left the last", flush=True)


def play(args, folder, accounts):
    """Plays the houses with both players, and leaves neither in one."""
    server = os.environ["OA_BY_LIVE_SERVER"]
    guests = []
    try:
        for role, account in accounts.items():
            guests.append(members.Guest(args, role, folder, "640x480", server, "en", account))
        for guest in guests:
            guest.enter(invited=False)
            if not in_no_house(guest):
                leave(guest)
                print(f"left: an earlier run's house, by the {guest.name}", flush=True)
            choose_side(guest, "Honor")
        host, joiner = guests
        name = time.strftime("Engine check %H%M%S")
        try:
            story(host, joiner, name)
        except Failure:
            for guest in guests:
                guest.game.take_output()
                print(f"--- {guest.name}", *map(redact, guest.game.lines[-15:]), sep="\n")
            raise
        for guest in guests:
            if not in_no_house(guest):
                raise Failure(f"the {guest.name} is still in a house")
        print("both are in no house", flush=True)
        choose_side(joiner, "Terror")
    finally:
        for guest in guests:
            guest.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    args = parser.parse_args()
    args.pictures = None
    if any(not os.environ.get(name) for name in NEEDED):
        print("skipped: set " + ", ".join(NEEDED))
        return SKIP
    accounts = {
        "host": (os.environ["OA_BY_USER"], os.environ["OA_BY_PASSWORD"]),
        "joiner": (os.environ["OA_BY_JOIN_USER"], os.environ["OA_BY_JOIN_PASSWORD"]),
    }
    begun = time.monotonic()
    with tempfile.TemporaryDirectory(prefix="oa-live-houses-") as folder:
        try:
            play(args, Path(folder), accounts)
        except (Failure, OSError, KeyError) as error:
            print("failed: %s" % redact(f"{type(error).__name__} {error}"))
            return 1
    print("the houses took %d s" % (time.monotonic() - begun))
    return 0


if __name__ == "__main__":
    sys.exit(main())
