#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Two copies of the game join, leave and hand over a house, against a stand-in service.

Each pair has a stand-in of its own (house_service.py), which keeps the houses by
the service's rules, and plays through the game's automation endpoint as two
people do. Both parts run at 640x480 and at 1920x1080, all at the same time.

story: ann, who leads a house, invites bob, who is told while he plays. bob puts
the answer off, declines and is invited again, and joins while ann looks at her
house. ann hands him the house, and he leaves it, so she leads it again. He is
invited once more, leaves the War Room without an answer, and is asked at his next
login. He joins and leaves as a member, and ann, who is the last, disbands the house.

refused: the service cannot read its houses, so every change of a leader and of an
invited player is refused, and each one's sentence is read. A player of the
fourth rank can start a house from the first invitation in each language.
"""

import argparse
import concurrent.futures
import os
from pathlib import Path
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[5]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "src/kingdoms/app/tests"),
                str(Path(__file__).resolve().parent / "live")]  # fmt: skip

import check_native_automation as automation  # noqa: E402
import check_native_warroom_launch as launch  # noqa: E402
from battle_steps import secondary  # noqa: E402
from check_native_fark import Failure, Player, connect  # noqa: E402
from house_service import HALL, HONOUR, House, Person, Service  # noqa: E402
from kingdoms_lan import addresses  # noqa: E402
from live_battle import NEEDED, front, press, write  # noqa: E402
from native_registry import disabled_registries  # noqa: E402

NAME = "native-kingdoms-house-members"
# The War Room wants the online checks on. A game whose welcome is not recorded starts
# none, and there is nothing at the feed's address and no registry to ask.
PREFERENCES = """open-annihilation-preferences 1
"open-annihilation.language" "{language}"
"open-annihilation.update-check" "when-asked"
"open-annihilation.content-updates" "library"
"""
NO_FEED = "http://127.0.0.1:1/updates"
SIZES = ("640x480", "1920x1080")
CREATING = {
    "en": "Creating a house of your own ends the invitation.",
    "de": "Wenn du ein eigenes Haus gründest, endet die Einladung.",
    "fr": "Si tu crées ta propre maison, l'invitation prend fin.",
    "es": "Si creas tu propia casa, la invitación termina.",
    "it": "Se crei una casa tua, l'invito termina.",
}
WAIT = 20  # seconds an answer may take
LIONS = 0x2A
CREST = 0xD00D48
WAR_ROOM = "bymetawarconsole"
OUTSIDE = "byhousenonmember"
HOUSE = "byhouseconsole_honor"
MEMBERS, PENDING, OVERVIEW = "Members", "Pending", "Overview"
MEMBER_ROW, ROW_HEIGHT = (107, 149), 17
PERSON_ROW = (500, 150)
INVITED = "ann has invited you to join the house Order of Lions."
SIGNED_IN = "You have been invited to join the house Order of Lions."
IN_NO_HOUSE = (
    "You must be invited by a house member to join a house. You must achieving the 4th rank "
    "before you can create a house."
)
QUESTION = "Leave the house Order of Lions?"


class Guest(Player):
    """One player: a copy of the game, and what the person reads and presses in it."""

    def __init__(self, args, name, folder, size, address, language, account=None):
        self.name = name
        self.account = account or (name, "secret")
        self.pictures = args.pictures and Path(args.pictures) / f"{folder.parent.name}-{size}"
        home = folder / name
        home.mkdir()
        disabled_registries(home / "player" / "Registries.yaml")
        preferences = home / "preferences.conf"
        preferences.write_text(PREFERENCES.format(language=language), encoding="utf-8")
        game = automation.Game(
            args.game, os.environ["OA_KINGDOMS_GAME_DIR"], home,
            ["--game", "kingdoms", "--user-folder", str(home / "player"),
             "--preferences-file", str(preferences), "--resolution", size,
             "--boneyards-server", address, "--update-feed", NO_FEED],
            profile=False, variables={"HOME": str(home), **dict.fromkeys(NEEDED, "")},
        )  # fmt: skip
        try:
            super().__init__(connect(game), game)
        except BaseException:
            game.stop()
            raise

    def close(self):
        self.client.close()
        self.game.stop()

    def log_in(self, told):
        """From the connection screen into the War Room's console, or the hint over it."""
        self.click(*launch.BONEYARDS)
        self.reach("byloginconsole")
        self.click(*launch.LOGIN_NAME)
        # The console fills in the name of the last login.
        if not front(self)["Username"]["text"]:
            write(self, self.account[0])
        self.click(*launch.LOGIN_PASSWORD)
        write(self, self.account[1])
        self.click(*launch.OKAY)
        self.reach(told)

    def enter(self, invited):
        """From the main menu to the war room of the Crusades, past an invitation."""
        self.reach("mainmenu1")
        self.click(*launch.OPPONENTS)
        self.reach("selectgame")
        self.log_in(launch.CRUSADES_HINT)
        self.click(*launch.TOLD_OK)
        if invited:
            self.reads(OUTSIDE, SIGNED_IN)
        self.reach("bywarconsole")
        self.click(*launch.CRUSADES)
        self.reach("bymetaconsole")
        self.click(*launch.WAR_CONSOLE)
        self.reach(WAR_ROOM)

    def reads(self, screen, text, button="Ok"):
        """Reads the sentence in front and presses a button under it."""
        self.reach(screen)
        try:
            self.until(text, lambda _: front(self)["Message"]["text"] == text, WAIT)
        except Failure:
            shown = front(self)["Message"]["text"]
            raise Failure(f"{self.name} reads {shown!r} and not {text!r}") from None
        if button:
            press(self, button)

    def answers(self, choice):
        """Answers the invitation in front."""
        press(self, choice)
        press(self, "Ok")

    def menu(self, place, row, line):
        """Opens the menu of a row and presses one of its lines."""
        x, y = place
        # The row may not have come yet. A press on none opens nothing.
        deadline = time.monotonic() + WAIT
        while line not in (lines := self.lines()):
            if time.monotonic() > deadline:
                raise Failure(f"{self.name}'s menu has no line {line}: {list(lines)}")
            if not self.screen()["screen"].startswith("rc"):
                self.client.ask("input", events=secondary(x, y + ROW_HEIGHT * row))
            time.sleep(0.2)
        left, top, width, height = lines[line]
        self.click(left + width // 2, top + height // 2)

    def lines(self):
        """The words of an open menu and their places. They are no controls of its file."""
        shown = self.client.ask("controls")["controls"]
        return {control["name"]: control["rect"] for control in shown if not control["visible"]}

    def house(self):
        """Opens what the Houses button shows."""
        press(self, "Quickplay")

    def lists(self, count, leader, after=0):
        """Waits until the house's list has so many people and this leader."""
        line = f"War Room: house members {count} (leader {leader})."
        deadline = time.monotonic() + WAIT
        while time.monotonic() < deadline:
            self.game.take_output()
            if line in self.game.lines[after:]:
                return
            time.sleep(0.05)
        raise Failure(f"{self.name}'s list never had {count} people led by {leader}")

    def heard(self):
        """The lines the game has printed so far."""
        self.game.take_output()
        return len(self.game.lines)

    def picture(self, name):
        """Keeps the window's picture when a folder was named for them."""
        if not self.pictures:
            return
        self.pictures.mkdir(parents=True, exist_ok=True)
        self.client.next_id += 1
        self.client.send_raw(automation.encode(
            {"id": self.client.next_id, "op": "frame", "format": "png"}))  # fmt: skip
        _, pixels = self.client.read_frame()
        (self.pictures / f"{name}-{self.name}.png").write_bytes(pixels)


def expect(what, found, wanted):
    if found != wanted:
        raise Failure(f"{what}: {found}, not {wanted}")


def story(service, ann, bob):
    """The house's whole life, each player's windows with it."""
    # bob is told while he is online, and the later answer sends nothing.
    ann.menu(PERSON_ROW, 2, "Invite into House")
    ann.reads("okcancel", "Invite bob into your House?\n\nYou will be notified when bob "
              "accepts/rejects your invitation.")  # fmt: skip
    bob.reads(OUTSIDE, INVITED, None)
    bob.picture("invited")
    expect("the first choice", front(bob)["SChatRoom"]["text"], "Join the House")
    press(bob, "Ok")
    bob.reach(WAR_ROOM)
    bob.house()
    bob.reads(OUTSIDE, INVITED, None)
    bob.answers("NewsNInfo")
    bob.reach(WAR_ROOM)
    ann.reads("ok", "bob has declined your invitation to join the house Order of Lions.")
    expect("the changes", service.changes, [("ann", "Nominate", 5, True), ("bob", "Boot", 5, True)])

    # bob joins while ann has the house open, whose list is asked for again.
    ann.menu(PERSON_ROW, 2, "Invite into House")
    ann.reach("okcancel")
    press(ann, "Ok")
    ann.house()
    ann.reach(HOUSE)
    press(ann, PENDING)
    ann.lists(2, "ann")
    ann.picture("waiting")
    bob.reads(OUTSIDE, INVITED, None)
    bob.answers("ChatRoom")
    bob.reach(HOUSE)
    bob.lists(2, "ann")
    bob.picture("joined")
    ann.reads("ok", "bob has accepted your invitation to join the house Order of Lions.")
    press(ann, MEMBERS)
    ann.picture("accepted")

    # ann hands the house over, and stays in it.
    ann.menu(MEMBER_ROW, 1, "Set Leader")
    ann.picture("asked")
    ann.reads("okcancel", "Make bob the leader of your house? You stay in it as a member.")
    ann.lists(2, "bob")
    bob.reads("ok", "ann has made you the leader of the house Order of Lions.")
    bob.lists(2, "bob")
    press(bob, MEMBERS)
    bob.picture("leads")

    # bob leaves, and the house is ann's again.
    heard = ann.heard()
    bob.menu(MEMBER_ROW, 0, "Leave House")
    bob.reads("okcancel", f"{QUESTION}\n\nThe member who joined first becomes its leader.")
    bob.reads(OUTSIDE, IN_NO_HOUSE, "Cancel")
    ann.reads("ok", "bob has left the house Order of Lions. You are its leader now.")
    ann.lists(1, "ann", heard)
    ann.picture("leads again")

    # An invitation bob has not answered is there at his next login.
    press(ann, "WarRoom")
    ann.reach(WAR_ROOM)
    ann.menu(PERSON_ROW, 2, "Invite into House")
    ann.reach("okcancel")
    press(ann, "Ok")
    bob.reach(OUTSIDE)
    press(bob, "Cancel")
    bob.reach(WAR_ROOM)
    bob.click(*launch.BACK)
    bob.reach("selectgame")
    heard = bob.heard()
    bob.log_in(OUTSIDE)
    bob.reads(OUTSIDE, SIGNED_IN, None)
    # It stands on the War Room, which has opened first: the login's frame would show else.
    bob.heard()
    expect("the War Room", "Multiplayer screen bywarconsole" in bob.game.lines[heard:], True)
    bob.picture("signed in")
    bob.answers("ChatRoom")
    bob.reach(HOUSE)
    ann.reads("ok", "bob has accepted your invitation to join the house Order of Lions.")

    # A member leaves with the button, and the last one disbands the house.
    press(bob, "ActionButton")
    bob.picture("leaving")
    bob.reads("okcancel", QUESTION)
    bob.reads(OUTSIDE, IN_NO_HOUSE, "Cancel")
    heard = ann.heard()
    ann.house()
    ann.reach(HOUSE)
    ann.lists(1, "ann", heard)
    press(ann, MEMBERS)
    ann.menu(MEMBER_ROW, 0, "Leave House")
    ann.reads("okcancel",
              f"{QUESTION}\n\nYou are its only member, so the house is disbanded.")  # fmt: skip
    ann.reach(OUTSIDE)
    ann.picture("disbanded")
    expect("the houses left", service.houses, {})
    expect("the changes refused", [change for change in service.changes if not change[3]], [])


def refused(service, ann, bob):
    """Each change is refused, and nothing else changes."""
    service.unreadable = True
    later = "at this time. Please try again later."
    bob.house()
    for choice, sentence in (
        ("ChatRoom", "Unable to join this house at this time. The invitation may have ended."),
        ("NewsNInfo", "Unable to decline this invitation at this time. It may have ended."),
    ):
        bob.reads(OUTSIDE, SIGNED_IN, None)
        bob.answers(choice)
        bob.reads("ok", sentence)
        bob.reach(WAR_ROOM)
        bob.house()

    ann.menu(PERSON_ROW, 3, "Invite into House")
    ann.reach("okcancel")
    press(ann, "Ok")
    ann.reads("ok", f"Unable to nominate this user {later}")
    ann.house()
    ann.reach(HOUSE)
    ann.lists(4, "ann")
    for page, row, line, sentence in (
        (MEMBERS, 1, "Set Leader", f"Unable to set house leader {later}"),
        (MEMBERS, 1, "Set Champion", f"Unable to set house champion {later}"),
        (MEMBERS, 1, "Boot Member",
         "Unable to boot user at this time. Don't worry - you can still boot him out later."),
        (PENDING, 0, "Reject User", f"Unable to reject this user from your house {later}"),
        (MEMBERS, 0, "Leave House", f"Unable to leave the house {later}"),
    ):  # fmt: skip
        press(ann, page)
        ann.menu(MEMBER_ROW, row, line)
        ann.reach("okcancel")
        press(ann, "Ok")
        ann.reads("ok", sentence)
        ann.reach(HOUSE)
    expect("the changes", service.changes, [
        ("bob", "Accept", 5, False), ("bob", "Boot", 5, False), ("ann", "Nominate", 8, False),
        ("ann", "SetLeader", 6, False), ("ann", "SetChampion", 6, False), ("ann", "Boot", 6, False),
        ("ann", "Boot", 5, False), ("ann", "Leave", 4, False),
    ])  # fmt: skip


def first_invitation(service, bob, language):
    """An invitation before bob has ever asked for the Houses dialogue."""
    bob.until("a seat", lambda _: service.named("bob").room, WAIT)
    with service.lock:
        expect("invited", service.change(service.named("ann"), "Nominate", 5, LIONS), True)
    bob.reach(OUTSIDE)
    expect("the invitation", front(bob)["Message"]["text"], INVITED + " " + CREATING[language])
    bob.picture("invited")
    bob.answers("CreateH")
    bob.reach("byhcrestdialogue")


def play(args, part, size, language, number, scratch):
    """Plays one part at one size; what went wrong, or nothing."""
    people = [Person(4, "ann", HONOUR, 5), Person(5, "bob")]
    lions = House(LIONS, "Order of Lions", CREST, HONOUR, [4], 4)
    if part is first_invitation:
        people[1].rank, people[1].side = 4, HONOUR
    if part is refused:
        people += [Person(6, "carol"), Person(7, "dave"), Person(8, "elsin")]
        people[-1].room = launch.TERRITORY, HALL
        lions.members += [6, 7]
        lions.invited[5] = 4
    # Each pair has a loopback address of its own, as the yard master's port is one.
    address = addresses(number, 1)[0]
    service = Service(address, people, [lions])
    folder = scratch / f"{part.__name__}-{language}" / size
    folder.mkdir(parents=True)
    guests = []
    try:
        names = ("bob",) if part is first_invitation else ("ann", "bob")
        for name in names:
            guests.append(Guest(args, name, folder, size, address, language))
        for guest in guests:
            guest.enter(invited=guest.name == "bob" and part is refused)
        if part is first_invitation:
            first_invitation(service, guests[0], language)
        else:
            part(service, *guests)
        return None
    except (Failure, OSError, KeyError) as error:
        for guest in guests:
            guest.game.take_output()
            print(f"--- {part.__name__} {size} {guest.name}", *guest.game.lines[-15:], sep="\n")
        return f"{part.__name__} in {language} at {size}: {type(error).__name__} {error}"
    finally:
        for guest in guests:
            guest.close()
        service.stop()


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--pictures", help="a folder for a picture of each step")
    args = parser.parse_args()
    runs = [(part, size, "en") for part in (story, refused) for size in SIZES]
    runs.extend((first_invitation, size, language) for size in SIZES for language in CREATING)
    # Elsewhere every pair has the one loopback address, so they take turns.
    together = 4 if sys.platform.startswith("linux") else 1
    with tempfile.TemporaryDirectory(prefix="oa-houses-") as scratch:
        with concurrent.futures.ThreadPoolExecutor(together) as pool:
            jobs = [pool.submit(play, args, *run, number, Path(scratch))
                    for number, run in enumerate(runs)]  # fmt: skip
            failures = [failure for job in jobs if (failure := job.result())]
    if failures:
        sys.exit("\n".join(f"{NAME}: {failure}" for failure in failures))
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
