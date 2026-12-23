#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""One live War Room battle between two engine copies on a running service.

Skips when OA_BY_LIVE_SERVER, OA_BY_USER, OA_BY_PASSWORD, OA_BY_JOIN_USER or
OA_BY_JOIN_PASSWORD is unset. A set account and a silent service is a failure.
Both players press through the War Room's dialogues as a person does. The host
logs in and hosts a locked battle. Once the service has launched it, the
joiner logs in, opens the first battle listed and gives the battle's password,
so the service should list no other battle; a joiner launched into another one
is stopped at once. The host says a line in the battle room, the joiner makes
ready and the host presses Play. The joiner leaves the battle by its menu, the
host wins and hands over the score reports, and both leave the War Room.

Neither account password is written to a log or this process's output. The
input script that types it is readable by its owner only, and is removed as
soon as the game has read it.
"""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[6]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "src" / "kingdoms" / "app" / "tests"))

import check_native_warroom_launch as launch  # noqa: E402
from battle_steps import click, key  # noqa: E402
from kingdoms_lan import addresses, type_keys  # noqa: E402

SKIP = 77
# Frames at the player's pace, sixty to a hundred a second. An answer of the
# service's may take the first of these.
ANSWER = 300
# The joiner starts when the host's battle is launched, so the host's frames
# run about 2300 ahead of the joiner's.
READY, LEAVE_BATTLE, JOIN_LEAVES = 2800, 6000, 7500
# Over the relay the host may only learn that the joiner has left when its wait
# for a silent player ends, more than a minute later.
CHAT, PLAY, HOST_LEAVES = 4600, range(5400, 7200, 60), 17000
AFTER_LEAVING = 900
DOSSIER = "War Room: dossier loaded"
CLOSED = "War Room: session closed."
DISCONNECTED = "War Room: session disconnected."
RELAY_FAILED = "Transmision Relay Failure"
DIFFERS = "Kingdoms war room launch: game id differs"
HANDED = "Kingdoms war room launch: handed score reports"
LAUNCHED = re.compile(r"^Kingdoms war room launch: (?:host|join) session (\S+) address ", re.M)
LAUNCH_LINE = re.compile(r"^Kingdoms war room launch: (?:host|join) session \S+ address .+$", re.M)
UNIT_LIMIT = re.compile(r"^Kingdoms war room launch: unit limit .+$", re.M)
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


def start(args, role, server, bind, user, password, steps, frames):
    """Starts one side, and removes its input script once the game has read it."""
    folder = Path(args.work) / role
    steps = launch.entry_steps(role, user, password, wait=ANSWER) | steps
    side = launch.Side(
        args, role, folder, None, bind, None, frames, steps, False, False, None, server=server
    )
    try:
        side.wait_for(launch.WAR_ROOM, time.monotonic() + 120)
    finally:
        side.script.unlink(missing_ok=True)
    return side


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


def announce(host, joiner):
    """Prints the unit-limit spelling already in either log."""
    for side in (host, joiner):
        if side is None:
            continue
        try:
            text = read_log(side)
        except OSError:
            continue
        for pattern in (LAUNCH_LINE, UNIT_LIMIT):
            line = quote(text, pattern)
            if line:
                print(line)


def finished(text):
    """Whether this side printed its handed count and then the closed line."""
    return launch.in_order(text, HANDED, CLOSED)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--game", required=True)
    parser.add_argument("--work", required=True)
    parser.add_argument("--timeout", type=float, default=1200)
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
    host_address, guest_address = addresses(0)
    deadline = time.monotonic() + args.timeout
    host = joiner = None
    timed_out = False
    try:
        host = start(
            args, "host", server, host_address, os.environ["OA_BY_USER"],
            os.environ["OA_BY_PASSWORD"],
            {CHAT: click(*launch.CHAT), CHAT + 10: type_keys("live line\r")}
            | {frame: click(*launch.PLAY) for frame in PLAY}
            | {HOST_LEAVES: key(*launch.ESCAPE)},
            HOST_LEAVES + AFTER_LEAVING,
        )
        if not host.wait_for(launch.HOSTED, min(deadline, time.monotonic() + 120)):
            announce(host, joiner)
            print("the service did not launch the host's battle")
            return 1
        joiner = start(
            args, "join", server, guest_address, os.environ["OA_BY_JOIN_USER"],
            os.environ["OA_BY_JOIN_PASSWORD"],
            {READY: click(*launch.READY), JOIN_LEAVES: key(*launch.ESCAPE)}
            | launch.leave_steps(LEAVE_BATTLE),
            JOIN_LEAVES + AFTER_LEAVING,
        )
        while time.monotonic() < deadline:
            host_text = read_log(host)
            join_text = read_log(joiner)
            if session(join_text) not in (None, session(host_text)):
                joiner.stop()
                announce(host, joiner)
                print("the first battle listed was not the host's")
                return 1
            if DIFFERS in host_text or DIFFERS in join_text:
                announce(host, joiner)
                print(DIFFERS)
                return 1
            if DISCONNECTED in host_text or DISCONNECTED in join_text:
                break
            if finished(host_text) and finished(join_text):
                break
            if host.process.poll() is not None and joiner.process.poll() is not None:
                break
            time.sleep(0.2)
        else:
            timed_out = True
        # Logout is a later frame than the score line. Give a finished side a
        # moment to exit once both closed lines are in.
        exit_deadline = min(deadline, time.monotonic() + 30)
        codes = {}
        for side in (host, joiner):
            remaining = max(0.0, exit_deadline - time.monotonic())
            try:
                codes[side.role] = side.process.wait(timeout=remaining)
            except subprocess.TimeoutExpired:
                codes[side.role] = None
        host_text = redact(read_log(host))
        join_text = redact(read_log(joiner))
    finally:
        if host is not None:
            host.stop()
        if joiner is not None:
            joiner.stop()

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
    if timed_out:
        print("closed line still absent after the time limit")
        return 1

    # A side that stopped before its logout finished did not lose a report.
    early = [
        side for side, text in (("host", host_text), ("join", join_text))
        if DISCONNECTED not in text and not finished(text)
    ]
    if early:
        print("ended early, before the closed line: %s" % " ".join(early))

    def side_checks(role, text, code):
        return launch.judge(role, role, code, text, {
            "exit 0": code == 0,
            "passed": launch.PASSED in text,
            "direct packets 0": launch.no_direct_packets(text),
            "no relay failure": RELAY_FAILED not in text,
            "no disconnect": DISCONNECTED not in text,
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
    if (DISCONNECTED in host_text or DISCONNECTED in join_text or
            not finished(host_text) or not finished(join_text)):
        print("a report was handed and the session did not close on that link")
        return 1
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
