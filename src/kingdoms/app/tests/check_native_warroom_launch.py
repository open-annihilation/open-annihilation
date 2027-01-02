#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Plays War Room battles the launch reply starts, with two Kingdoms copies.

Each copy runs under its own online replay. Its input script opens the
War Room, types a name and a password on the login
console, and hosts the battle from the host dialogue, or opens it from the
list of battles and gives its password. The replay answers that request with
the launch. Each side binds an address of its own, and the pairs play at the
same time. Both players meet in the online battle room, whose panel each
side must name. In gone and hostgone the automation endpoint sends the
winner's last click once the scores are on screen.

- overlay: a scripted match to tick 300. The launch names a relay on
  127.0.0.1 and overlay addresses 10.66.1.10 (host) and 10.66.1.11
  (joiner). Neither side may report a direct packet, and the relay must
  forward a data frame from each overlay. The match has no result, so
  neither side sends a final score report.
- guest-map: the overlay pair with a guest that lacks the launch's map. It asks
  the host for the file over the relay and both play to tick 300 on it.
- plain: the same over plain TCP/IP, with two launches in one run, and no
  final score report from either launch.
- unsigned, missing, low, high and both: the service sets a different limit,
  omits it, goes below or above the room's range, or sends both spellings.
  The room, the loaded match and the host's report must agree.
- live: an overlay launch the players start themselves. The host sends a
  chat line, the guest presses Ready, the host presses Play, and both
  leave the battle by the battle menu's Exit, then Main Menu. Each stands in
  the War Room, still signed in. Leaving sends no final score report.
- idle: the guest never makes ready, so the host's Play starts nothing and
  both stay in the room. The launch leaves the options open, yet the host's
  press on the unit limit's slider changes nothing.
- leave: a joiner leaves the War Room while it looks for its host, promptly,
  and stays out when the host then opens the room.
- emptied: the joiner leaves the open battle room. The joiner is back in the
  War Room. The host stays in the battle room and waits, as the host of any
  network room does: its Play starts nothing, it can still talk, and it goes
  back to the War Room when it leaves by itself.
- rehost: a host leaves a draft behind, fills the host box again and chats.
- wrong: a joiner with the wrong password is refused.
- result: a launched battle played until one side wins. The winner's replay
  holds one score request per listed seat, and the loser's holds none.
- hurry and crusades-hurry: the winner presses Escape on the first tick after
  Victory. Its score must reflect the shorter battle.
- names and names-turned: the same over the relay, for players whose names of
  thirteen and sixteen letters are alike in the first twelve, each hosting
  once. Both programs show both names whole, the host tells the service both,
  and the winner's report gives each player the right end of the battle.
- gone: the joiner leaves a live battle by the battle menu and the host plays
  on until it wins. The host's replay holds a request for each seat, the
  joiner's under the id it played with. The joiner's replay holds none. The
  host reads the page of scores, and its Ok leads to the War Room.
- hostgone: the same with the host leaving and the joiner winning.
- crusades: both players enter the Darien Crusades, and an overlay launch
  names a territory's battle: 250 units a player, a tournament and nobody
  watching. Both rooms must take these rules, and the battle is played until
  one side wins, with no direct packet. Each of the winner's score requests
  names the gathering of the territory, and the loser sends none.
- locked: a territory's battle the players start themselves. Its launch
  locks the room and allows two of the kingdoms. The host's press on the map
  only shows it, a press on the team changes nothing, and one press on the
  kingdom passes over the two that are refused. In the battle a press on the
  menu's Control does nothing, and the host leaves by Exit. The running game
  greys Control in every battle, so this does not tell a tournament apart.
- four: a territory's battle of four, two of honour and two of terror, whose
  launches name the team and the kingdoms of each side as the service does. The
  host waits until all four have met in the room, and each plays to tick 300
  under the launch's rules with no direct packet, over a relay that carries all
  four. Before the first update the two of a side are allied and nobody else
  is, and all four end with the same units.

In every pair the battle is asked for, launched and reported in the gathering
the player is in, not in its area. Of a battle that starts, the host tells the
service the settings and then each player, once, and the guests nothing.

Each player tells the service once that it has left a launched battle: when it
leaves the room or the battle, when a join fails, and after a battle played to
its end when the page of scores is closed.

In the Crusades the players ask from the war room of the Crusades' own
console. The live, idle, leave, gone, hostgone and locked pairs run at the player's pace on the
dummy drivers; the others run headless.
"""

import argparse
import concurrent.futures
from contextlib import ExitStack, closing
import json
import os
from pathlib import Path
import re
import shutil
import queue
import subprocess
import sys
import threading
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import native_offline  # noqa: E402
from native_offline import quiet_environment  # noqa: E402
import overlay_launch_check as overlay_check  # noqa: E402
from battle_steps import click, leave_battle, pad, typed  # noqa: E402
from check_native_fark import REPORTED, SCALE, Failure, Player, connect  # noqa: E402
from check_native_lan_captures import ANSWER_MESSAGE, PACKAGE, linked_game  # noqa: E402
from kingdoms_lan import addresses, key, type_keys, type_line  # noqa: E402

NAME = "native-kingdoms-warroom-launch"
# The battle the recorded replies name; its sixteen characters name the room.
GAME_ID = "0c0ffee0d15ea5e0"
PASSWORD = "secret"
# Each player's name and user id. Every player but the host joins.
PLAYERS = {
    "host": ("oa_host", 11), "join": ("oa_joiner", 12),
    "third": ("oa_third", 13), "fourth": ("oa_fourth", 14),
}  # fmt: skip
ROLES = list(PLAYERS)
# The pairs that play under names of their own: the longest the service takes,
# and one of thirteen letters that is the same in the first twelve.
NAMES = {
    "names": {"host": "oa_longnamed_abc", "join": "oa_longnamed_"},
    "names-turned": {"host": "oa_longnamed_", "join": "oa_longnamed_abc"},
}
SHARED_DATA = (
    Path(__file__).resolve().parents[4]
    / "src" / "boneyards" / "extension" / "tests" / "data"
)
PASSED = "Kingdoms war room launch: passed"
RETURNED = "Kingdoms war room launch: returned to the War Room"
WAR_CONSOLE_SCREEN = "Multiplayer screen bywarconsole"
MAIN_MENU = "OA screen mainmenu1"
WAR_ROOM = "Multiplayer screen byupdateconsole"
BATTLE_ROOM = "Multiplayer screen bybattlemenumulti"
SEARCHING = "Kingdoms war room launch: looking for the battle room"
HOSTED = "Kingdoms war room launch: the battle room is hosted"
LEFT_ROOM = "Kingdoms war room launch: left the battle room"
JOINER_GONE = "Kingdoms player oa_joiner left the room."
HOST_GONE = "The other Kingdoms player left the game."
CANCELLED = "Kingdoms war room launch: cancelled with the War Room"
GUEST_READY = "Kingdoms war room launch: the guest pressed Ready"
HOST_PLAYED = "Kingdoms war room launch: the host pressed Play"
CHAT_LINE = "Kingdoms war room chat oa_host: hello"
START = re.compile(r"^Kingdoms war room launch: battle start (.+)$", re.M)
ROOM = re.compile(r"^Kingdoms room (.+) players (\d+)$", re.M)
RULES = re.compile(r"^Kingdoms room rules .+\n", re.M)
DIRECT = re.compile(r"^Kingdoms war room launch: direct packets (\d+)$", re.M)
SCORE_PREFIX = "Kingdoms war room launch: score report "
LEFT_PREFIX = "Kingdoms war room launch: battle left "
LEFT_BATTLE = "{[GameManager<U:area_id=%x><S:command=left_game><S:game_id=%s>]}"
TICKS = re.compile(r"^Ticks run: 300 of 300\.$", re.M)
MAP = " adamantine gate"  # the package's file name starts with a space
MAP_OF_FOUR = "abnar's terrace"
ROOM_MAP = f"Kingdoms room {MAP}"
SESSION = r"^Kingdoms game \d+ \S+ \d+ oa_host \d+ %s$"
BATTLE_TICK = re.compile(r"^(?:Network battle at tick |Tick )(\d+)", re.M)
PLAY = (560, 430)
PREVIOUS = (79, 432)
READY = (76, 69)
CHAT = (150, 378)
MORE_UNITS = (538, 226)  # the arrow at the right end of the unit limit's slider
# The War Room's own way in: the connection screen's control, then the login
# console once the update console's pass of sixty frames is over.
OPPONENTS, BONEYARDS = (518, 300), (450, 43)
LOGIN_FRAME = 72
LOGIN_NAME, LOGIN_PASSWORD, OKAY = (200, 140), (200, 203), (503, 376)
# The War Room's Exit Boneyards.
BACK = (80, 54)
# The first visit shows a hint. A click anywhere dismisses it, including
# the place of the Ok button on the later explanation of the war room.
CRUSADES_HINT = "rc1line"
TOLD_OK = (501, 308)
CRUSADES, WAR_CONSOLE = (141, 432), (251, 417)
# The War Room console's battles: the tab, its Host button and the first battle.
BATTLES, HOST, FIRST_BATTLE = (530, 110), (510, 368), (460, 149)
PASSWORD_OK = (400, 291)
# The Crusades' host dialogue: its Ok, and the choice of four players.
CRUSADES_HOST_OK, FOUR_PLAYERS = (430, 354), (409, 281)
BATTLE_NAME = "dawn"
# The frames between two presses that wait for an answer of the replay's.
ANSWER = 12
# The frame of the second battle's presses, long after both have returned from
# the first, and the frames of a run that plays two.
SECOND_FRAME, SECOND_FRAMES = 6000, 12000
CRUSADES_SCREEN = "Multiplayer screen bymetaconsole"
CRUSADES_DATA = (
    Path(__file__).resolve().parents[4]
    / "src/boneyards/kingdoms/ui/screens/by-meta/tests/data/kingdoms_meta_console.replay"
)
BATTLES_DATA = (
    Path(__file__).resolve().parents[4]
    / "src/boneyards/kingdoms/warroom/tests/data/kingdoms_battles.replay"
)
LISTED_BATTLE = "0c0ffee0d15ea504"
# The chat area of the territory the map opens on, whose war room both players enter.
TERRITORY = 8193
# The gatherings the players enter in the War Room and in the territory. The
# service names a battle's gathering where its replies have an area.
HALL, TERRITORY_HALL = 11, 1024
# What the host dialogue asked for: the gathering, the name, the password and the players.
BATTLE_REQUESTED = re.compile(
    r"^War Room: battle requested \{\[GameManager(?:<I:5th_race=[01]>)?<U:area_id=([0-9a-f]+)>"
    r"<S:command=host_game><S:name=(\w+)>(?:<I:on_death=\d>)?<S:password=(\w+)><I:players=(\d+)>", re.M
)
# The service writes an unsigned number in base 16: 250 units.
CRUSADES_RULES = "<I:game_type=4><U:max_units=fa>"
ROOM_RULES = "Kingdoms room rules units %d tournament %d watching %d\n"
CRUSADES_ROOM_RULES = ROOM_RULES % (250, 1, 0)
# What the service is told of a battle whose launch names no rule of the room:
# recorded from the original, whose launch had another limit of players and units.
SETTINGS = (
    "{[GameManager<U:area_id=%x><S:command=game_settings><I:deathopt=2>"
    f"<S:game_id={GAME_ID}><I:location=2><I:lockOptions=1><I:los=1><I:map_revealed=0>"
    "<I:max_units=%d><S:mission= adamantine gate><I:playercount=2><I:playerlimit=2>"
    "<I:tournament=%d><I:use_script=0><I:watching=%d>]}"
)
PLAYER_INFO = re.compile(
    r"\{\[GameManager<S:allegiance=ARAMON><U:area_id=([0-9a-f]+)><S:command=player_info>"
    rf"<U:dpid=([0-9a-f]+)><S:game_id={GAME_ID}><S:name=(\w+)><I:team=0>\]\}}"
)
PLAYERS_TOLD = [PLAYERS[role][0] for role in ("host", "join")]
PLAIN_SETTINGS = SETTINGS % (HALL, 250, 0, 1)
CRUSADES_SETTINGS = SETTINGS % (TERRITORY_HALL, 250, 1, 1)
LEAVE_FRAME = 600
# Frame 600 comes ten seconds in at the player's pace. A search that held
# each frame for a second would take minutes to reach it. A Debug build under
# Wine draws those frames in 63 seconds.
LEAVE_SECONDS = 45 * min(SCALE, 3)


def launch_line(role):
    """The answer to this side's battle request, from the shared launch check's replies.

    Kingdoms and Total Annihilation launches share the record; the
    Kingdoms check takes the recorded line and names this check's map and
    password in it, and the gathering the player is in.
    """
    name = "bypacific_launch_host.replay" if role == "host" else "bypacific_launch_join.replay"
    request = "host_game" if role == "host" else "join_game"
    for line in (SHARED_DATA / name).read_text(encoding="utf-8").splitlines():
        if line.startswith("launch "):
            record = line.removeprefix("launch ")
            return f"answer {request} " + (
                record.replace("<U:area_id=709>", f"<U:area_id={HALL:x}>")
                .replace("Coast To Coast", "adamantine gate")
                .replace("LAUNCHCHECKPASS1", PASSWORD)
            )
    raise SystemExit(f"no launch record in {name}")


def ask_steps(role, frame, dialogue_ok=OKAY, choices=()):
    """The presses on the battles' list that ask for a battle, from a frame on.

    The host fills in the host dialogue. A joiner opens the first battle
    listed and gives its password.
    """
    if role == "host":
        presses = [
            click(*HOST), typed(BATTLE_NAME), type_keys("\t"), typed(PASSWORD),
            *(click(*choice) for choice in choices), click(*dialogue_ok),
        ]
    else:
        presses = [click(*FIRST_BATTLE) * 2, click(*OKAY), typed(PASSWORD), click(*PASSWORD_OK)]
    return {frame + ANSWER * at: events for at, events in enumerate(presses)}


def entry_steps(role, name, password, crusades=False, choices=()):
    """The presses that log a player in and ask for a battle in the War Room's dialogues."""
    steps = {
        2: click(*OPPONENTS), 3: click(*BONEYARDS),
        LOGIN_FRAME: click(*LOGIN_NAME), LOGIN_FRAME + 1: typed(name),
        LOGIN_FRAME + 2: click(*LOGIN_PASSWORD), LOGIN_FRAME + 3: typed(password),
        LOGIN_FRAME + 4: click(*OKAY),
    }  # fmt: skip
    presses = [TOLD_OK]
    if crusades:
        presses += [CRUSADES, WAR_CONSOLE, TOLD_OK]
    presses += [BATTLES]
    frame = LOGIN_FRAME + 4
    for press in presses:
        frame += ANSWER
        steps[frame] = click(*press)
    dialogue_ok = CRUSADES_HOST_OK if crusades else OKAY
    return steps | ask_steps(role, frame + ANSWER, dialogue_ok, choices)


def gathering_lines(area, gathering, name):
    """An area's one gathering, which a player who enters the area lands in."""
    return (
        f"area {area} 1 Halls\nroom {area} {gathering} 1 1 0 {name}\nentered {area} {gathering} 0\n"
    )


def battle_lines(gathering):
    """The answers that list one battle and tell who opens it that it is locked.

    They are the locked battle's of the War Room entry check's replies, as this
    check's battle.
    """
    answers = {"answer enter_battles ": "", "then ": LISTED_BATTLE, "answer get_battle ": LISTED_BATTLE}
    text = ""
    for line in BATTLES_DATA.read_text(encoding="utf-8").splitlines():
        for start, words in answers.items():
            if line.startswith(start) and words in line:
                text += line.replace("<U:area_id=2c>", f"<U:area_id={gathering:x}>") + "\n"
                del answers[start]
                break
    if answers:
        raise SystemExit(f"no locked battle in {BATTLES_DATA.name}")
    return text.replace(LISTED_BATTLE, GAME_ID)


def crusades_line(start, words):
    """The line that starts so and holds these words, from the meta console check's replies."""
    for line in CRUSADES_DATA.read_text(encoding="utf-8").splitlines():
        if line.startswith(start) and words in line:
            return line
    raise SystemExit(f"no {start.strip()} with {words} in {CRUSADES_DATA.name}")


def crusades_text(text):
    """The same replies for a player who enters the Crusades, whose launch is a territory's."""
    entry = crusades_line("crusades_reply ", "command=metagame_enter_conf>")
    status = crusades_line("crusades_reply ", "command=terr_status>")
    # The War Room's own gathering comes first, and has no battles.
    no_battles = crusades_line("answer enter_battles ", f"<U:area_id={HALL:x}>")
    for old, new in (
        ("\ndelay 5\n",
         f"\ndelay 5\n{status}\n{entry}\n"
         + gathering_lines(TERRITORY, TERRITORY_HALL, "First Hall")
         + no_battles + "\n"),
        ("dossier ALLEGIANCE string A\n",
         "dossier ALLEGIANCE string A\ndossier CRUSADES_ALLEGIANCE int 1\n"),
        ("<I:tournament=0>", "<I:tournament=1>" + CRUSADES_RULES),
    ):
        if text.count(old) != 1:
            raise SystemExit(f"the replay names {old!r} {text.count(old)} times")
        text = text.replace(old, new)
    return text


def hall(crusades):
    """The number of the gathering a player asks for the battle in."""
    return TERRITORY_HALL if crusades else HALL


def name_of(pair, role):
    """The name a side of a pair plays under."""
    return NAMES.get(pair, {}).get(role, PLAYERS[role][0])


def replay_text(
    role, address, fields=None, password=None, launches=1, changes=(), crusades=False, name=None,
):
    """One side's online replies, naming this pair's address in the launches.

    changes are pairs of a field of the launch and what stands in its place.
    """
    user, user_id = name or PLAYERS[role][0], PLAYERS[role][1]
    launch = launch_line(role)
    for old, new in changes:
        if launch.count(old) != 1:
            raise SystemExit(f"the launch names {old!r} {launch.count(old)} times")
        launch = launch.replace(old, new)
    launch = launch.replace(f"<U:area_id={HALL:x}>", f"<U:area_id={hall(crusades):x}>")
    listed = battle_lines(hall(crusades))
    text = (
        "progress 4 0 0 0\n"
        "progress 7 0 0 0\n"
        f"progress 8 0 {user_id} 0\n"
        "\n"
        "delay 2\n"
        "dossier USER_STATUS int 1\n"
        f"dossier LOGINNAME string {user}\n"
        "dossier ALLEGIANCE string A\n"
        "\n"
        "delay 5\n"
        + gathering_lines(1, HALL, "Great Hall")
    ) + f"{listed}{launch}\n" * launches
    text = overlay_check.rewrite_launch(text, address, fields)
    if password is not None:
        text = text.replace(f"<S:password={PASSWORD}>", f"<S:password={password}>")
    return crusades_text(text) if crusades else text


def side_command(
    args, role, folder, replay, ticks, frames, headless, give_orders=False, seed=None, *,
    server=None,
):
    """One side's command.

    server names a server list and then no replay is passed, even when
    replay is also set. With no frame limit the check drives the end of
    the run through the automation endpoint.
    """
    online = []
    if server is not None:
        online = ["--boneyards-server", str(server)]
    elif replay is not None:
        online = ["--boneyards-replay", str(replay)]
    command = [
        args.game, "--game", "kingdoms",
        "--game-dir", getattr(args, "game_dir", os.environ["OA_KINGDOMS_GAME_DIR"]),
        *(["--headless-check"] if headless else []), "--skip-intro", "--mute",
        *online,
        "--input-events", str(folder / "events.json"),
        "--preferences-file", str(native_offline.ensure(folder / "preferences.conf")),
    ]
    if frames is None:
        command += ["--fark", "--fark-file", str(folder / "automation.json")]
    else:
        command += ["--frames", str(frames)]
    if ticks is not None:
        command += ["--match-ticks", str(ticks)]
    if give_orders:
        command += ["--give-orders"]
    if seed is not None:
        command += ["--seed", str(seed)]
    return command


OWN = threading.local()


def take_address(free):
    """Gives a worker the address its pairs play on, one pair after another."""
    OWN.address = free.get_nowait()


def places(pair, count):
    """The addresses of a pair's players; off Linux all play on their worker's own."""
    own = getattr(OWN, "address", None)
    return (own,) * count if own else addresses(PAIRS.index(pair), count)


class Side:
    def __init__(
        self, args, role, folder, replay, bind, ticks, frames, steps, headless, give_orders, seed, *,
        server=None, battle=None,
    ):
        self.role = role
        folder.mkdir(parents=True, exist_ok=True)
        self.log_path = folder / f"{role}.log"
        self.log = self.log_path.open("w", encoding="utf-8")
        env = quiet_environment(HOME=str(folder), OA_KINGDOMS_BIND_ADDRESS=bind)
        # The script holds the password a player types, so only its owner may read it.
        self.script = folder / "events.json"
        self.script.unlink(missing_ok=True)
        with open(os.open(self.script, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "w",
                  encoding="utf-8") as script:
            events = {"steps": [{"frame": f, "events": e} for f, e in sorted(steps.items())]}
            if battle:
                events["battle"] = battle
            json.dump(events, script)
        # A live check's accounts are typed on the login console and nowhere else.
        for name in ("OA_BY_USER", "OA_BY_PASSWORD", "OA_BY_JOIN_USER", "OA_BY_JOIN_PASSWORD"):
            env.pop(name, None)
        self.process = subprocess.Popen(
            side_command(
                args, role, folder, replay, ticks, frames, headless, give_orders, seed,
                server=server,
            ),
            cwd=folder, stdout=self.log, stderr=subprocess.STDOUT, env=env,
        )

    def endpoint(self):
        """The endpoint of a side running without a frame limit."""
        return json.loads((self.log_path.parent / "automation.json").read_text(encoding="utf-8"))

    def wait(self, deadline):
        remaining = max(0.0, deadline - time.monotonic())
        try:
            code = self.process.wait(timeout=remaining)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()
            code = None
        self.log.close()
        return code, self.log_path.read_text(errors="replace")

    def wait_for(self, words, deadline):
        """Waits for a line in this side's log; False when it never came."""
        while time.monotonic() < deadline:
            if words in self.log_path.read_text(errors="replace"):
                return True
            if self.process.poll() is not None:
                return words in self.log_path.read_text(errors="replace")
            time.sleep(0.1)
        return False

    def stop(self):
        if self.process.poll() is None:
            self.process.kill()
            self.process.wait()
        self.log.close()


def start_side(
    args, pair, role, relay=None, ticks=None, frames=3000, steps=None, headless=True,
    password=None, launches=1, give_orders=False, seed=None, crusades=False, changes=(), battle=None,
):
    """Starts one side of a pair; the relay is left to the caller.

    steps are pressed after those that ask for the battle.
    """
    number = ROLES.index(role)
    binds = places(pair, max(2, number + 1))
    folder = Path(args.work) / pair / role
    folder.mkdir(parents=True, exist_ok=True)
    if pair == "live":
        # Both players use the lamp for chat and have seen its first-press hint.
        prefs = native_offline.ensure(folder / "preferences.conf")
        with prefs.open("a", encoding="utf-8") as stream:
            stream.write('"Boneyards\\\\BYHelp_BattleRoom" "1"\n')
    fields = None
    if relay is not None:
        fields = overlay_check.overlay_fields(relay.port, *overlay_check.SIDES[number])
    address = overlay_check.HOST_OVERLAY if relay is not None else binds[0]
    replay = folder / f"{role}.replay"
    name = name_of(pair, role)
    text = replay_text(role, address, fields, password, launches, changes, crusades, name)
    if pair == "live":
        text += f"member 1 {HALL} 13 3 9 4 A Kirenna\n"
        if role == "join":
            text += f"said 1 {HALL} 11 <Eg91>hello\n"
    replay.write_text(text, encoding="utf-8")
    choices = [FOUR_PLAYERS] if pair == "four" else []
    steps = entry_steps(role, name, PASSWORD, crusades, choices) | (steps or {})
    return Side(
        args, role, folder, replay, binds[number], ticks, frames, steps, headless, give_orders, seed,
        battle=battle,
    )


def relay_forwards_ok(relay, players=2):
    counts = overlay_check.forward_counts(relay.forwards) if relay and relay.forwards else None
    print("relay forwards: %s" % (relay.forwards if relay else "none"), flush=True)
    return (
        counts is not None
        and all(counts.get(overlay, 0) > 0 for overlay, _key, _id in overlay_check.SIDES[:players])
    )


def score_lines(text):
    """The score-report requests this side's replay recorded."""
    return [line for line in text.splitlines() if line.startswith(SCORE_PREFIX)]


def told_of_start(role, text, settings, launches=1, players=PLAYERS_TOLD):
    """Whether the host told the service of the battle, itself first, and a guest did not."""
    told = START.findall(text)
    if role != "host":
        return not told
    each = len(players) + 1
    ids = set()
    for at in range(0, len(told), each):
        if told[at] != settings:
            print(f"settings {told[at]}", flush=True)
            return False
        for player, line in zip(players, told[at + 1:at + each]):
            match = PLAYER_INFO.fullmatch(line)
            if match is None or match[1] != settings_gathering(settings) or match[3] != player:
                print(f"player {line}", flush=True)
                return False
            ids.add(match[2])
    return len(told) == each * launches and len(ids) == each * launches - launches


def settings_gathering(settings):
    """The gathering a line of settings names, in base 16."""
    return re.search(r"<U:area_id=([0-9a-f]+)>", settings)[1]


def left_battles(text, launches=1, gathering=HALL):
    """Whether this side told the service it left each launched battle, once."""
    told = [line for line in text.splitlines() if line.startswith(LEFT_PREFIX)]
    return told == [LEFT_PREFIX + LEFT_BATTLE % (gathering, GAME_ID)] * launches


def in_the_war_room(text):
    """Whether a player who returned from a battle stands in the War Room, still signed in."""
    after = text.partition(RETURNED)[2]
    return WAR_CONSOLE_SCREEN in after and MAIN_MENU not in after


def report(label, role, code, text, good):
    lines = text.splitlines()
    shown = [
        line for line in lines
        if any(
            word in line
            for word in ("War Room", "war room", "Multiplayer screen", "Kingdoms game",
                         "Kingdoms room", "Ticks run", "Network battle")
        )
    ]
    # Keep the winner's reports, Proceed and return in the order the game logged them.
    page = SCORES.search(text) if label in ("gone", "hostgone") else None
    summary = text[page.start():].splitlines() if page else shown[-6:] + score_lines(text)
    for line in summary:
        print("[%s %s] %s" % (label, role, line), flush=True)
    if not good:
        for line in lines[-8:]:
            print("[%s %s tail] %s" % (label, role, line), flush=True)
    print("%s %s: exit %s, %s" % (label, role, code, "ok" if good else "FAILED"), flush=True)
    return good


def in_order(text, *words):
    """Whether the words are all in the text, each after the one before."""
    at = 0
    for word in words:
        at = text.find(word, at)
        if at < 0:
            return False
        at += len(word)
    return True


def no_direct_packets(text):
    direct = DIRECT.findall(text)
    return bool(direct) and all(value == "0" for value in direct)


def judge(pair, side, code, text, checks):
    """Prints each failed check and the side's lines; True when all held."""
    failed = [name for name, held in checks.items() if not held]
    if failed:
        print("[%s %s] failed: %s" % (pair, side, "; ".join(failed)), flush=True)
    return report(pair, side, code, text, not failed)


def entered_in_order(role, text):
    """Checks that a player met the others from the Crusades, where the host asked for the battle."""
    return {"in the Crusades": in_order(text, CRUSADES_SCREEN, *dialogues(role, True), BATTLE_ROOM)}


def dialogues(role, crusades=False):
    """The screens a player asks for a battle in, in order."""
    if role == "host":
        kind = "meta" if crusades else ""
        return [f"Multiplayer screen by{kind}warconsole", f"Multiplayer screen by{kind}battlehostdialogue"]
    return ["Multiplayer screen bybattleformingdialogue", "Multiplayer screen oa_by_battle_password"]


def asked_for(role, text, crusades=False, launches=1, players=2, name=None):
    """Checks that the War Room's dialogues logged the player in and asked for the battle."""
    asked = BATTLE_REQUESTED.findall(text)
    request = (f"{hall(crusades):x}", BATTLE_NAME, PASSWORD, str(players))
    return {
        "logged in on the console": f"War Room: login received for {name or PLAYERS[role][0]}.\n" in text,
        "asked in the dialogues": in_order(text, *dialogues(role, crusades) * launches),
        "the dialogue's request": asked == ([request] * launches if role == "host" else []),
    }


def play_ticks(args, pair, overlay, launches, limit="<I:maxunits=250>", units=250, games=None):
    """Check both rooms, the loaded matches and the host's report through tick 300.

    games gives a side a game folder of its own, by its role.
    """
    rules = ROOM_RULES % (units, 0, 0)
    settings = SETTINGS % (HALL, units, 0, 1)
    relay = overlay_check.Relay(args.relay) if overlay else None
    sides = []
    try:
        for role in ("host", "join"):
            # The player comes back to the people of the gathering.
            again = {SECOND_FRAME: click(*BATTLES)} | ask_steps(role, SECOND_FRAME + ANSWER)
            steps = again if launches > 1 else None
            # Give the two players different local ceilings.
            prefs = native_offline.ensure(Path(args.work) / pair / role / "preferences.conf")
            with prefs.open("a", encoding="utf-8") as stream:
                ceiling = 150 if role == "host" else 100
                stream.write(f'"open-annihilation.unit-limit" "{ceiling}"\n')
            config = argparse.Namespace(**vars(args))
            if games:
                config.game_dir = str(games[role])
            sides.append(start_side(
                config, pair, role, relay, 300, SECOND_FRAMES if launches > 1 else 3000, steps,
                launches=launches, changes=(("<I:maxunits=250>", limit),),
            ))
        deadline = time.monotonic() + args.timeout
        results = [(side, *side.wait(deadline)) for side in sides]
    finally:
        for side in sides:
            side.stop()
        if relay is not None:
            relay.stop()
    ok = relay_forwards_ok(relay) if overlay else True
    for side, code, text in results:
        played = re.findall(r"^Kingdoms battle rules .* units (\d+)$", text, re.M)
        print(f"{pair} {side.role}: units in play {played}", flush=True)
        checks = {
            "exit 0": code == 0,
            "online battle room": text.count(BATTLE_ROOM) >= launches,
            "passed": text.count(PASSED) == launches,
            "returned": text.count(RETURNED) == launches,
            "tick 300": len(TICKS.findall(text)) >= launches,
            "the launch's map": ROOM_MAP in text,
            "no score report": not score_lines(text),
            "the launch's rules": text.count(rules) == launches,
            "units in play": played == [str(units)] * launches,
            "the battles left": left_battles(text, launches),
        } | asked_for(side.role, text, launches=launches)
        checks["the battle's start"] = told_of_start(side.role, text, settings, launches)
        if side.role == "join":
            checks["the host's game"] = re.search(SESSION % MAP, text, re.M) is not None
        if overlay:
            checks["no direct packets"] = no_direct_packets(text)
        if games:
            asked = f"Kingdoms asked the host for MAPS\\{MAP}.KMP\n" in text
            checks["only the guest asked for the map"] = asked == (side.role == "join")
        ok = judge(pair, side.role, code, text, checks) and ok
    return ok


def play_overlay(args):
    return play_ticks(args, "overlay", True, 1)


def play_guest_map(args):
    """The guest has every file but the launch's map, which comes from the host over the relay."""
    pair = "guest-map"
    games = {
        "host": linked_game(Path(args.work) / pair / "host-game", PACKAGE),
        "join": linked_game(Path(args.work) / pair / "join-game"),
    }
    return play_ticks(args, pair, True, 1, games=games)


def play_plain(args):
    return play_ticks(args, "plain", False, 2)


# A territory's battle of four on a map with a start for each.
FOUR = (
    ("<I:playerlimit=2>", f"<I:playerlimit={len(ROLES)}>"),
    ("adamantine gate", MAP_OF_FOUR),
)
# The side each of the four fights for, and what the service adds to the launch
# of that side: a letter for the side, its team, and the kingdoms of both sides.
SIDES_OF_FOUR = {"host": "H", "join": "T", "third": "H", "fourth": "T"}
TEAMS = {"H": 1, "T": 2}
FOUR_KINGDOMS = "<S:map_races_allowed=HAHVHZTTTVTZ>"
OWN_TEAM_LINE = re.compile(r"^Kingdoms room own team (\d+)$", re.M)
ALLIED = re.compile(r"^(\w+) is allied with (\w+)$", re.M)
UNIT_DIGEST = re.compile(r"^Unit digest ([0-9a-f]+ of \d+ units at tick 300)\.$", re.M)


def four_changes(role):
    """What the launch of one of the four says that the recorded one does not."""
    side = SIDES_OF_FOUR[role]
    recorded = "A" if role == "host" else "C"
    return (*FOUR, (f"<S:allegiance={recorded}><I:team=0>",
                    f"<S:allegiance={side}><I:team={TEAMS[side]}>{FOUR_KINGDOMS}"))


# The host's room stays open for as many frames as the last player takes to reach it.
FOUR_FRAMES = 12000


def play_four(args):
    """A territory's battle of four over one relay, each player to tick 300."""
    relay = overlay_check.Relay(args.relay, overlay_check.SIDES)
    sides = []
    try:
        for role in ROLES:
            sides.append(start_side(
                args, "four", role, relay, 300, frames=FOUR_FRAMES, crusades=True,
                changes=four_changes(role),
            ))
        deadline = time.monotonic() + args.timeout
        results = [(side, *side.wait(deadline)) for side in sides]
    finally:
        for side in sides:
            side.stop()
        relay.stop()
    ok = relay_forwards_ok(relay, len(ROLES))
    # Each player and the one other of the same side, by name.
    allies = sorted(
        (PLAYERS[one][0], PLAYERS[other][0]) for one in ROLES for other in ROLES
        if one != other and SIDES_OF_FOUR[one] == SIDES_OF_FOUR[other]
    )
    digests = [UNIT_DIGEST.findall(text) for _side, _code, text in results]
    print(f"four: {digests}", flush=True)
    for side, code, text in results:
        # A room says its players and its rules again as each player arrives;
        # the battle is played under the last.
        rooms, rules = ROOM.findall(text), RULES.findall(text)
        checks = {
            "exit 0": code == 0,
            "passed and returned": in_order(text, BATTLE_ROOM, RETURNED, PASSED),
            "tick 300": len(TICKS.findall(text)) == 1,
            "four in the room": rooms[-1:] == [(MAP_OF_FOUR, str(len(ROLES)))],
            "the launch's rules": rules[-1:] == [CRUSADES_ROOM_RULES],
            # The room counts its teams from 0.
            "the launch's team": OWN_TEAM_LINE.findall(text)[-1:]
            == [str(TEAMS[SIDES_OF_FOUR[side.role]] - 1)],
            "allied with its own side only": sorted(ALLIED.findall(text)) == allies,
            "the same units as the others": len(digests[0]) == 1
            and all(found == digests[0] for found in digests),
            "no direct packets": no_direct_packets(text),
            "no score report": not score_lines(text),
        } | entered_in_order(side.role, text) | asked_for(side.role, text, True, players=len(ROLES))
        if side.role != "host":
            checks["the host's game"] = re.search(SESSION % MAP_OF_FOUR, text, re.M) is not None
        ok = judge("four", side.role, code, text, checks) and ok
    return ok


def leave_steps(frame):
    """The presses that leave a battle by its menu, from a frame on."""
    # The network game's exit menu puts Main Menu 45 columns right of the
    # single-player one.
    leave = leave_battle()
    leave[2] = click(301, 200)
    return {frame + 10 * step: events for step, events in enumerate(leave)}


def room_actions(args, pair, actions, relay=None, **options):
    """Drive both rooms through their endpoints, stopping only after each has returned."""
    deadline = time.monotonic() + args.timeout
    with ExitStack() as cleanup:
        sides, players = [], []
        for role in ("host", "join"):
            side = start_side(args, pair, role, relay, frames=None, headless=False, **options)
            cleanup.callback(side.stop)
            sides.append(side)
        try:
            for side in sides:
                if not side.wait_for(BATTLE_ROOM, deadline):
                    raise Failure(f"{side.role} did not reach the battle room")
                players.append(Player(cleanup.enter_context(closing(connect(side))), side))
            actions(*players, deadline)
            if pair != "emptied":
                host, guest = players
                guest.click(*READY)
                if not host.game.wait_for(ROOM_MAP, deadline):
                    raise Failure("the host never saw the ready seats")
                host.click(*PLAY)
                for player in players:
                    player.until("first tick report", lambda s: s["screen"] == "battle"
                                 and s["tick"] >= REPORTED, deadline - time.monotonic())
                leaving = list(leave_steps(0).values())
                if pair == "locked":
                    leaving.insert(1, click(*CONTROL))
                for events in leaving:
                    for player in players:
                        player.client.ask("input", events=events)
            for player in players:
                if not player.game.wait_for(LEFT_ROOM if pair == "emptied" else PASSED, deadline):
                    raise Failure(f"{player.game.role} never returned")
                player.until("War Room", lambda s: s["screen"] in ("bywarconsole", "bymetawarconsole"),
                             deadline - time.monotonic())
                player.client.ask("quit")
        except (Failure, OSError) as error:
            print(f"[{pair}] {error}", flush=True)
            for side in sides:
                side.stop()
        return [(side, *side.wait(deadline)) for side in sides]


def play_live(args):
    """An overlay launch the players start, and leave by the battle menu."""
    def chat(host, guest, deadline):
        for player in (host, guest):
            player.click(366, 376)
        host.click(*CHAT)
        host.client.ask("input", events=type_line("hello"))
        for command in ("+w Kirenna secret", "+page Kirenna wait", "+whispers Kirenna secret", "+page Mor"):
            host.client.ask("input", events=[{"kind": "text", "text": command}] + type_keys("\r"))
        if not guest.game.wait_for(CHAT_LINE, deadline):
            raise Failure("the guest did not hear the greeting")

    relay = overlay_check.Relay(args.relay)
    try:
        results = room_actions(args, "live", chat, relay)
    finally:
        relay.stop()
    ok = relay_forwards_ok(relay)
    for side, code, text in results:
        ticks = [int(value) for value in BATTLE_TICK.findall(text)]
        started = BATTLE_TICK.search(text)
        pressed = HOST_PLAYED if side.role == "host" else GUEST_READY
        checks = {
            "exit 0": code == 0,
            "room, chat, own button, return": in_order(
                text, BATTLE_ROOM, CHAT_LINE, pressed, RETURNED, PASSED
            ),
            "only the greeting reaches the seats": [
                line for line in text.splitlines() if line.startswith("Kingdoms war room chat ")
            ] == [CHAT_LINE],
            "no battle before the button": started is not None
            and 0 <= text.find(pressed) < started.start(),
            "past tick 1": bool(ticks) and max(ticks) > 1,
            "War Room after the battle": WAR_ROOM in text[text.find(pressed):],
            "still signed in": in_the_war_room(text),
            "the battle left": left_battles(text),
            "no direct packets": no_direct_packets(text),
            "no score report": not score_lines(text),
        }
        ok = judge("live", side.role, code, text, checks) and ok
    return ok


def play_gathering(args):
    """Open Host while the gathering or the last public room is still on its way."""
    bind = places("gathering", 2)[0]
    ok = True
    for label, delay, crusades, retry in (
        ("entered", 48, False, False), ("waiting", 120, False, False),
        ("retry", 120, False, True), ("territory", 48, True, False),
    ):
        folder = Path(args.work) / "gathering" / label
        folder.mkdir(parents=True, exist_ok=True)
        replay = folder / "host.replay"
        replies = replay_text("host", bind, crusades=crusades).partition("answer host_game ")[0]
        row = "room 1 11 1 1 0 Great Hall" if crusades else "entered 1 11 0"
        if replies.count(row) != 1:
            raise SystemExit(f"expected one {row} in the host's replies")
        replay.write_text(replies.replace(row, f"delay {delay}\n{row}\ndelay 5"), encoding="utf-8")
        steps = entry_steps("host", PLAYERS["host"][0], PASSWORD, crusades)
        if crusades:
            steps = {
                frame + (96 if frame >= 112 else 0) + (72 if frame >= 136 else 0): events
                for frame, events in steps.items()
            }
        if retry:
            steps[300] = click(*OKAY)
        frames = 180 if label == "waiting" else 400
        side = Side(args, "host", folder, replay, bind, None, frames, steps, False, False, None)
        try:
            code, text = side.wait(time.monotonic() + args.timeout)
        finally:
            side.stop()
        expected = [] if label == "waiting" else [
            (f"{hall(crusades):x}", BATTLE_NAME, PASSWORD, "2")
        ]
        ok = judge(label, "host", code, text, {
            "exit 0": code == 0,
            "host dialogue": in_order(text, *dialogues("host", crusades)),
            "confirmed gathering": BATTLE_REQUESTED.findall(text) == expected,
            "request count": text.count("War Room: battle requested ") == len(expected),
        }) and ok
    return ok


def play_rehost(args):
    """Only the new room's greeting may be said, even with a draft in the old one."""
    steps = {
        200: typed("unfinished"), 215: click(*PREVIOUS), 260: click(*BATTLES),
        **ask_steps("host", 272),
        375: pad("start"), 385: type_line("hello"),
    }  # fmt: skip
    host = start_side(args, "rehost", "host", frames=400, steps=steps, headless=False, launches=2)
    code, text = host.wait(time.monotonic() + args.timeout)
    lines = [line for line in text.splitlines() if line.startswith("Kingdoms war room chat ")]
    # The replay enters with an external folder. Its first launch needs a full
    # read. A slow read shows the turning spinner, a quick one no dialog.
    first, _, again = text.partition("Multiplayer screen bybattlehostdialogue")[2].partition(HOSTED)
    spinner = "progress dialog: spinner"
    return judge("rehost", "host", code, text, {
        "exit 0": code == 0,
        **asked_for("host", text, launches=2),
        "hosted again": in_order(text, BATTLE_ROOM, LEFT_ROOM, HOSTED, BATTLE_ROOM, CHAT_LINE),
        "first check draws while reading": (
            "progress dialog: not shown" in first
            or in_order(first, "progress dialog: shown", spinner, spinner, "progress dialog: closed")
        ),
        "second launch needs no read": "progress dialog:" not in again,
        "only the greeting": lines == [CHAT_LINE],
    })  # fmt: skip


def play_idle(args):
    """A host that presses Play before its guest is ready starts nothing.

    The options are open, but the unit limit stays the service's.
    """
    presses = {860: click(*MORE_UNITS)} | {frame: click(*PLAY) for frame in range(900, 1500, 60)}
    unlocked = (("<I:lockOptions=1>", "<I:lockOptions=0>"),)
    sides = [
        start_side(args, "idle", role, frames=1800, steps=steps, headless=False, changes=unlocked)
        for role, steps in (("host", presses), ("join", None))
    ]
    deadline = time.monotonic() + args.timeout
    ok = True
    for side, code, text in [(side, *side.wait(deadline)) for side in sides]:
        ok = judge("idle", side.role, code, text, {
            "exit 0": code == 0,
            "online battle room": BATTLE_ROOM in text,
            "no button counted": HOST_PLAYED not in text and GUEST_READY not in text,
            "no battle": BATTLE_TICK.search(text) is None,
            "the unit limit's slider is out of use": "\nUnit limit " not in text,
            "no score report": not score_lines(text),
            # The guest may outlive its host, and then it leaves the room it was left in.
            "nobody left while both were there": left_battles(text.partition(HOST_GONE)[0], 0),
        }) and ok  # fmt: skip
    return ok


def play_leave(args):
    """A joiner that leaves while searching stays out of the room its host then opens."""
    began = time.monotonic()
    joiner = start_side(
        args, "leave", "join", frames=None, steps={LEAVE_FRAME: click(*BACK)}, headless=False
    )
    host = None
    try:
        left = joiner.wait_for(CANCELLED, began + args.timeout)
        seconds = time.monotonic() - began
        host = start_side(args, "leave", "host", frames=900, headless=False)
        deadline = time.monotonic() + args.timeout
        hosted = host.wait_for(HOSTED, deadline)
        hosted_while_joiner_ran = hosted and joiner.process.poll() is None
        host_code, host_text = host.wait(deadline)
        # It stays however long the host takes to open its room, and then ends.
        if hosted_while_joiner_ran:
            with closing(connect(joiner)) as client:
                client.ask("quit")
        code, text = joiner.wait(deadline)
    finally:
        joiner.stop()
        if host is not None:
            host.stop()
    print("[leave join] left %.1f s after its start" % seconds, flush=True)
    ok = judge("leave", "join", code, text, {
        "exit 0": code == 0,
        "left while searching": left and in_order(text, SEARCHING, CANCELLED),
        "left promptly": seconds < LEAVE_SECONDS,
        "stayed out of the room": BATTLE_ROOM not in text and ROOM_MAP not in text,
        "the battle left": left_battles(text),
        "no score report": not score_lines(text),
    })  # fmt: skip
    return judge("leave", "host", host_code, host_text, {
        "exit 0": host_code == 0,
        "hosted while the joiner ran": hosted_while_joiner_ran,
        "alone in the room": BATTLE_ROOM in host_text and ROOM_MAP not in host_text,
        "no score report": not score_lines(host_text),
    }) and ok  # fmt: skip


def play_emptied(args):
    """A joiner leaves the open battle room, and the host waits in it until it leaves too."""
    def leave(host, guest, deadline):
        guest.click(*PREVIOUS)
        if not host.game.wait_for(JOINER_GONE, deadline):
            raise Failure("the host did not see the guest leave")
        host.click(*PLAY)
        host.click(*CHAT)
        host.client.ask("input", events=type_line("hello"))
        if not host.game.wait_for(CHAT_LINE, deadline):
            raise Failure("the empty room did not show the greeting")
        host.click(*PREVIOUS)

    ok = True
    for side, code, text in room_actions(args, "emptied", leave):
        host = side.role == "host"
        # What the host does after the joiner has gone it can only do in the room.
        steps = (JOINER_GONE, CHAT_LINE) if host else ()
        after = text[text.find(LEFT_ROOM):] if LEFT_ROOM in text else ""
        ok = judge("emptied", side.role, code, text, {
            "exit 0": code == 0,
            "the room, then the War Room": in_order(text, BATTLE_ROOM, *steps, LEFT_ROOM),
            "left once": text.count(LEFT_ROOM) == 1,
            "not in the room again": BATTLE_ROOM not in after,
            "no battle": HOST_PLAYED not in text and BATTLE_TICK.search(text) is None,
            "no score report": not score_lines(text),
            "the battle left": left_battles(text),
        }) and ok  # fmt: skip
    return ok


def play_wrong(args):
    """A joiner with the wrong password is refused; its host is stopped."""
    host = start_side(args, "wrong", "host", frames=100000, headless=False)
    joiner = None
    try:
        # Windows Debug took 63.9 s to close the progress dialog before hosting.
        hosted = host.wait_for(HOSTED, time.monotonic() + args.timeout)
        joiner = start_side(args, "wrong", "join", frames=1500, password="wrongpass")
        code, text = joiner.wait(time.monotonic() + 120)
    finally:
        host.stop()
        if joiner is not None:
            joiner.stop()
    host_text = host.log_path.read_text(errors="replace")
    return judge("wrong", "join", code, text, {
        "hosted": hosted,
        "refused": "Wrong password for game" in text,
        "no room": BATTLE_ROOM not in text and ROOM_MAP not in host_text,
        "no battle": "Ticks run" not in text and PASSED not in text,
        "the battle left": left_battles(text),
        "no score report": not score_lines(text) and not score_lines(host_text),
    })  # fmt: skip


RESULT_TICKS = 6000
FINISH_WAIT = 120  # ticks a decided match plays on for before its result opens
VICTORY = re.compile(r"^Victory at tick (\d+)\.$", re.M)
DEFEAT = re.compile(r"^Defeat at tick (\d+)\.$", re.M)
ATTACK = re.compile(r"^ATTACK slot \d+ \S+ target slot \d+$", re.M)
SCORE_BODY = re.compile(
    r"^\{\[GameManager<U:area_id=([0-9a-f]+)><S:command=score_report><I:current_units=(-?\d+)>"
    r"<U:dpid=[0-9a-f]+><S:game_id=%s><I:kills=(-?\d+)><I:last=1><I:losses=(-?\d+)>"
    r"<I:mana_wasted=(-?\d+)><I:peak_units=(-?\d+)><I:score=(-?\d+)><I:total_mana=(-?\d+)>"
    r"<I:total_score=(-?\d+)><I:winner=([01])>\]\}$" % GAME_ID
)
# One monarch falls. The columns are SCORE_BODY's groups after the area:
# current units, kills, losses, mana wasted, peak units, score, total mana,
# total score, winner. None is a column the lockstep's arrival changes (the tick, the
# mana, and sometimes a second loss on the seat that died). "score" is the
# last tick played, FINISH_WAIT after the victory, divided by 30. The winner's total score is what the monarch it
# killed is worth, which the Crusades' own unit table raises. DirectPlay ids
# are not in these columns.
MONARCH, CRUSADES_MONARCH = 151, 350
WINNER_FIELDS = (1, 1, 0, None, 1, "score", None, MONARCH, 1)
CRUSADES_WINNER_FIELDS = (1, 1, 0, None, 1, "score", None, CRUSADES_MONARCH, 1)
OTHER_FIELDS = (0, 0, None, None, 1, None, None, 0, 0)


def fields_match(row, spec, score):
    """Whether one seat's captured columns equal the literals of this result."""
    for got, want in zip(row, spec):
        if want is None:
            continue
        if want == "score":
            if got != score:
                return False
        elif got != want:
            return False
    return True


def result_score(text, gathering):
    """(tick, request field tuples) from one side, or None when it did not win.

    The tuples are None when a request has another shape or another gathering.
    """
    found = VICTORY.search(text)
    if found is None:
        return None
    tick = int(found.group(1))
    rows = []
    for line in score_lines(text):
        body = line[len(SCORE_PREFIX):]
        match = SCORE_BODY.fullmatch(body)
        if match is None or int(match[1], 16) != gathering:
            return tick, None
        rows.append(tuple(int(value) for value in match.groups()[1:]))
    return tick, rows


def play_result(args, pair="result", crusades=False, hurry=False):
    """Plays a launched battle until one monarch falls. Only the winner reports.

    In the Crusades the battle is a territory's, played over the relay, as is
    one of players with names of their own.
    """
    # Each machine looks for the result every 30 ticks. Either can win, so
    # give both Escape before the tick following each look, including Victory.
    presses = [{"tick": tick + 1, "events": key((41, 27))}
               for tick in range(900, RESULT_TICKS, 30)] if hurry else None
    names = {role: name_of(pair, role) for role in ("host", "join")}
    relayed = crusades or pair in NAMES
    winner_fields = CRUSADES_WINNER_FIELDS if crusades else WINNER_FIELDS
    relay = overlay_check.Relay(args.relay) if relayed else None
    sides = []
    try:
        for role in ("host", "join"):
            sides.append(start_side(
                args, pair, role, relay, RESULT_TICKS, give_orders=True, seed=1,
                crusades=crusades, battle=presses,
            ))
        deadline = time.monotonic() + max(args.timeout, 240.0)
        results = [(side, *side.wait(deadline)) for side in sides]
    finally:
        for side in sides:
            side.stop()
        if relay is not None:
            relay.stop()
    parsed = []
    ok = relay_forwards_ok(relay) if relayed else True
    for side, code, text in results:
        victory = result_score(text, hall(crusades))
        parsed.append((side, code, text, victory))
        checks = {
            "exit 0": code == 0,
            "attack ordered": ATTACK.search(text) is not None,
            "returned": RETURNED in text and PASSED in text,
            "the launch's map": ROOM_MAP in text,
            "the battle left": left_battles(text, gathering=hall(crusades)),
        }
        if crusades:
            checks["the launch's rules"] = text.count(CRUSADES_ROOM_RULES) == 1
            checks |= entered_in_order(side.role, text)
        if relayed:
            checks["no direct packets"] = no_direct_packets(text)
        other = names["join" if side.role == "host" else "host"]
        seated = {seat: name for seat, name, _id in SEATED.findall(text)}
        checks["both names whole"] = seated == {"0": names[side.role], "1": other}
        checks["the battle's start"] = told_of_start(
            side.role, text, CRUSADES_SETTINGS if crusades else PLAIN_SETTINGS,
            players=list(names.values()),
        )
        checks |= asked_for(side.role, text, crusades, name=names[side.role])
        ok = judge(pair, side.role, code, text, checks) and ok
    winners = [item for item in parsed if item[3] is not None and item[3][1] is not None]
    losers = [item for item in parsed if VICTORY.search(item[2]) is None]
    if len(winners) != 1 or len(losers) != 1:
        print("[%s] expected one winner, whose score requests name the battle, and one loser" % pair,
              flush=True)  # fmt: skip
        return False
    _side, _code, winner_text, (tick, rows) = winners[0]
    loser = losers[0]
    expect_score = (tick if hurry else tick + FINISH_WAIT) // 30
    winner_rows = [row for row in rows if row[-1] == 1]
    other_rows = [row for row in rows if row[-1] == 0]
    pinned = (
        len(winner_rows) == 1
        and len(other_rows) == 1
        and fields_match(winner_rows[0], winner_fields, expect_score)
        and fields_match(other_rows[0], OTHER_FIELDS, expect_score)
    )
    if not pinned:
        print("[%s] played tick %s figures %s" % (pair, tick, rows), flush=True)
        print("[%s] winner literals %s" % (pair, winner_fields), flush=True)
        print("[%s] other literals %s" % (pair, OTHER_FIELDS), flush=True)
    ids = {int(number): name for _seat, name, number in SEATED.findall(winner_text)}
    ends = [SCORE_SEAT.search(line) for line in score_lines(winner_text)]
    winner_ok = judge(pair, winners[0][0].role, winners[0][1], winner_text, {
        "each player's own end": {ids.get(int(end[1], 16)): end[2] for end in ends if end}
        == {names[winners[0][0].role]: "1", names[loser[0].role]: "0"},
        "listed seats": len(rows) == 2,
        "one local winner": len(winner_rows) == 1 and len(other_rows) == 1,
        "winner score is the last tick": any(
            row[-1] == 1 and row[5] == expect_score for row in rows
        ),
        "the battle's figures": pinned,
        "Escape ended play at Victory": not hurry or
        f"Ticks run: {tick} of {RESULT_TICKS}." in winner_text.splitlines(),
    })
    loser_ok = judge(pair, loser[0].role, loser[1], loser[2], {
        "defeat": DEFEAT.search(loser[2]) is not None,
        "no score report": not score_lines(loser[2]),
    })
    return ok and winner_ok and loser_ok


def play_crusades(args):
    return play_result(args, "crusades", crusades=True)


PEER = re.compile(r"^Kingdoms local (\d+) remote (\d+)$", re.M)
SCORE_SEAT = re.compile(r"<U:dpid=([0-9a-f]+)>.*<I:last=1>.*<I:winner=([01])>")


# A player's row in the room: this side's own player has seat 0.
SEATED = re.compile(r"^Kingdoms seat (\d+) (.+) id (\d+)\b", re.M)

# The page of scores of a battle won, and its Ok.
SCORES = re.compile(r"^Opened guis/Victory[A-Z]*\.gui$", re.M)
SCORES_OK = (552, 432)
SCORES_CLOSED = "Opened the War Room."


def close_scores(pair, side, deadline):
    """Click once on the winner's page, then quit from the signed-in War Room."""
    # The battle ends in simulation ticks. The winner can still be playing at
    # the same frame number that showed the scores in another run.
    if not side.wait_for("Opened guis/Victory", deadline):
        raise Failure("the winner never opened the scores")
    with closing(connect(side)) as client:
        player = Player(client, side)
        page = player.screen()
        if not page["screen"].startswith("victory"):
            raise Failure(f"the scores did not stay open: {page}")
        answer = client.ask("input", expect_screen=page["screen"], events=click(*SCORES_OK))
        print(f"[{pair} {side.role}] {page['screen']} at frame {page['frame']}, "
              f"Ok consumed at frame {answer['consumed']['frame']}", flush=True)
        player.until(
            "War Room", lambda s: s["screen"] == "bywarconsole", deadline - time.monotonic()
        )
        client.ask("quit")


def play_gone(args, pair="gone", leaver="join"):
    """One player leaves a live battle; the other wins it, reports both seats and reads the scores."""
    starting = {
        "host": {frame: click(*PLAY) for frame in range(1500, 2000, 60)},
        "join": {1200: click(*READY)},
    }
    sides = []
    try:
        for role in ("host", "join"):
            ending = leave_steps(2400) if role == leaver else {}
            sides.append(start_side(
                args, pair, role, frames=3600 if role == leaver else None,
                steps=starting[role] | ending, headless=False,
            ))
        deadline = time.monotonic() + args.timeout
        reader = next(side for side in sides if side.role != leaver)
        try:
            close_scores(pair, reader, deadline)
            closed = True
        except (Failure, OSError) as error:
            print(f"[{pair} {reader.role}] {error}", flush=True)
            closed = False
            reader.stop()
        results = {side.role: side.wait(deadline) for side in sides}
    finally:
        for side in sides:
            side.stop()
    winner = reader.role
    pressed = {"host": HOST_PLAYED, "join": GUEST_READY}
    code, text = results[leaver]
    ok = judge(pair, leaver, code, text, {
        "exit 0": code == 0,
        "left the battle": in_order(text, pressed[leaver], RETURNED, PASSED),
        "still signed in": in_the_war_room(text),
        "no scores to read": SCORES.search(text) is None,
        "no score report": not score_lines(text),
        "the battle left": left_battles(text),
    })  # fmt: skip
    code, text = results[winner]
    ids = PEER.search(text)
    seats = [SCORE_SEAT.search(line) for line in score_lines(text)]
    named = sorted((int(seat[1], 16), seat[2]) for seat in seats if seat)
    page = SCORES.search(text)
    return judge(pair, winner, code, text, {
        "Ok closed the scores": closed and page is not None
        and in_order(text[page.start():], "Proceed", SCORES_CLOSED),
        "exit 0": code == 0,
        "played on and returned": in_order(text, pressed[winner], "Kingdoms dropped player", RETURNED),
        "both seats under the ids they played with": ids is not None
        and len(seats) == 2
        and named == sorted([(int(ids[1]), "1"), (int(ids[2]), "0")]),
        "the scores, then the War Room": page is not None
        and SCORES_CLOSED in text[page.start():]
        and in_order(text[page.start():], RETURNED, PASSED),
        "the service has the scores first": in_order(text, SCORE_PREFIX, SCORES_CLOSED, LEFT_PREFIX),
        "still signed in": in_the_war_room(text),
        "the battle left": left_battles(text),
    }) and ok  # fmt: skip


def play_hostgone(args):
    return play_gone(args, "hostgone", leaver="host")


# A player who hears of the closed game acts on it at once; one who does not waits out
# the timeout, which is over a minute.
CLOSED_WAIT = 20
BATTLE_ON = "Match phase: 3"  # both have loaded


def play_closed(args):
    """The joiner's game is closed in a battle over the relay, and the host hears it at once."""
    steps = {
        "host": {frame: click(*PLAY) for frame in range(1500, 2000, 60)},
        "join": {1200: click(*READY)},
    }
    relay = overlay_check.Relay(args.relay)
    sides = []
    try:
        for role in ("host", "join"):
            sides.append(start_side(
                args, "closed", role, relay, frames=None, steps=steps[role], headless=False,
            ))
        host, joiner = sides
        deadline = time.monotonic() + args.timeout
        playing = all(side.wait_for(BATTLE_ON, deadline) for side in sides)
        time.sleep(3)
        if os.name == "nt":
            # Terminating a program there kills it before it can say anything.
            with closing(connect(joiner)) as client:
                client.ask("quit")
        else:
            joiner.process.terminate()
        closed = time.monotonic()
        code, text = joiner.wait(closed + CLOSED_WAIT)
        heard = host.wait_for("Kingdoms dropped player", closed + CLOSED_WAIT)
        print(f"[closed host] heard after {time.monotonic() - closed:.1f} s", flush=True)
        host.stop()
    finally:
        for side in sides:
            side.stop()
        relay.stop()
    ok = judge("closed", "join", code, text, {"exit 0": code == 0, "in the battle": playing})
    told = host.log_path.read_text(errors="replace")
    return judge("closed", "host", 0, told, {"told at once": heard}) and ok


# The launch allows a player without a team, whose letters are pairs of a T
# and a kingdom's, Aramon and Zhon.
TWO_KINGDOMS = (("<I:playerlimit=2>", "<S:map_races_allowed=TATZ><I:playerlimit=2>"),)
VIEW_MAP, VIEW_MAP_OK = (141, 433), (500, 411)
OWN_SIDE, OWN_TEAM = (257, 70), (347, 70)
# Control in the battle menu, which is centred in the play area at 640x480.
CONTROL = (424, 205)
NO_TEAM = "Kingdoms room own team 4\n"
OWN_SEAT = re.compile(r"^Seat \d+ \(local, ([A-Z]+)\)", re.M)
BATTLE_MENU, EXIT_MENU = "F2Menu at ", "Exit menu at "


def play_locked(args):
    """A territory's battle whose room is locked, in which two kingdoms are allowed."""
    def choose(host, _guest, _deadline):
        host.click(*VIEW_MAP)
        host.reach("viewmap")
        host.click(*VIEW_MAP_OK)
        host.reach("bybattlemenumulti")
        host.click(*OWN_TEAM)
        host.click(*OWN_SIDE)

    results = room_actions(args, "locked", choose, crusades=True, changes=TWO_KINGDOMS)
    ok = True
    for side, code, text in results:
        checks = {
            "exit 0": code == 0,
            "the launch's rules": CRUSADES_ROOM_RULES in text,
            "Control does nothing and Exit leaves": in_order(
                text, BATTLE_ROOM, BATTLE_MENU, EXIT_MENU, RETURNED, PASSED
            ),
            "no score report": not score_lines(text),
        } | entered_in_order(side.role, text)
        if side.role == "host":
            checks["the map is only shown"] = in_order(
                text, BATTLE_ROOM, "Multiplayer screen viewmap", BATTLE_ROOM, HOST_PLAYED
            ) and "Multiplayer screen choosemap" not in text
            checks["no team"] = text.count("Kingdoms room own team ") == text.count(NO_TEAM) == 1
            checks["the refused kingdoms are passed over"] = OWN_SEAT.findall(text) == ["ZON"]
        ok = judge("locked", side.role, code, text, checks) and ok
    return ok


def play_without_map(args, crusades):
    """The host lacks the launch's package. Even after Ready, Play must wait."""
    pair = "land-map" if crusades else "room-map"
    host = argparse.Namespace(**vars(args))
    host.game_dir = str(linked_game(Path(args.work) / pair / "game"))
    presses = ANSWER_MESSAGE | {frame: click(*PLAY) for frame in range(1200, 1650, 60)}
    sides = []
    try:
        for config, role, steps in ((host, "host", presses), (args, "join", {1050: click(*READY)})):
            sides.append(start_side(
                config, pair, role, frames=1800, steps=steps, headless=False,
                crusades=crusades, changes=(("adamantine gate", MAP),),
            ))
        deadline = time.monotonic() + args.timeout
        results = [(side, *side.wait(deadline)) for side in sides]
    finally:
        for side in sides:
            side.stop()
    ok = True
    for side, code, text in results:
        checks = {
            "exit 0": code == 0,
            "both seated": BATTLE_ROOM in text and ROOM_MAP in text,
            "no start": HOST_PLAYED not in text and not START.search(text),
        }
        if side.role == "host":
            notices = re.findall(r"^Kingdoms room message: (.*)$", text, re.M)
            checks["map and remedy once"] = (
                len(notices) == 1 and "adamantine gate" in notices[0].lower()
                and "Copy again from" in notices[0]
            )
        else:
            checks["ready"] = GUEST_READY in text
        ok = judge(pair, side.role, code, text, checks) and ok
    return ok


PLAYS = {
    "land-map": lambda args: play_without_map(args, True),
    "room-map": lambda args: play_without_map(args, False),
    "guest-map": play_guest_map,
    "overlay": play_overlay, "plain": play_plain, "live": play_live,
    "idle": play_idle, "leave": play_leave, "wrong": play_wrong, "result": play_result,
    "hurry": lambda args: play_result(args, "hurry", hurry=True),
    "crusades-hurry": lambda args: play_result(args, "crusades-hurry", crusades=True, hurry=True),
    "names": lambda args: play_result(args, "names"),
    "names-turned": lambda args: play_result(args, "names-turned"),
    "gone": play_gone, "emptied": play_emptied, "rehost": play_rehost,
    "crusades": play_crusades, "locked": play_locked, "hostgone": play_hostgone,
    "closed": play_closed,
    "gathering": play_gathering,
    "unsigned": lambda args: play_ticks(args, "unsigned", False, 1, "<U:maxunits=12c>", 300),
    "missing": lambda args: play_ticks(args, "missing", False, 1, "", 250),
    "low": lambda args: play_ticks(args, "low", False, 1, "<I:maxunits=1>", 20),
    "high": lambda args: play_ticks(args, "high", False, 1, "<U:max_units=3e8>", 500),
    "both": lambda args: play_ticks(
        args, "both", False, 1, "<I:maxunits=250><U:max_units=c8>", 200
    ),
    "four": play_four,  # last, because it also takes the addresses of the pair after it
}  # fmt: skip
PAIRS = list(PLAYS)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--relay", required=True, help="the local relay executable")
    parser.add_argument("--work", required=True, help="directory the runs work in")
    parser.add_argument("--timeout", type=float, default=300.0, help="seconds each side may run")
    parser.add_argument(
        "--only", action="append", choices=PAIRS,
        help="run only this pair (repeatable); the whole check runs every pair",
    )
    args = parser.parse_args()
    chosen = args.only or PAIRS
    # A player kept from an earlier run is not told of the Crusades again.
    for pair in chosen:
        shutil.rmtree(Path(args.work) / pair, ignore_errors=True)
    # Both overlay pairs' routes are their own processes' and each relay has
    # its own port. Off Linux a pair shares one address, so as many play at
    # once as the build gave the check addresses.
    more = [place for place in os.environ.get("OA_KINGDOMS_MORE_ADDRESSES", "").split(",") if place]
    free, first, at_once = queue.SimpleQueue(), None, len(chosen)
    if not sys.platform.startswith("linux"):
        given = [*addresses(count=1), *more]
        for place in given:
            free.put(place)
        first, at_once = take_address, len(given)
    with concurrent.futures.ThreadPoolExecutor(
        at_once, initializer=first, initargs=(free,)
    ) as pool:
        runs = {pair: pool.submit(PLAYS[pair], args) for pair in chosen}
        held = {pair: run.result() for pair, run in runs.items()}
    print(
        NAME + ": " + ", ".join(f"{pair} {'ok' if ok else 'FAILED'}" for pair, ok in held.items()),
        flush=True,
    )
    return 0 if all(held.values()) else 1


if __name__ == "__main__":
    sys.exit(main())
