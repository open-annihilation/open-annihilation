# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A host and its guests entering one Kingdoms LAN battle from the menus.

Each game is a program of its own on the dummy drivers. It clicks through the
installed menus into the battle room (Play an Opponent, then Host Game and
Play, or Update, Join and Play). On Linux each game binds an address of its
own in 127.0.0.0/8, so a check runs beside anything else on the machine;
elsewhere they share the one the build gave the check (OA_KINGDOMS_HOST_ADDRESSES),
or 127.0.0.1. The native checks that need a menu-started
network match share this module.
"""

from contextlib import contextmanager
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline

COMPUTER_ROWS = {"join": (138, 114), "host": (138, 136)}  # the third and the fourth row's name
HOST_BUTTONS = [(518, 300), (495, 435), (560, 430)]  # Play an Opponent, Host Game, Play
JOIN_BUTTONS = [(518, 300), (212, 389), (558, 430), (76, 72)]  # the same, Update, Join, the lamp
SEAT = re.compile(r"^Seat (\d+) \((local|remote|computer), ([A-Z]+)\), slots (\d+)-(\d+): (\S+) ", re.M)
DRIVERS = {"SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy", "SDL_RENDER_DRIVER": "software"}


HOLD = 900  # frames the first guest waits before it is ready, so the others can sit down
SPARE = HOLD + 400  # frames a ready guest has left while the others and the room are not


def addresses(pair=0, count=2):
    """The addresses of a host and its guests; each pair of games has its own on Linux.

    A match of more than two takes the addresses of the pairs after its own.
    Elsewhere all share the address the build gave the check, or 127.0.0.1.
    """
    if not sys.platform.startswith("linux"):
        return (os.environ.get("OA_KINGDOMS_BIND_ADDRESS", "127.0.0.1"),) * count
    pid, net = os.getpid(), 71 + 2 * pair
    low = f"{(pid >> 8) & 255}.{pid & 255}"
    return tuple(f"127.{net + game}.{low}" for game in range(count))


def click(x, y):
    """A pointer move to a point, then a press and release there."""
    return [{"kind": kind, "x": x, "y": y} for kind in ("pointer_move", "button_down", "button_up")]


def key(code, *kinds):
    """A key's press and release, or only the kinds named; its code is the scancode and the keycode."""
    scancode, keycode = code
    return [{"kind": kind, "scancode": scancode, "keycode": keycode}
            for kind in kinds or ("key_down", "key_up")]  # fmt: skip


def text_of(path):
    """What a game has printed so far."""
    return path.read_text(errors="replace")


def type_keys(text):
    """The key presses that type lower-case letters, spaces and full stops; a tab moves to the next field."""
    codes = {"\t": (43, 9), "\r": (40, 13), " ": (44, 32), ".": (55, 46)}
    pressed = [codes.get(letter, (ord(letter) - 93, ord(letter))) for letter in text]
    return [
        {"kind": kind, "scancode": scancode, "keycode": keycode}
        for scancode, keycode in pressed
        for kind in ("key_down", "key_up")
    ]


def type_line(text):
    """A line for a room's chat as a keyboard gives it: each key, then its text. The Enter key ends it."""
    typed = []
    for letter in text:
        down, up = type_keys(letter)
        typed += [down, {"kind": "text", "text": letter}, up]
    return typed + type_keys("\r")


def live_steps(host, line="", ready=None):
    """The steps that take a windowed game without --match-ticks into a battle.

    Such a game opens the full connection screens, which ask for the names. For
    a minute the host presses Play once a second, which counts once the guest is
    ready. The guest presses the lamp before its name every four seconds: a
    press counts once it is seated, and the next one would clear the lamp again.
    A guest given a line types it in the battle room before its first press,
    which then comes four seconds later, when it has been seated.

    A room of more than two waits for every guest: given ready, a frame, the
    host's presses start there and a guest presses its lamp once, at that frame,
    since a second press would clear it while another guest is not yet ready.
    """
    opponent, last_button = HOST_BUTTONS[0], (HOST_BUTTONS if host else JOIN_BUTTONS)[-1]
    if host:
        steps = {2: click(*opponent), 5: click(*HOST_BUTTONS[1]), 8: type_keys("\t\thost\tmatch\r")}
    else:
        # The harness types the name and presses Join when the search has returned.
        steps = {2: click(*opponent), 5: click(*JOIN_BUTTONS[1])}
    if ready is not None and not host:
        return steps | {ready: click(*last_button)}
    first, last = (360 if line else 120, 3720) if ready is None else (ready, ready + 3600)
    typed = type_line(line) if line else []
    return steps | {
        frame: (typed if frame == first else []) + click(*last_button)
        for frame in range(first, last, 60 if host else 240)
    }


def script(path, buttons, battle=None, past_end=False):
    """Writes the menu clicks and any battle steps.

    buttons lists the points to click or the events to send, one entry per
    frame from frame 2, or maps each frame to its events. With past_end the
    battle plays every tick asked for, though it is won before.
    """
    if not isinstance(buttons, dict):
        buttons = {
            frame: button if isinstance(button, list) else click(*button) for frame, button in enumerate(buttons, 2)
        }
    steps = [{"frame": frame, "events": events} for frame, events in sorted(buttons.items())]
    events = {"steps": steps}
    if battle is not None:
        events["battle"] = battle
    if past_end:
        events["play_past_end"] = True
    path.write_text(json.dumps(events), encoding="utf-8")


def start(command, folder, name, buttons, arguments, environment, battle=None, frames=None, options="",
          past_end=False):
    """Starts one game that clicks its menu buttons; its output goes to name.log.

    frames replaces the frame count, which otherwise ends with the menu clicks;
    options are further lines of the preferences file.
    """
    folder.mkdir(parents=True)
    preferences = folder / "preferences.conf"
    preferences.write_text(native_offline.preferences_text() + options, encoding="utf-8")
    events = folder / f"{name}.json"
    script(events, buttons, battle, past_end)
    log = (folder / f"{name}.log").open("w", encoding="utf-8")
    launched = [
        *command,
        "--preferences-file", str(preferences),
        "--frames", str(frames or len(buttons) + 2), "--input-events", str(events),
        *arguments,
    ]  # fmt: skip
    env = dict(os.environ, HOME=str(folder), **environment)
    env.pop("XDG_CONFIG_HOME", None)
    env.pop("XDG_DATA_HOME", None)
    process = subprocess.Popen(launched, env=env, stdout=log, stderr=subprocess.STDOUT, cwd=folder)
    return process, log, folder / f"{name}.log"


def recorded_presses(path):
    """The tick and the place of every button press a recording keeps of its own player."""
    data = path.read_bytes()
    at = int.from_bytes(data[6:8], "little")
    presses = []
    while at < len(data):
        kind, _direction, _zero, _ms, tick, size = struct.unpack_from("<BBHIII", data, at)
        at += 16
        if kind == 5 and data[at] == 1:
            presses.append((tick, *struct.unpack_from("<ii", data, at + 8)))
        at += size
    return presses


def fail(message, logs, lines=40):
    """Exits with the message and the last lines of each log."""
    tails = "\n".join(
        f"--- {path.name}\n" + "\n".join(path.read_text(errors="replace").splitlines()[-lines:])
        for path in logs
    )
    sys.exit(f"{message}\n{tails}")


def wait_for_line(game, path, line, problem):
    """Waits until a game has printed a line; without it the check ends with the problem."""
    deadline = time.monotonic() + 120
    while line not in text_of(path):
        if game.poll() is not None or time.monotonic() > deadline:
            game.kill()
            game.wait()
            fail(problem, [path])
        time.sleep(0.05)


def wait_for_host(host, host_path):
    """Waits until the host is ready to answer a search."""
    wait_for_line(host, host_path, "Kingdoms host listening", "the host did not start listening")


@contextmanager
def fixed_games(command, scratch, arguments, battle=(None, None), computers=(), room=(None, None),
                pair=0, *, guests=1, options="", past_end=False):
    """Starts a fixed-step battle and yields its processes and log paths, host first.

    arguments(folder, name) gives each game's arguments. The two entries of
    battle and room are the host's and the guests' steps during play and before
    the last room button. computers names the games that seat a computer, the
    host or the first guest ("join"). pair selects addresses for concurrent games.
    """
    names = ["host", "join", *(f"guest{i}" for i in range(1, guests))]
    places = addresses(pair, len(names))
    games, logs = [], []
    try:
        for number, (name, place) in enumerate(zip(names, places, strict=True)):
            guest = number != 0
            buttons = JOIN_BUTTONS if guest else HOST_BUTTONS
            presses = [click(*button) for button in buttons[:-1]]
            if name in computers:
                # The first computer takes row three. A second guest or its
                # own computer there moves the host's computer to row four.
                fourth = not guest and (guests == 2 or "join" in computers)
                presses.append(click(*COMPUTER_ROWS["host" if fourth else "join"]))
            presses.extend(room[guest] or [])
            if number == 1 and guests > 1:
                presses.extend([[]] * HOLD)
            presses.append(click(*buttons[-1]))
            environment = {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": place}
            if guest:
                environment["OA_KINGDOMS_JOIN_ADDRESS"] = places[0]
            folder = scratch / name
            frames = len(presses) + (SPARE if guest and guests > 1 else 2)
            process, log, path = start(
                command, folder, name, presses, arguments(folder, name), environment,
                battle[guest], frames=frames, options=options, past_end=past_end,
            )
            log.close()
            games.append(process)
            logs.append(path)
            if not guest:
                wait_for_host(process, path)
            if number == 1 and guests > 1:
                # The host starts once every guest in the room is ready, and the
                # first guest alone holds that back: it must sit there first.
                wait_for_line(process, path, "OA screen battlemenumulti", "the first guest did not sit down")
        yield games, logs
    finally:
        for game in games:
            if game.poll() is None:
                game.kill()
                game.wait()


def play(command, scratch, arguments, battle=(None, None), computers=(), room=(None, None), pair=0, *,
         guests=1, on_start=None, past_end=False):
    """Plays a fixed-step battle to its end and returns the games' output and log paths."""
    with fixed_games(command, scratch, arguments, battle, computers, room, pair, guests=guests,
                     past_end=past_end) as (games, logs):
        if on_start:
            on_start(games, logs)
        try:
            statuses = [game.wait(timeout=600) for game in games]
        except subprocess.TimeoutExpired:
            fail("a game did not finish the match", logs)
        if any(statuses):
            fail(f"the games exited {statuses}", logs)
        return [text_of(path) for path in logs], logs


def host_keys(player, title):
    """Fill in the host form and open the room."""
    return type_keys(f"\t\t{player}\t{title}\r")


def listen(command, folder, address, player, title):
    """Opens a named room through the menus and returns the listening game."""
    steps = {2: click(*HOST_BUTTONS[0]), 5: click(*HOST_BUTTONS[1]),
             8: host_keys(player, title)}
    process, log, path = start(command, folder, player, steps, [],
                               {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": address}, frames=36000)
    log.close()
    wait_for_host(process, path)
    return process
