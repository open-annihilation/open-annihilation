#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A host name typed or given on the Join screen reaches resolve().

The saved address in the preferences file stays 1.2.3.4. The first launch
types localhost. The second opens the same screen with
OA_KINGDOMS_JOIN_ADDRESS set to a longer name and presses Enter.
"""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline

SAVED = "1.2.3.4"
GIVEN = "open-annihilation.local"


def letter(ch):
    return {"kind": "key_down", "scancode": 4 + (ord(ch) - ord("a")), "keycode": ord(ch)}


def click(x, y):
    down = {"kind": "button_down", "x": x, "y": y, "button": "left"}
    up = {"kind": "button_up", "x": x, "y": y, "button": "left"}
    return [down, up]


def steps_for(keys):
    events = []
    events.append([{"kind": "pointer_move", "x": 518, "y": 300}])
    events.extend([[one] for one in click(518, 300)])
    events.append([{"kind": "pointer_move", "x": 128, "y": 420}])
    events.extend([[one] for one in click(128, 420)])
    events.extend([[letter(ch)] for ch in keys])
    events.append([{"kind": "key_down", "scancode": 40, "keycode": 13}])
    return {"steps": [{"frame": index + 5, "events": item} for index, item in enumerate(events)]}


def preferences(path):
    path.write_text(
        native_offline.preferences_text() + '"GameOptions\\IPAddress" "' + SAVED + '"\n',
        encoding="utf-8",
    )


def launch(command, home, script, extra, options):
    environment = dict(os.environ, HOME=str(home))
    environment.pop("XDG_CONFIG_HOME", None)
    environment.pop("XDG_DATA_HOME", None)
    environment.pop("OA_KINGDOMS_JOIN_ADDRESS", None)
    for index, word in enumerate(options):
        if word == "--set" and index + 1 < len(options):
            name, _, value = options[index + 1].partition("=")
            environment[name] = value
        if word == "--unset" and index + 1 < len(options):
            environment.pop(options[index + 1], None)
    environment.update(extra)
    run = subprocess.run(
        [
            *command,
            "--preferences-file",
            str(home / "preferences.conf"),
            "--frames",
            "28",
            "--input-events",
            str(script),
        ],
        env=environment,
        capture_output=True,
        text=True,
        timeout=160,
        check=False,
    )
    return run


def require(text, needles, label):
    missing = [needle for needle in needles if needle not in text]
    if missing:
        sys.exit(label + " missing " + ", ".join(missing) + "\n" + text)


def main(argv):
    args = list(argv)
    if "--" not in args or "--home" not in args:
        sys.exit("pass --home and the game after --")
    home = Path(args[args.index("--home") + 1])
    options = args[: args.index("--")]
    command = args[args.index("--") + 1 :]
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    prefs = home / "preferences.conf"
    preferences(prefs)
    typed = home / "typed.json"
    typed.write_text(json.dumps(steps_for("localhost")), encoding="utf-8")
    given = home / "given.json"
    given.write_text(json.dumps(steps_for("")), encoding="utf-8")
    first = launch(command, home, typed, {}, options)
    if first.returncode:
        sys.exit(f"typed join exited {first.returncode}\n{first.stdout}\n{first.stderr}")
    require(
        first.stdout,
        ["Kingdoms join localhost", "Multiplayer screen entertcpipaddress"],
        "typed join",
    )
    if not any(
        needle in first.stdout
        for needle in ("Could not search", "Could not open", "Multiplayer screen searchmessage")
    ):
        sys.exit("typed join did not reach a connection attempt\n" + first.stdout)
    second = launch(command, home, given, {"OA_KINGDOMS_JOIN_ADDRESS": GIVEN}, options)
    if second.returncode:
        sys.exit(f"given join exited {second.returncode}\n{second.stdout}\n{second.stderr}")
    require(
        second.stdout,
        ["Kingdoms join " + GIVEN, "Multiplayer screen entertcpipaddress"],
        "given join",
    )
    if (
        "TCPIP_ADDRESS_MALFORMED" not in second.stdout
        and "malformed" not in second.stdout
        and "searchmessage" not in second.stdout
    ):
        sys.exit("given join did not reach resolve\n" + second.stdout)
    stored = prefs.read_text(encoding="utf-8")
    if SAVED not in stored or GIVEN in stored or "localhost" in stored:
        sys.exit("preferences address changed:\n" + stored)
    print("Kingdoms join: localhost and " + GIVEN + " reach resolve; saved address stays " + SAVED)


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except subprocess.TimeoutExpired as error:
        sys.exit(f"the game did not exit: {error}")
