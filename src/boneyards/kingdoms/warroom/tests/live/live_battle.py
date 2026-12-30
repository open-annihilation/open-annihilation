#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""One live War Room battle between two engine copies on a running service.

Skips when OA_BY_LIVE_SERVER, OA_BY_USER, OA_BY_PASSWORD, OA_BY_JOIN_USER or
OA_BY_JOIN_PASSWORD is unset. A set account and a silent service is a failure.
Both players press through the War Room's dialogues as a person does, over the
game's automation endpoint. Both log in, the host's list of people gains the
joiner, and the joiner reads a line the host says there. The host hosts a locked
duel, a type that is on a ladder, and the joiner opens the first battle listed
and gives the battle's password, so the service should list no other battle; a
joiner launched into another one is stopped at once, and so is a battle room
anybody else sits in. The host says a line in the battle room, the joiner makes
ready and the host presses Play. The joiner leaves the battle by its menu, the
host wins and hands over the score reports, and both leave the War Room and the
game. Each side plays with the 250 units the service allows.

With --turn they play one turn of the Darien Crusades instead. Both enter the
Crusades, whose map must open on a land still fought over, and go to its war
room. The host takes Honor's side and the joiner Terror's. The host hosts a
locked battle for the land, and they fight it as above, but for the ten minutes
after which the service counts every battle. The land's numbers on the map, its
history and its reconnaissance are printed before and after: the battle must be
counted there as a victory of Honor's, and the land's time go on. A service that
does not take a side, or launches no battle for the land, fails the check with a
line that says so.

With --slow the joiner's machine gets a few milliseconds in every second and a
half while the battle loads, for longer than the half minute after which a
waiting player once gave up. The battle must still begin on both sides, and is
played to its end as above. With --leaver the joiner's machine is lost while the
battle loads: the host must be told once that the other player left, and stand
in the War Room again, still signed in.

--least plays the battle for at least that many seconds. OA_LIVE_PICTURES names a
folder that takes pictures of what the players see on the way.

No account name or password is written to this process's output, and no
password to a log, a file or a command line.
"""

import argparse
import contextlib
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import threading
import time

ROOT = Path(__file__).resolve().parents[6]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "src" / "kingdoms" / "app" / "tests"))

import check_native_warroom_launch as launch  # noqa: E402
from battle_steps import click  # noqa: E402
from check_native_fark import Failure, Player, connect, pictured  # noqa: E402
from kingdoms_lan import addresses, type_keys, type_line  # noqa: E402

SKIP = 77
DOSSIER = "War Room: dossier loaded"
CLOSED = "War Room: session closed."
DISCONNECTED = "War Room: session disconnected."
RELAY_FAILED = "Transmision Relay Failure"
DIFFERS = "Kingdoms war room launch: game id differs"
HANDED = "Kingdoms war room launch: handed score reports"
LAUNCHED = re.compile(r"^Kingdoms war room launch: (?:host|join) session (\S+) address ", re.M)
LAUNCH_LINE = re.compile(r"^Kingdoms war room launch: (?:host|join) session \S+ address .+$", re.M)
UNIT_LIMIT = re.compile(r"^Kingdoms war room launch: unit limit .+$", re.M)
# The service's own limit for a battle, as each side plays it.
UNITS = re.compile(r"^Kingdoms battle rules .+ units 250$", re.M)
SEATED = re.compile(r"^Kingdoms seat \d+ (.+) id \d+ host [01] ", re.M)
VICTORY = "Kingdoms war room launch: handed score reports 2"
# What the map says of the land it shows.
LAND = {
    "TName": "land", "PChat": "players in chat", "GForm": "games forming",
    "GProgress": "games in progress", "MapN": "map", "MapT": "map type", "TimeC": "time",
}
LAND_ANSWER = 20  # seconds the service may take to tell of a land, or to take a side
LAUNCH_ANSWER = 30  # seconds it may take to launch a battle
COUNT_ANSWER = 90  # seconds it may take to count a battle that is over
# The service draws the least minutes of each Crusades battle, ten at the most.
LEAST_BATTLE = 10 * 60 + 15
CONTESTED = re.compile(r"^(\d+)d (\d+)h (\d+)m Contested$")
MAP_WINDOW = [28, 114, 412, 262]
CHAT_WINDOW, PEOPLE_WINDOW = [46, 141, 308, 206], [430, 141, 134, 206]  # in the War Room
DUEL = (145, 281)  # a type of battle that is on a ladder, on the host dialogue's list
TYPES_WINDOW = [128, 256, 60, 68]
LOBBY_ANSWER = 20  # seconds until a player sees what another does in the War Room
MAP_WAY = (74, 432)  # the war room's way back to the map
SIDES = {"host": "Honor", "join": "Terror"}
LOADING, LOADED = "Kingdoms loading mission", "Kingdoms loaded"
LEAVER_NOTICED = 100  # seconds until a player who fell silent is given up, and some more
SLOW_LOAD = 45  # seconds a slow machine takes to load
AWAKE, ASLEEP = 0.01, 1.45  # how long it runs, and rests, in turns
HANDED_COUNT = re.compile(r"^Kingdoms war room launch: handed score reports (\d+)$", re.M)
NEEDED = (
    "OA_BY_LIVE_SERVER",
    "OA_BY_USER",
    "OA_BY_PASSWORD",
    "OA_BY_JOIN_USER",
    "OA_BY_JOIN_PASSWORD",
)


def redact(text):
    """Removes account names and passwords from text that will be printed.

    Names are replaced first. A password that is the same text as a name is
    then already a label, so the speaker of a room line stays visible.
    """
    for name, label in (("OA_BY_USER", "<host>"), ("OA_BY_JOIN_USER", "<joiner>")):
        value = os.environ.get(name) or ""
        if value:
            text = text.replace(value, label)
    for name in ("OA_BY_PASSWORD", "OA_BY_JOIN_PASSWORD"):
        value = os.environ.get(name) or ""
        if value and value not in (
            os.environ.get("OA_BY_USER") or "",
            os.environ.get("OA_BY_JOIN_USER") or "",
        ):
            text = text.replace(value, "")
    return text


def server_argument(value, folder):
    """A tab-separated list line is written to a file. A path or a host is returned as given."""
    if "\t" not in value:
        return value
    path = folder / "servers.byd"
    text = value if value.endswith(("\n", "\r")) else value + "\r\n"
    path.write_bytes(text.encode("utf-8"))
    return str(path)


def session(text):
    """The session the service launched this side into; None before that."""
    found = LAUNCHED.search(text)
    return found.group(1) if found else None


def read_log(side):
    """The side's log so far. A missing file is reported, not raised."""
    try:
        return side.log_path.read_text(errors="replace")
    except OSError as error:
        return "(log unreadable: %s)\n" % error


def counts(text):
    """The handed-report counts this side printed."""
    return [int(value) for value in HANDED_COUNT.findall(text)]


def above_zero(text):
    """Whether this side printed a handed count above zero."""
    return any(value > 0 for value in counts(text))


def quote(text, pattern):
    """The first matching line, with account names removed."""
    found = pattern.search(text)
    return redact(found.group(0)) if found else ""


def dossier_line(text):
    """The dossier line, with the account name removed."""
    for line in text.splitlines():
        if line.startswith(DOSSIER):
            return redact(line)
    return ""


def finished(text):
    """Whether this side printed its handed count and then the closed line."""
    return launch.in_order(text, HANDED, CLOSED)


def log_in(role, user, password, args, server, bind):
    """Starts one side that is played over its automation endpoint, and logs it in."""
    folder = Path(args.work) / role
    side = launch.Side(
        args, role, folder, None, bind, None, None, {}, False, False, None, server=server
    )
    try:
        endpoint = folder / "automation.json"
        deadline = time.monotonic() + 60
        while not endpoint.is_file():
            if time.monotonic() > deadline or side.process.poll() is not None:
                raise Failure(f"the {role} did not start")
            time.sleep(0.1)
        player = Player(connect(side), side)
        player.reach("mainmenu1")
        player.click(*launch.OPPONENTS)
        player.reach("selectgame")
        player.click(*launch.BONEYARDS)
        player.reach("byloginconsole")
        player.click(*launch.LOGIN_NAME)
        write(player, user)
        player.click(*launch.LOGIN_PASSWORD)
        write(player, password)
        player.click(*launch.OKAY)
        # The first visit is told of the Crusades.
        player.until("notice of the Crusades",
                     lambda shown: shown["screen"] == launch.CRUSADES_HINT, LAND_ANSWER)
        player.click(*launch.TOLD_OK)
        player.reach("bywarconsole")
    except BaseException:
        side.stop()
        raise
    return player


def write(player, text):
    """Types a text into the entry that has the keyboard."""
    player.client.ask("input", events=launch.typed(text))


def front(player):
    """The controls shown by name; a name two dialogues have is the front one's."""
    shown = {}
    for control in player.client.ask("controls")["controls"]:
        if control["visible"]:
            shown.setdefault(control["name"], control)
    return shown


def press(player, name):
    """Presses a control of the front dialogue."""
    shown = front(player)
    if name not in shown:
        raise Failure(f"no {name} to press on {player.screen()['screen']}")
    x, y, width, height = shown[name]["rect"]
    player.click(x + width // 2, y + height // 2)


def fought_over(player):
    """The part of the map's window in the red of a land no side holds."""
    image, pixels = pictured(player.client, region=MAP_WINDOW)
    red = sum(
        pixels[at] > 80 and pixels[at + 1] < 40 and pixels[at + 2] < 40
        for at in range(0, len(pixels), 3)
    )
    return red / (image["width"] * image["height"])


def land(player):
    """What the map says of the land it shows, once the service has told who holds what."""
    deadline = time.monotonic() + LAND_ANSWER
    while time.monotonic() < deadline:
        shown = front(player)
        told = {words: shown.get(name, {}).get("text", "") for name, words in LAND.items()}
        if told["land"] and told["map"] and fought_over(player) > 0.05:
            return told
        time.sleep(0.5)
    raise Failure(f"the map did not open on a land still fought over: {told}")


def choose_side(player, side):
    """Takes a side of the Crusades by the player's own profile, from a war room and back."""
    press(player, "News")
    player.reach("bynniconsole")
    press(player, "Profile")
    # The button edits the profile once the list of the profile's pages has come.
    deadline = time.monotonic() + LAND_ANSWER
    while player.screen()["screen"] != "byprofileeditdialogue":
        if time.monotonic() > deadline:
            raise Failure("the player's own profile did not open")
        press(player, "ActionButton")
        time.sleep(1)
    player.until("profile", lambda _: front(player)["EditAffiliation"]["enabled"], LAND_ANSWER)
    press(player, "EditAffiliation")
    player.reach("byeditaffiliationdialogue")
    press(player, side)
    press(player, "Ok")
    # The side the player has already is not asked for. Another costs a rank,
    # and the service's answer is told in a box.
    told = ""
    deadline = time.monotonic() + LAND_ANSWER
    while (shown := player.screen()["screen"]) != "byprofileeditdialogue":
        if time.monotonic() > deadline:
            raise Failure(f"the service did not answer who asked for {side}'s side")
        if shown == "ok":
            told = front(player)["Message"]["text"]
            press(player, "Ok")
        time.sleep(0.2)
    if told and told != "Affiliation changed successfully.":
        raise Failure(f"the service did not take {side}'s side: {told}")
    press(player, "Cancel")
    player.reach("bynniconsole")
    press(player, "WarRoom")
    player.reach("bymetawarconsole")


def changes(player, window, shown, words):
    """Waits until a part of a player's screen no longer shows what it did."""
    deadline = time.monotonic() + LOBBY_ANSWER
    while pictured(player.client, region=window)[1] == shown:
        if time.monotonic() > deadline:
            raise Failure(words)
        time.sleep(0.2)


def meet(host, joiner, alone):
    """Both are in the War Room: the host's list gains the joiner, who reads the host's line."""
    changes(host, PEOPLE_WINDOW, alone, "the host's list of people did not gain the joiner")
    quiet = pictured(joiner.client, region=CHAT_WINDOW)[1]
    write(host, "good day")
    host.client.ask("input", events=type_keys("\r"))
    changes(joiner, CHAT_WINDOW, quiet, "the joiner did not read the host's line")
    print("met in the War Room: the host sees the joiner, who read the host's line", flush=True)


def ask_battle(host, joiner, crusades):
    """Hosts a locked battle, a duel outside the Crusades, and joins it."""
    host.click(*launch.HOST)
    host.reach("bymetabattlehostdialogue" if crusades else "bybattlehostdialogue")
    write(host, launch.BATTLE_NAME)
    host.client.ask("input", events=type_keys("\t"))
    write(host, launch.PASSWORD)
    if not crusades:
        shown = pictured(host.client, region=TYPES_WINDOW)[1]
        host.click(*DUEL)
        changes(host, TYPES_WINDOW, shown, "the host could not choose a duel")
        keep_picture(host, "host-dialogue")
    host.click(*(launch.CRUSADES_HOST_OK if crusades else launch.OKAY))
    if not host.game.wait_for(launch.HOSTED, time.monotonic() + LAUNCH_ANSWER):
        raise Failure("the service did not launch the host's battle in %d s" % LAUNCH_ANSWER)
    joiner.client.ask("input", events=click(*launch.FIRST_BATTLE) * 2)
    joiner.reach("bybattleformingdialogue")
    time.sleep(3)  # that the battle is locked is told a moment after the dialogue opens
    joiner.click(*launch.OKAY)
    joiner.reach("oa_by_battle_password")
    write(joiner, launch.PASSWORD)
    joiner.click(*launch.PASSWORD_OK)
    joiner.reach("bybattlemenumulti")
    if session(read_log(joiner.game)) != session(read_log(host.game)):
        raise Failure("the first battle listed was not the host's")


def keep_picture(player, name):
    """Keeps a picture of what a player sees, when the check was asked for pictures."""
    folder = os.environ.get("OA_LIVE_PICTURES")
    if not folder:
        return
    image, pixels = pictured(player.client)
    path = Path(folder) / f"{name}-{player.game.role}.ppm"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"P6\n%d %d\n255\n" % (image["width"], image["height"]) + pixels)


def await_loading(player, seconds=90):
    """Waits until a player's machine has begun to load the battle, looking often."""
    deadline = time.monotonic() + seconds
    while LOADING not in read_log(player.game):
        if time.monotonic() > deadline or player.game.process.poll() is not None:
            raise Failure(f"the {player.game.role} did not begin to load the battle")
        time.sleep(0.002)


@contextlib.contextmanager
def while_loading(player, act):
    """Runs act(player) as soon as a player's machine begins to load, beside the caller.

    A click on Play is answered only once the host has loaded, and a small map
    loads in a moment, so the caller that presses Play would come too late.
    Leaving waits for act and hands on its failure.
    """
    failures = []

    def run():
        try:
            await_loading(player)
            act(player)
        except (Failure, OSError) as error:
            failures.append(error)

    thread = threading.Thread(target=run, daemon=True)
    thread.start()
    yield
    thread.join()
    if failures:
        raise failures[0]


def load_slowly(player):
    """Lets a machine that has begun to load run for moments only, for SLOW_LOAD seconds."""
    begun = time.monotonic()
    process = player.game.process
    try:
        while time.monotonic() < begun + SLOW_LOAD:
            process.send_signal(signal.SIGSTOP)
            time.sleep(ASLEEP)
            if LOADED in read_log(player.game):
                raise Failure("the slow machine was through its load too soon")
            process.send_signal(signal.SIGCONT)
            time.sleep(AWAKE)
    finally:
        process.send_signal(signal.SIGCONT)
    if not player.game.wait_for(LOADED, time.monotonic() + LAUNCH_ANSWER):
        raise Failure("the slow machine did not finish its load")
    print("the slow load took %d s" % (time.monotonic() - begun), flush=True)


def lose_machine(player):
    """Ends a player's game at once, as a machine that breaks down does.

    A game that is asked to close does so after its load, in the battle.
    """
    player.game.process.kill()


def start_battle(host, joiner):
    """Has the host say a line and press Play in a room of ours, until the joiner loads."""
    joiner.click(*launch.READY)
    host.click(*launch.CHAT)
    host.client.ask("input", events=type_line("live line"))
    deadline = time.monotonic() + 90
    while LOADING not in read_log(joiner.game):
        if time.monotonic() > deadline:
            raise Failure("the battle did not start")
        ours = {os.environ["OA_BY_USER"].lower(), os.environ["OA_BY_JOIN_USER"].lower()}
        if any(name.lower() not in ours for name in SEATED.findall(read_log(host.game))):
            raise Failure("somebody else is in the battle room")
        if host.screen()["screen"] == "bybattlemenumulti":
            host.click(*launch.PLAY)
        time.sleep(1)


def fight(host, joiner, least=0, slow=False):
    """Plays the battle of a full room to its end, and brings both back to the War Room.

    least is how many seconds the battle goes on before the joiner leaves it. A
    slow joiner's machine takes SLOW_LOAD seconds to load.
    """
    with while_loading(joiner, load_slowly if slow else lambda player: None):
        start_battle(host, joiner)
    for player in (host, joiner):
        player.reach("battle")
    begun = time.monotonic()
    joiner.until("tick 600", lambda shown: shown["tick"] >= 600)
    while time.monotonic() < begun + least:
        for player in (host, joiner):
            if player.screen()["screen"] != "battle":
                raise Failure(f"the {player.game.role}'s battle ended by itself")
        time.sleep(5)
    for player in (host, joiner):
        keep_picture(player, "battle")
    for _, events in sorted(launch.leave_steps(0).items()):
        joiner.client.ask("input", events=events)
        time.sleep(0.5)
    # Over the relay the host may only learn of it when its wait for a silent
    # player ends, more than a minute later.
    if not host.game.wait_for(VICTORY, time.monotonic() + 150):
        raise Failure("the host did not win and hand over the scores")
    host.until("scores", lambda shown: shown["screen"].startswith("victory"))
    keep_picture(host, "scores")
    host.click(*launch.SCORES_OK)


def leave_loading(host, joiner):
    """Loses the joiner's machine while the battle loads; the joiner's exit status.

    The host must be told, and go back to the War Room.
    """
    with while_loading(joiner, lose_machine):
        start_battle(host, joiner)
    code = joiner.game.process.wait(timeout=30)
    if not host.game.wait_for(launch.HOST_GONE, time.monotonic() + LEAVER_NOTICED):
        raise Failure("the host was not told that the joiner left")
    keep_picture(host, "left-alone")
    return code


def quit_game(player):
    """Leaves the War Room and the game; the exit status, None when it did not end."""
    player.click(*launch.BACK)
    player.reach("selectgame")
    player.game.wait_for(CLOSED, time.monotonic() + 30)
    player.click(*launch.PREVIOUS)
    player.reach("mainmenu1")
    # The game may be gone before it answers the press.
    with contextlib.suppress(Failure, OSError):
        player.press("Exit")
    try:
        return player.game.process.wait(timeout=30)
    except subprocess.TimeoutExpired:
        return None


def page(player):
    """What the page of the map's land tells of its history and of the fight for it."""
    answers = ("terr_hist", "terr_recon")
    lines = {name: re.compile(rf"^War Room: {name} (.+)$", re.M) for name in answers}
    before = {name: len(line.findall(read_log(player.game))) for name, line in lines.items()}
    press(player, "Details")
    player.reach("byviewprofiledialogue")
    deadline = time.monotonic() + LAND_ANSWER
    while True:
        text = read_log(player.game)
        found = {name: line.findall(text)[before[name]:] for name, line in lines.items()}
        if all(found.values()):
            break
        if time.monotonic() > deadline:
            raise Failure(f"the land's page was not told all of it: {found}")
        time.sleep(0.2)
    press(player, "Okay")
    player.reach("bymetaconsole")
    # A name on the page may hold spaces, so a field ends where the next begins.
    return dict(re.findall(r"(\w+)=(.*?)(?= \w+=|$)", " ".join(found[name][-1] for name in answers)))


def contested_for(told):
    """The minutes the map says its land has been contested."""
    time_of = CONTESTED.match(told["time"])
    if not time_of:
        raise Failure(f"the map does not say how long the land is contested: {told}")
    days, hours, minutes = map(int, time_of.groups())
    return (days * 24 + hours) * 60 + minutes


def counted(host, before, fought_before):
    """Reads the land after its battle, whose victory of Honor's must have been counted."""
    deadline = time.monotonic() + COUNT_ANSWER
    while True:
        fought = page(host)
        gained = {key: int(fought[key]) - int(fought_before[key])
                  for key in ("battles_total", "hvictory_pnts", "tvictory_pnts")}
        if gained["battles_total"] or time.monotonic() > deadline:
            break
        time.sleep(5)
    after = land(host)
    print("after: %s" % after)
    print("its page after: %s" % redact(str(fought)))
    if gained != {"battles_total": 1, "hvictory_pnts": 1, "tvictory_pnts": 0}:
        raise Failure(f"the service did not count the battle as one victory of Honor's: {gained}")
    if not fought["momentum"].endswith("H"):
        raise Failure(f"the last battle is not Honor's: {fought['momentum']}")
    if after["land"] != before["land"] or contested_for(after) <= contested_for(before):
        raise Failure("the map does not show the land as contested for longer than before")


def to_land(host, joiner):
    """Takes both to the war room of the land their maps open on; what map and page say of it."""
    for player in (host, joiner):
        player.click(*launch.CRUSADES)
        player.reach("bymetaconsole")
    before = land(host)
    fought = page(host)
    print("before: %s" % before)
    print("its page before: %s" % redact(str(fought)), flush=True)
    if land(joiner)["land"] != before["land"]:
        raise Failure("the two maps opened on different lands")
    for player in (host, joiner):
        player.click(*launch.WAR_CONSOLE)
        player.reach("bymetawarconsole")
    return before, fought


def play(args, server):
    """Plays the battle or the turn to its end; the exit status of each side."""
    crusades = args.turn
    accounts = {
        "host": (os.environ["OA_BY_USER"], os.environ["OA_BY_PASSWORD"]),
        "join": (os.environ["OA_BY_JOIN_USER"], os.environ["OA_BY_JOIN_PASSWORD"]),
    }
    players = {}
    try:
        alone = None
        for (role, account), bind in zip(accounts.items(), addresses(0)):
            if players:
                time.sleep(3)  # the War Room's lists come a moment after its screen
                alone = pictured(players["host"].client, region=PEOPLE_WINDOW)[1]
            players[role] = log_in(role, *account, args, server, bind)
        host, joiner = players.values()
        if not crusades:
            meet(host, joiner, alone)
        before = to_land(host, joiner) if crusades else None
        if crusades:
            for player in (host, joiner):
                choose_side(player, SIDES[player.game.role])
        for player in (host, joiner):
            player.click(*launch.BATTLES)
        time.sleep(3)  # the battles are listed before one can be hosted
        for player in (host, joiner):
            keep_picture(player, "war-room")
        ask_battle(host, joiner, crusades)
        keep_picture(host, "battle-room")
        if args.leaver:
            code = leave_loading(host, joiner)
            host.reach("bywarconsole")
            host.game.wait_for(launch.PASSED, time.monotonic() + 30)
            return {"join": code, "host": quit_game(host)}
        fight(host, joiner, LEAST_BATTLE if crusades else args.least, args.slow)
        for player in (host, joiner):
            player.reach("bymetawarconsole" if crusades else "bywarconsole")
            player.game.wait_for(launch.PASSED, time.monotonic() + 30)
        if crusades:
            host.click(*MAP_WAY)
            host.reach("bymetaconsole")
            time.sleep(3)  # the numbers of a land come a moment after the map
            counted(host, *before)
            host.click(*launch.WAR_CONSOLE)
            host.reach("bymetawarconsole")
        return {role: quit_game(player) for role, player in players.items()}
    finally:
        for player in players.values():
            player.game.stop()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--game", required=True)
    parser.add_argument("--work", required=True)
    kind = parser.add_mutually_exclusive_group()
    kind.add_argument("--turn", action="store_true", help="a turn of the Crusades")
    kind.add_argument("--slow", action="store_true", help="the joiner's machine loads slowly")
    kind.add_argument("--leaver", action="store_true", help="the joiner leaves while loading")
    parser.add_argument("--least", type=int, default=0, help="seconds a battle goes on at least")
    args = parser.parse_args()
    if any(not os.environ.get(name) for name in NEEDED):
        print(
            "skipped: set OA_BY_LIVE_SERVER, OA_BY_USER, OA_BY_PASSWORD, "
            "OA_BY_JOIN_USER and OA_BY_JOIN_PASSWORD"
        )
        return SKIP
    if not os.environ.get("OA_KINGDOMS_GAME_DIR"):
        print("OA_KINGDOMS_GAME_DIR is not set")
        return 1

    work = Path(args.work)
    work.mkdir(parents=True, exist_ok=True)
    server = server_argument(os.environ["OA_BY_LIVE_SERVER"], work)
    # A player kept from an earlier run is not told of the Crusades again.
    for role in ("host", "join"):
        shutil.rmtree(work / role, ignore_errors=True)
    begun = time.monotonic()
    codes = {}
    failure = ""
    try:
        codes = play(args, server)
    except (Failure, OSError) as error:
        failure = redact(str(error))
    logs = {}
    for role in ("host", "join"):
        path = work / role / f"{role}.log"
        logs[role] = redact(path.read_text(errors="replace")) if path.is_file() else ""
    host_text, join_text = logs["host"], logs["join"]

    for text in (host_text, join_text):
        for pattern in (LAUNCH_LINE, UNIT_LIMIT):
            line = quote(text, pattern)
            if line:
                print(line)
        print(
            "frames sent %d received %d"
            % (text.count("Kingdoms sent frame"), text.count("Kingdoms received frame"))
        )
    print(dossier_line(host_text))
    print(dossier_line(join_text))
    chat = "Kingdoms war room chat <host>: live line"
    if chat in join_text:
        print(chat)
    print("%s took %d s" % ("the turn" if args.turn else "the battle", time.monotonic() - begun))
    if failure:
        print("failed: %s" % failure)
        return 1

    if args.leaver:
        told = host_text.count(launch.HOST_GONE)
        after = host_text.partition(launch.HOST_GONE)[2]
        ok = launch.judge("leaver", "host", codes.get("host"), host_text, {
            "exit 0": codes.get("host") == 0,
            "told once that the joiner left": told == 1,
            "in the War Room again": launch.WAR_CONSOLE_SCREEN in after,
            "no final score": not above_zero(host_text),
            "no disconnect": DISCONNECTED not in host_text,
            "closed": CLOSED in host_text,
        })
        ok = launch.judge("leaver", "join", codes.get("join"), join_text, {
            "ended by the check": codes.get("join") == -signal.SIGKILL,
            "left while loading": LOADING in join_text and LOADED not in join_text,
        }) and ok
        return 0 if ok else 1

    def side_checks(role, text, code):
        return launch.judge(role, role, code, text, {
            "exit 0": code == 0,
            "passed": launch.PASSED in text,
            "250 units": UNITS.search(text) is not None,
            "direct packets 0": launch.no_direct_packets(text),
            "no relay failure": RELAY_FAILED not in text,
            "no disconnect": DISCONNECTED not in text,
            "one battle": DIFFERS not in text,
            "closed after the handed count": finished(text),
        })

    ok = side_checks("host", host_text, codes.get("host"))
    ok = side_checks("join", join_text, codes.get("join")) and ok
    ok = launch.judge("join", "join", codes.get("join"), join_text, {
        "room line": chat in join_text,
    }) and ok
    if not above_zero(host_text) or above_zero(join_text):
        print("handed counts %s %s" % (counts(host_text), counts(join_text)))
        return 1
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
