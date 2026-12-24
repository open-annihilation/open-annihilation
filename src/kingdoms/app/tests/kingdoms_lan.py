# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Two games, a host and a guest, entering one Kingdoms LAN battle from the menus.

Each game is a program of its own on the dummy drivers. It clicks through the
installed menus into the battle room (Play an Opponent, then Host Game and
Play, or Update, Join and Play). On Linux each game binds an address of its
own in 127.0.0.0/8, so a check runs beside anything else on the machine;
elsewhere both use 127.0.0.1. The native checks that need a menu-started
network match share this module.
"""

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


def addresses(pair=0, count=2):
    """The addresses of a host and its guests; each pair of games has its own on Linux.

    A match of more than two takes the addresses of the pairs after its own.
    """
    if not sys.platform.startswith("linux"):
        return ("127.0.0.1",) * count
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
        _opponent, update, join, _lamp = JOIN_BUTTONS
        steps = {
            2: click(*opponent), 5: click(*update), 30: type_keys("\tguest"), 60: click(*join),
        }  # fmt: skip
    if ready is not None and not host:
        return steps | {ready: click(*last_button)}
    first, last = (360 if line else 120, 3720) if ready is None else (ready, ready + 3600)
    typed = type_line(line) if line else []
    return steps | {
        frame: (typed if frame == first else []) + click(*last_button)
        for frame in range(first, last, 60 if host else 240)
    }


def script(path, buttons, battle=None):
    """Writes the menu clicks and any battle steps.

    buttons lists the points to click or the events to send, one entry per
    frame from frame 2, or maps each frame to its events.
    """
    if not isinstance(buttons, dict):
        buttons = {
            frame: button if isinstance(button, list) else click(*button) for frame, button in enumerate(buttons, 2)
        }
    steps = [{"frame": frame, "events": events} for frame, events in sorted(buttons.items())]
    events = {"steps": steps}
    if battle is not None:
        events["battle"] = battle
    path.write_text(json.dumps(events), encoding="utf-8")


def start(command, folder, name, buttons, arguments, environment, battle=None, frames=None, options=""):
    """Starts one game that clicks its menu buttons; its output goes to name.log.

    frames replaces the frame count, which otherwise ends with the menu clicks;
    options are further lines of the preferences file.
    """
    folder.mkdir(parents=True)
    preferences = folder / "preferences.conf"
    preferences.write_text(native_offline.preferences_text() + options, encoding="utf-8")
    events = folder / f"{name}.json"
    script(events, buttons, battle)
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


def wait_for_host(host, host_path):
    """Waits until the host is ready to answer a search."""
    deadline = time.monotonic() + 120
    while "Kingdoms host listening" not in text_of(host_path):
        if host.poll() is not None or time.monotonic() > deadline:
            host.kill()
            host.wait()
            fail("the host did not start listening", [host_path])
        time.sleep(0.05)


def play(command, scratch, arguments, battle=(None, None), computers=(), room=(None, None), pair=0):
    """Plays one menu-started match between a host and a guest to its end.

    arguments(folder, name) gives each game's arguments after its menu clicks.
    computers names the games, "host" and "join", that seat a computer player
    before they press Play: the guest's takes the third row, and the host's the
    fourth, or the third when the guest seats none.
    battle holds the host's and the guest's battle steps. room holds what each does in
    the battle room before its last button, one list of events for each frame. pair names
    the addresses, for matches played side by side.
    Returns the host's and the guest's output and their log paths; exits when
    a game does not start, does not finish or exits with an error.
    """
    host_address, guest_address = addresses(pair)
    host_folder = scratch / "host"
    host_buttons, join_buttons = (
        [
            *(click(x, y) for x, y in buttons[:-1]),
            *([click(*COMPUTER_ROWS[name if "join" in computers else "join"])] if name in computers else []),
            *(steps or []),
            click(*buttons[-1]),
        ]
        for name, buttons, steps in (("host", HOST_BUTTONS, room[0]), ("join", JOIN_BUTTONS, room[1]))
    )
    host, host_log, host_path = start(
        command, host_folder, "host", host_buttons, arguments(host_folder, "host"),
        {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": host_address}, battle[0],
    )  # fmt: skip
    wait_for_host(host, host_path)
    guest_folder = scratch / "join"
    guest, guest_log, guest_path = start(
        command, guest_folder, "join", join_buttons, arguments(guest_folder, "join"),
        {**DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": guest_address, "OA_KINGDOMS_JOIN_ADDRESS": host_address},
        battle[1],
    )  # fmt: skip
    logs = [host_path, guest_path]
    try:
        statuses = [process.wait(timeout=600) for process in (host, guest)]
    except subprocess.TimeoutExpired:
        for process in (host, guest):
            process.kill()
        fail("a game did not finish the match", logs)
    host_log.close()
    guest_log.close()
    if statuses != [0, 0]:
        fail(f"the games exited {statuses}", logs)
    return [path.read_text(errors="replace") for path in logs], logs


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
