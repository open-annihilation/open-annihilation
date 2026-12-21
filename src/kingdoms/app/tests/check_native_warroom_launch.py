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
  forward a data frame from each overlay.
- plain: the same over plain TCP/IP, with two launches in one run.
- live: an overlay launch the players start themselves. The host sends a
  chat line, the guest presses Ready, the host presses Play, and both
  leave the battle by the battle menu's Exit, then Main Menu.
- idle: the guest never makes ready, so the host's Play starts nothing and
  both stay in the room.
- leave: a joiner leaves the War Room while it looks for its host, promptly,
  and stays out when the host then opens the room.
- wrong: a joiner with the wrong password is refused.

The live, idle and leave pairs run at the player's pace on the dummy
drivers; the others run headless.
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
DIRECT = re.compile(r"^Kingdoms war room launch: direct packets (\d+)$", re.M)
TICKS = re.compile(r"^Ticks run: 300 of 300\.$", re.M)
ROOM_MAP = "Kingdoms room adamantine gate"
SESSION = re.compile(r"^Kingdoms game \d+ \S+ \d+ oa_host \d+ adamantine gate$", re.M)
BATTLE_TICK = re.compile(r"^(?:Network battle at tick |Tick )(\d+)", re.M)
ESCAPE = (27, 41)
PLAY = (560, 430)
READY = (76, 69)
CHAT = (150, 378)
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


def replay_text(role, address, fields=None, password=None, launches=1):
    """One side's online replies, naming this pair's address in the launches."""
    user_id, user = (11, "oa_host") if role == "host" else (12, "oa_joiner")
    text = (
        "progress 4 0 0 0\n"
        "progress 7 0 0 0\n"
        f"progress 8 0 {user_id} 0\n"
        "\n"
        "delay 2\n"
        "dossier USER_STATUS int 1\n"
        f"dossier LOGINNAME string {user}\n"
        "dossier ALLEGIANCE string A\n"
    ) + f"\ndelay 5\n{launch_line(role)}\n" * launches
    text = overlay_check.rewrite_launch(text, address, fields)
    if password is not None:
        text = text.replace(f"<S:password={PASSWORD}>", f"<S:password={password}>")
    return text


def side_command(args, role, folder, replay, ticks, frames, steps, headless):
    events = folder / "events.json"
    steps = {2: click(518, 300), 3: click(450, 43)} | (steps or {})
    events.write_text(
        json.dumps({"steps": [{"frame": f, "events": e} for f, e in sorted(steps.items())]}),
        encoding="utf-8",
    )
    command = [
        args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
        *(["--headless-check"] if headless else []), "--skip-intro", "--mute",
        "--boneyards-replay", str(replay),
        "--check-warroom-launch", role,
        "--check-warroom-game", GAME_ID,
        "--check-warroom-password", PASSWORD,
        "--frames", str(frames),
        "--input-events", str(events),
        "--preferences-file", str(native_offline.ensure(folder / "preferences.conf")),
    ]
    if ticks is not None:
        command += ["--match-ticks", str(ticks)]
    return command


class Side:
    def __init__(self, args, role, folder, replay, bind, ticks, frames, steps, headless):
        self.role = role
        folder.mkdir(parents=True, exist_ok=True)
        self.log_path = folder / f"{role}.log"
        self.log = self.log_path.open("w", encoding="utf-8")
        env = dict(
            os.environ, HOME=str(folder),
            SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software",
            OA_KINGDOMS_BIND_ADDRESS=bind,
        )
        self.process = subprocess.Popen(
            side_command(args, role, folder, replay, ticks, frames, steps, headless),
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
    password=None, launches=1,
):
    """Starts one side of a pair; the relay is left to the caller."""
    host_address, guest_address = addresses(PAIRS.index(pair))
    hosting = role == "host"
    folder = Path(args.work) / pair / role
    folder.mkdir(parents=True, exist_ok=True)
    fields = None
    if relay is not None:
        fields = overlay_check.overlay_fields(
            relay.port,
            overlay_check.HOST_OVERLAY if hosting else overlay_check.JOIN_OVERLAY,
            overlay_check.HOST_KEY if hosting else overlay_check.JOIN_KEY,
            "1" if hosting else "2",
        )
    address = overlay_check.HOST_OVERLAY if relay is not None else host_address
    replay = folder / f"{role}.replay"
    replay.write_text(replay_text(role, address, fields, password, launches), encoding="utf-8")
    bind = host_address if hosting else guest_address
    return Side(args, role, folder, replay, bind, ticks, frames, steps, headless)


def relay_forwards_ok(relay):
    counts = overlay_check.forward_counts(relay.forwards) if relay and relay.forwards else None
    print("relay forwards: %s" % (relay.forwards if relay else "none"), flush=True)
    return (
        counts is not None
        and counts.get(overlay_check.HOST_OVERLAY, 0) > 0
        and counts.get(overlay_check.JOIN_OVERLAY, 0) > 0
    )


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


def play_ticks(args, pair, overlay, launches):
    """Launches in one run, each played to tick 300."""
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
        }
        if side.role == "join":
            checks["the host's game"] = SESSION.search(text) is not None
        if overlay:
            checks["no direct packets"] = no_direct_packets(text)
        ok = judge(pair, side.role, code, text, checks) and ok
    return ok


def play_overlay(args):
    return play_ticks(args, "overlay", True, 1)


def play_plain(args):
    return play_ticks(args, "plain", False, 2)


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
    })  # fmt: skip
    return judge("leave", "host", host_code, host_text, {
        "exit 0": host_code == 0,
        "hosted while the joiner ran": hosted_while_joiner_ran,
        "nobody joined": BATTLE_ROOM not in host_text,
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
    })  # fmt: skip


PLAYS = {
    "overlay": play_overlay, "plain": play_plain, "live": play_live,
    "idle": play_idle, "leave": play_leave, "wrong": play_wrong,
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
