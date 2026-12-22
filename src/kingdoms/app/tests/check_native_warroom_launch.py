#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Plays War Room battles the launch reply starts, with two Kingdoms copies.

Each copy runs under its own online replay: it opens the War Room, logs in
from the replay, and asks to host or join the battle the replay then
launches. Each side binds an address of its own, and the pairs play at the
same time. Both players meet in the online battle room, whose panel each
side must name.

- overlay: a scripted match to tick 300. The launch names a relay on
  127.0.0.1 and overlay addresses 10.66.1.10 (host) and 10.66.1.11
  (joiner). Neither side may report a direct packet, and the relay must
  forward a data frame from each overlay. The match has no result, so
  neither side sends a final score report.
- plain: the same over plain TCP/IP, with two launches in one run, and no
  final score report from either launch.
- live: an overlay launch the players start themselves. The host sends a
  chat line, the guest presses Ready, the host presses Play, and both
  leave the battle by the battle menu's Exit, then Main Menu. Leaving
  sends no final score report.
- idle: the guest never makes ready, so the host's Play starts nothing and
  both stay in the room.
- leave: a joiner leaves the War Room while it looks for its host, promptly,
  and stays out when the host then opens the room.
- wrong: a joiner with the wrong password is refused.
- result: a launched battle played until one side wins. The winner's replay
  holds one score request per listed seat, and the loser's holds none.
- gone: the joiner leaves a live battle by the battle menu and the host plays
  on until it wins. The host's replay holds a request for each seat, the
  joiner's under the id it played with. The joiner's replay holds none.
- crusades: both players enter the Darien Crusades, and an overlay launch
  names a territory's battle: 250 units a player, a tournament and nobody
  watching. Both rooms must take these rules, and the battle is played until
  one side wins, with no direct packet. Each of the winner's score requests
  names the territory, and the loser sends none.
- locked: a territory's battle the players start themselves. Its launch
  locks the room and allows two of the kingdoms. The host's press on the map
  only shows it, a press on the team changes nothing, and one press on the
  kingdom passes over the two that are refused. In the battle a press on the
  menu's Control does nothing, and the host leaves by Exit. The running game
  greys Control in every battle, so this does not tell a tournament apart.
- four: a territory's battle of four. The host waits until all four have met
  in the room, and each plays to tick 300 under the launch's rules with no
  direct packet, over a relay that carries all four.

The live, idle, leave, gone and locked pairs run at the player's pace on the
dummy drivers; the others run headless.
"""

import argparse
import concurrent.futures
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import native_offline  # noqa: E402
import overlay_launch_check as overlay_check  # noqa: E402
from battle_steps import click, key, leave_battle  # noqa: E402
from kingdoms_lan import addresses, type_keys  # noqa: E402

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
SHARED_DATA = (
    Path(__file__).resolve().parents[4]
    / "src" / "boneyards" / "extension" / "tests" / "data"
)
PASSED = "Kingdoms war room launch: passed"
RETURNED = "Kingdoms war room launch: returned to the War Room"
WAR_ROOM = "Multiplayer screen byupdateconsole"
BATTLE_ROOM = "Multiplayer screen bybattlemenumulti"
SEARCHING = "Kingdoms war room launch: looking for the battle room"
HOSTED = "Kingdoms war room launch: the battle room is hosted"
CANCELLED = "Kingdoms war room launch: cancelled with the War Room"
GUEST_READY = "Kingdoms war room launch: the guest pressed Ready"
HOST_PLAYED = "Kingdoms war room launch: the host pressed Play"
CHAT_LINE = "Kingdoms war room chat oa_host: hello"
ROOM = re.compile(r"^Kingdoms room (.+) players (\d+)$", re.M)
RULES = re.compile(r"^Kingdoms room rules .+\n", re.M)
DIRECT = re.compile(r"^Kingdoms war room launch: direct packets (\d+)$", re.M)
SCORE_PREFIX = "Kingdoms war room launch: score report "
TICKS = re.compile(r"^Ticks run: 300 of 300\.$", re.M)
MAP = " adamantine gate"  # the package's file name starts with a space
MAP_OF_FOUR = "abnar's terrace"
ROOM_MAP = f"Kingdoms room {MAP}"
SESSION = r"^Kingdoms game \d+ \S+ \d+ oa_host \d+ %s$"
BATTLE_TICK = re.compile(r"^(?:Network battle at tick |Tick )(\d+)", re.M)
ESCAPE = (27, 41)
PLAY = (560, 430)
READY = (76, 69)
CHAT = (150, 378)
# The Ok of the box that tells a new player of the Crusades, then the Crusades
# button of the War Room console, and the frames they are pressed in.
TOLD_OK = (460, 235)
TOLD_OK_FRAME = 60
CRUSADES = (141, 432)
CRUSADES_FRAME = 70
CRUSADES_SCREEN = "Multiplayer screen bymetaconsole"
# The reply comes once both players are in the Crusades.
CRUSADES_DELAY = 200
CRUSADES_DATA = (
    Path(__file__).resolve().parents[4]
    / "src/boneyards/kingdoms/ui/screens/by-meta/tests/data/kingdoms_meta_console.replay"
)
# Geola's Inlet's chat area, which both players log in to: a launch is only for
# the area its battle was asked for in.
TERRITORY = 8195
BATTLE_REQUESTED = "War Room: battle requested {[GameManager<U:area_id=%x>" % TERRITORY
# The service writes an unsigned number in base 16: 250 units.
CRUSADES_RULES = "<I:game_type=4><U:max_units=fa>"
ROOM_RULES = "Kingdoms room rules units %d tournament %d watching %d\n"
CRUSADES_ROOM_RULES = ROOM_RULES % (250, 1, 0)
ENTER_CRUSADES = {TOLD_OK_FRAME: click(*TOLD_OK), CRUSADES_FRAME: click(*CRUSADES)}
LEAVE_FRAME = 600
# The box that tells a new player of the Crusades is closed well before that.
TOLD_FRAME = 500
# Frame 600 comes ten seconds in at the player's pace. A search that held
# each frame for a second would take minutes to reach it.
LEAVE_SECONDS = 45


def launch_line(role):
    """The answer to this side's battle request, from the shared launch check's replies.

    Kingdoms and Total Annihilation launches share the record; the
    Kingdoms check takes the recorded line and names this check's map and
    password in it, and the area the replay logs in to.
    """
    name = "bypacific_launch_host.replay" if role == "host" else "bypacific_launch_join.replay"
    request = "host_game" if role == "host" else "join_game"
    for line in (SHARED_DATA / name).read_text(encoding="utf-8").splitlines():
        if line.startswith("launch "):
            record = line.removeprefix("launch ")
            return f"answer {request} " + (
                record.replace("<U:area_id=709>", "<U:area_id=1>")
                .replace("Coast To Coast", "adamantine gate")
                .replace("LAUNCHCHECKPASS1", PASSWORD)
            )
    raise SystemExit(f"no launch record in {name}")


def entry_line():
    """The answer to entering the Crusades, from the meta console check's replies."""
    for line in CRUSADES_DATA.read_text(encoding="utf-8").splitlines():
        if line.startswith("crusades_reply ") and "command=metagame_enter_conf>" in line:
            return line
    raise SystemExit(f"no entry to the Crusades in {CRUSADES_DATA.name}")


def crusades_text(text):
    """The same replies for a player who enters the Crusades, whose launch is a territory's."""
    text = re.sub(r"^(progress 8 0 \d+) 0$", rf"\1 {TERRITORY}", text, count=1, flags=re.M)
    for old, new in (
        ("\ndelay 5\n", f"\ndelay 5\n{entry_line()}\n\ndelay {CRUSADES_DELAY}\n"),
        ("<U:area_id=1>", f"<U:area_id={TERRITORY:x}>"),
        ("<I:tournament=0>", "<I:tournament=1>" + CRUSADES_RULES),
    ):
        if text.count(old) != 1:
            raise SystemExit(f"the replay names {old!r} {text.count(old)} times")
        text = text.replace(old, new)
    return text


def replay_text(role, address, fields=None, password=None, launches=1, changes=()):
    """One side's online replies, naming this pair's address in the launches.

    changes are pairs of a field of the launch and what stands in its place.
    """
    user, user_id = PLAYERS[role]
    launch = launch_line(role)
    for old, new in changes:
        if launch.count(old) != 1:
            raise SystemExit(f"the launch names {old!r} {launch.count(old)} times")
        launch = launch.replace(old, new)
    text = (
        "progress 4 0 0 0\n"
        "progress 7 0 0 0\n"
        f"progress 8 0 {user_id} 0\n"
        "\n"
        "delay 2\n"
        "dossier USER_STATUS int 1\n"
        f"dossier LOGINNAME string {user}\n"
        "dossier ALLEGIANCE string A\n"
    ) + f"\ndelay 5\n{launch}\n" * launches
    text = overlay_check.rewrite_launch(text, address, fields)
    if password is not None:
        text = text.replace(f"<S:password={PASSWORD}>", f"<S:password={password}>")
    return text


def side_command(
    args, role, folder, replay, ticks, frames, steps, headless, give_orders=False, seed=None, *,
    server=None, game=None,
):
    """One side's command.

    server names a server list and then no replay is passed, even when
    replay is also set. game None keeps the recorded battle id; game ""
    leaves the id out.
    """
    events = folder / "events.json"
    steps = {2: click(518, 300), 3: click(450, 43)} | (steps or {})
    events.write_text(
        json.dumps({"steps": [{"frame": f, "events": e} for f, e in sorted(steps.items())]}),
        encoding="utf-8",
    )
    online = []
    if server is not None:
        online = ["--boneyards-server", str(server)]
    elif replay is not None:
        online = ["--boneyards-replay", str(replay)]
    if game is None:
        game_args = ["--check-warroom-game", GAME_ID]
    elif game != "":
        game_args = ["--check-warroom-game", str(game)]
    else:
        game_args = []
    command = [
        args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
        *(["--headless-check"] if headless else []), "--skip-intro", "--mute",
        *online,
        "--check-warroom-launch", "host" if role == "host" else "join",
        *game_args,
        "--check-warroom-password", PASSWORD,
        "--frames", str(frames),
        "--input-events", str(events),
        "--preferences-file", str(native_offline.ensure(folder / "preferences.conf")),
    ]
    if ticks is not None:
        command += ["--match-ticks", str(ticks)]
    if give_orders:
        command += ["--give-orders"]
    if seed is not None:
        command += ["--seed", str(seed)]
    return command


class Side:
    def __init__(
        self, args, role, folder, replay, bind, ticks, frames, steps, headless, give_orders, seed, *,
        server=None, game=None, environment=None,
    ):
        self.role = role
        folder.mkdir(parents=True, exist_ok=True)
        self.log_path = folder / f"{role}.log"
        self.log = self.log_path.open("w", encoding="utf-8")
        env = dict(
            os.environ, HOME=str(folder),
            SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software",
            OA_KINGDOMS_BIND_ADDRESS=bind,
        )
        if environment:
            env.update(environment)
        # The joiner's account is copied into OA_BY_USER before the process
        # starts. Neither game process is given the join names.
        env.pop("OA_BY_JOIN_USER", None)
        env.pop("OA_BY_JOIN_PASSWORD", None)
        self.process = subprocess.Popen(
            side_command(
                args, role, folder, replay, ticks, frames, steps, headless, give_orders, seed,
                server=server, game=game,
            ),
            cwd=folder, stdout=self.log, stderr=subprocess.STDOUT, env=env,
        )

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
    password=None, launches=1, give_orders=False, seed=None, crusades=False, changes=(),
):
    """Starts one side of a pair; the relay is left to the caller."""
    number = ROLES.index(role)
    binds = addresses(PAIRS.index(pair), max(2, number + 1))
    folder = Path(args.work) / pair / role
    folder.mkdir(parents=True, exist_ok=True)
    fields = None
    if relay is not None:
        fields = overlay_check.overlay_fields(relay.port, *overlay_check.SIDES[number])
    address = overlay_check.HOST_OVERLAY if relay is not None else binds[0]
    replay = folder / f"{role}.replay"
    text = replay_text(role, address, fields, password, launches, changes)
    replay.write_text(crusades_text(text) if crusades else text, encoding="utf-8")
    return Side(
        args, role, folder, replay, binds[number], ticks, frames, steps, headless, give_orders, seed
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
    for line in shown[-6:]:
        print("[%s %s] %s" % (label, role, line), flush=True)
    for line in score_lines(text):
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
    checks = {"in the Crusades": in_order(text, CRUSADES_SCREEN, BATTLE_ROOM)}
    if role == "host":
        checks["asked for in the territory"] = BATTLE_REQUESTED in text
    return checks


def play_ticks(args, pair, overlay, launches):
    """Launches in one run, each played to tick 300."""
    rules = ROOM_RULES % (200, 0, 0)
    relay = overlay_check.Relay(args.relay) if overlay else None
    sides = []
    try:
        for role in ("host", "join"):
            sides.append(start_side(args, pair, role, relay, 300, launches=launches))
        deadline = time.monotonic() + args.timeout
        results = [(side, *side.wait(deadline)) for side in sides]
    finally:
        for side in sides:
            side.stop()
        if relay is not None:
            relay.stop()
    ok = relay_forwards_ok(relay) if overlay else True
    for side, code, text in results:
        checks = {
            "exit 0": code == 0,
            "online battle room": text.count(BATTLE_ROOM) >= launches,
            "passed": text.count(PASSED) == launches,
            "returned": text.count(RETURNED) == launches,
            "tick 300": len(TICKS.findall(text)) >= launches,
            "the launch's map": ROOM_MAP in text,
            "no score report": not score_lines(text),
            "the launch's rules": text.count(rules) == launches,
        }
        if side.role == "join":
            checks["the host's game"] = re.search(SESSION % MAP, text, re.M) is not None
        if overlay:
            checks["no direct packets"] = no_direct_packets(text)
        ok = judge(pair, side.role, code, text, checks) and ok
    return ok


def play_overlay(args):
    return play_ticks(args, "overlay", True, 1)


def play_plain(args):
    return play_ticks(args, "plain", False, 2)


# A territory's battle of four on a map with a start for each.
FOUR = (
    ("<I:playerlimit=2>", f"<I:playerlimit={len(ROLES)}>"),
    ("adamantine gate", MAP_OF_FOUR),
)
# The host's room stays open for as many frames as the last player takes to reach it.
FOUR_FRAMES = 12000


def play_four(args):
    """A territory's battle of four over one relay, each player to tick 300."""
    relay = overlay_check.Relay(args.relay, overlay_check.SIDES)
    sides = []
    try:
        for role in ROLES:
            sides.append(start_side(
                args, "four", role, relay, 300, frames=FOUR_FRAMES, steps=ENTER_CRUSADES,
                crusades=True, changes=FOUR,
            ))
        deadline = time.monotonic() + args.timeout
        results = [(side, *side.wait(deadline)) for side in sides]
    finally:
        for side in sides:
            side.stop()
        relay.stop()
    ok = relay_forwards_ok(relay, len(ROLES))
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
            "no direct packets": no_direct_packets(text),
            "no score report": not score_lines(text),
        } | entered_in_order(side.role, text)
        if side.role != "host":
            checks["the host's game"] = re.search(SESSION % MAP_OF_FOUR, text, re.M) is not None
        ok = judge("four", side.role, code, text, checks) and ok
    return ok


def play_live(args):
    """An overlay launch the players start, and leave by the battle menu."""
    # The network game's exit menu puts Main Menu 45 columns right of the
    # single-player one.
    leave = leave_battle()
    leave[2] = click(301, 200)
    leaving = {2400 + 10 * step: events for step, events in enumerate(leave)}
    host_steps = {900: click(*CHAT), 910: type_keys("hello\r")}
    host_steps |= {frame: click(*PLAY) for frame in range(1500, 2000, 60)}
    relay = overlay_check.Relay(args.relay)
    sides = []
    try:
        for role, steps in (("host", host_steps), ("join", {1200: click(*READY)})):
            sides.append(
                start_side(
                    args, "live", role, relay, frames=3600, steps=steps | leaving, headless=False
                )
            )
        deadline = time.monotonic() + args.timeout
        results = [(side, *side.wait(deadline)) for side in sides]
    finally:
        for side in sides:
            side.stop()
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
            "no battle before the button": started is not None
            and 0 <= text.find(pressed) < started.start(),
            "past tick 1": bool(ticks) and max(ticks) > 1,
            "War Room after the battle": WAR_ROOM in text[text.find(pressed):],
            "no direct packets": no_direct_packets(text),
            "no score report": not score_lines(text),
        }
        ok = judge("live", side.role, code, text, checks) and ok
    return ok


def play_idle(args):
    """A host that presses Play before its guest is ready starts nothing."""
    presses = {frame: click(*PLAY) for frame in range(900, 1500, 60)}
    sides = [
        start_side(args, "idle", role, frames=1800, steps=steps, headless=False)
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
            "no score report": not score_lines(text),
        }) and ok  # fmt: skip
    return ok


def play_leave(args):
    """A joiner that leaves while searching stays out of the room its host then opens."""
    began = time.monotonic()
    joiner = start_side(
        args, "leave", "join", frames=2400, steps={TOLD_FRAME: key(*ESCAPE), LEAVE_FRAME: key(*ESCAPE)},
        headless=False
    )
    host = None
    try:
        left = joiner.wait_for(CANCELLED, began + 120)
        seconds = time.monotonic() - began
        host = start_side(args, "leave", "host", frames=900, headless=False)
        deadline = time.monotonic() + args.timeout
        hosted = host.wait_for(HOSTED, deadline)
        hosted_while_joiner_ran = hosted and joiner.process.poll() is None
        host_code, host_text = host.wait(deadline)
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
        "no score report": not score_lines(text),
    })  # fmt: skip
    return judge("leave", "host", host_code, host_text, {
        "exit 0": host_code == 0,
        "hosted while the joiner ran": hosted_while_joiner_ran,
        "nobody joined": BATTLE_ROOM not in host_text,
        "no score report": not score_lines(host_text),
    }) and ok  # fmt: skip


def play_wrong(args):
    """A joiner with the wrong password is refused; its host is stopped."""
    host = start_side(args, "wrong", "host", frames=100000, headless=False)
    joiner = None
    try:
        hosted = host.wait_for(HOSTED, time.monotonic() + 60)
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
        "no room": BATTLE_ROOM not in text and BATTLE_ROOM not in host_text,
        "no battle": "Ticks run" not in text and PASSED not in text,
        "no score report": not score_lines(text) and not score_lines(host_text),
    })  # fmt: skip


RESULT_TICKS = 6000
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
# victory tick divided by 30. The winner's total score is what the monarch it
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


def result_score(text, area):
    """(tick, request field tuples) from one side, or None when it did not win.

    The tuples are None when a request has another shape or another area.
    """
    found = VICTORY.search(text)
    if found is None:
        return None
    tick = int(found.group(1))
    rows = []
    for line in score_lines(text):
        body = line[len(SCORE_PREFIX):]
        match = SCORE_BODY.fullmatch(body)
        if match is None or int(match[1], 16) != area:
            return tick, None
        rows.append(tuple(int(value) for value in match.groups()[1:]))
    return tick, rows


def play_result(args, pair="result", crusades=False):
    """Plays a launched battle until one monarch falls. Only the winner reports.

    In the Crusades the battle is a territory's, played over the relay.
    """
    winner_fields = CRUSADES_WINNER_FIELDS if crusades else WINNER_FIELDS
    relay = overlay_check.Relay(args.relay) if crusades else None
    sides = []
    try:
        for role in ("host", "join"):
            sides.append(start_side(
                args, pair, role, relay, RESULT_TICKS, steps=ENTER_CRUSADES if crusades else None,
                give_orders=True, seed=1, crusades=crusades,
            ))
        deadline = time.monotonic() + max(args.timeout, 240.0)
        results = [(side, *side.wait(deadline)) for side in sides]
    finally:
        for side in sides:
            side.stop()
        if relay is not None:
            relay.stop()
    parsed = []
    ok = relay_forwards_ok(relay) if crusades else True
    for side, code, text in results:
        victory = result_score(text, TERRITORY if crusades else 1)
        parsed.append((side, code, text, victory))
        checks = {
            "exit 0": code == 0,
            "attack ordered": ATTACK.search(text) is not None,
            "returned": RETURNED in text and PASSED in text,
            "the launch's map": ROOM_MAP in text,
        }
        if crusades:
            checks["the launch's rules"] = text.count(CRUSADES_ROOM_RULES) == 1
            checks["no direct packets"] = no_direct_packets(text)
            checks |= entered_in_order(side.role, text)
        ok = judge(pair, side.role, code, text, checks) and ok
    winners = [item for item in parsed if item[3] is not None and item[3][1] is not None]
    losers = [item for item in parsed if VICTORY.search(item[2]) is None]
    if len(winners) != 1 or len(losers) != 1:
        print("[%s] expected one winner, whose score requests name the battle, and one loser" % pair,
              flush=True)  # fmt: skip
        return False
    _side, _code, winner_text, (tick, rows) = winners[0]
    loser = losers[0]
    expect_score = tick // 30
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
    winner_ok = judge(pair, winners[0][0].role, winners[0][1], winner_text, {
        "listed seats": len(rows) == 2,
        "one local winner": len(winner_rows) == 1 and len(other_rows) == 1,
        "winner score is the victory tick": any(
            row[-1] == 1 and row[5] == expect_score for row in rows
        ),
        "the battle's figures": pinned,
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


def play_gone(args):
    """The joiner leaves a live battle; the host wins it and reports both seats."""
    leave = leave_battle()
    leave[2] = click(301, 200)
    leaving = {2400 + 10 * step: events for step, events in enumerate(leave)}
    host_steps = {frame: click(*PLAY) for frame in range(1500, 2000, 60)}
    sides = []
    try:
        sides.append(start_side(args, "gone", "host", frames=5400, steps=host_steps, headless=False))
        sides.append(
            start_side(
                args, "gone", "join", frames=3600, steps={1200: click(*READY)} | leaving,
                headless=False,
            )
        )
        deadline = time.monotonic() + args.timeout
        results = [(side, *side.wait(deadline)) for side in sides]
    finally:
        for side in sides:
            side.stop()
    (host, host_code, host_text), (guest, guest_code, guest_text) = results
    ids = PEER.search(host_text)
    seats = [SCORE_SEAT.search(line) for line in score_lines(host_text)]
    named = sorted((int(seat[1], 16), seat[2]) for seat in seats if seat)
    ok = judge("gone", "join", guest_code, guest_text, {
        "exit 0": guest_code == 0,
        "left the battle": in_order(guest_text, GUEST_READY, RETURNED, PASSED),
        "no score report": not score_lines(guest_text),
    })  # fmt: skip
    return judge("gone", "host", host_code, host_text, {
        "exit 0": host_code == 0,
        "played on and returned": in_order(host_text, HOST_PLAYED, "Kingdoms dropped player", RETURNED),
        "both seats under the ids they played with": ids is not None
        and len(seats) == 2
        and named == sorted([(int(ids[1]), "1"), (int(ids[2]), "0")]),
    }) and ok  # fmt: skip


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
    menu, leave, main = leave_battle()[0], leave_battle()[1], click(301, 200)
    guest_steps = {1200: click(*READY)}
    host_steps = {
        900: click(*VIEW_MAP), 930: click(*VIEW_MAP_OK),
        960: click(*OWN_TEAM), 990: click(*OWN_SIDE),
    } | {frame: click(*PLAY) for frame in range(1500, 2000, 60)}  # fmt: skip
    leaving = {2400 + 10 * at: events for at, events in enumerate((menu, click(*CONTROL), leave, main))}
    sides = []
    try:
        for role, steps in (("host", host_steps), ("join", guest_steps)):
            sides.append(start_side(
                args, "locked", role, frames=3600, steps=ENTER_CRUSADES | steps | leaving,
                headless=False, crusades=True, changes=TWO_KINGDOMS,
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


PLAYS = {
    "overlay": play_overlay, "plain": play_plain, "live": play_live,
    "idle": play_idle, "leave": play_leave, "wrong": play_wrong, "result": play_result,
    "gone": play_gone,
    "crusades": play_crusades, "locked": play_locked,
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
    # Both overlay pairs' routes are their own processes' and each relay has
    # its own port. Off Linux every pair shares one address, so they take turns.
    at_once = len(chosen) if sys.platform.startswith("linux") else 1
    with concurrent.futures.ThreadPoolExecutor(at_once) as pool:
        runs = {pair: pool.submit(PLAYS[pair], args) for pair in chosen}
        held = {pair: run.result() for pair, run in runs.items()}
    print(
        NAME + ": " + ", ".join(f"{pair} {'ok' if ok else 'FAILED'}" for pair, ok in held.items()),
        flush=True,
    )
    return 0 if all(held.values()) else 1


if __name__ == "__main__":
    sys.exit(main())
