#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Open the Library's replays from Kingdoms' connection screen, as a player does.

The game runs without a window on its input file's clicks and prints what the open
screen shows (OA_NOTE_LIBRARY). The Recordings folder holds a game two players
recorded, one player's log from Core Prime, and a recording of a later version.
The replays list names the first by its map, its players and its length, the log by
its game and player, and says why the third cannot be watched.

Watch leaves no Library over the battle, and Stop watching comes back to the
recording that played. A log the player keeps stays kept once it has become a
recording. Delete asks first and moves the file to the trash.

An empty list offers Open a replay file. The recording chosen in the system's dialog
is copied into the folder and is in the list.
"""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import shutil
import struct
import sys
import time

from check_native_playback import (
    DETAILS,
    OPEN_RECORDINGS,
    STOP,
    WATCH,
    WATCH_LISTED,
    click,
    native_offline,
    press_escape,
    press_f1,
    require,
    run,
    steps,
)

# What the game two players recorded is: its header and its last tick, 5000, say so.
GAME_ROW = "abnar's terrace · Multiplayer · Join vs Host · 2:46 · "
LOG_ROW = "Core Prime: game 513a65dedcef72, steve · Multiplayer · steve · 9:26 · "
NEWER = "The recording was made by a newer version of Open Annihilation."
# The card's buttons, and the question's Delete.
KEEP = (180, 383)
DELETE = (263, 383)
CONFIRM = (371, 281)
SECOND_ROW = (380, 248)
# Noon today, so that This month lists every recording and no run crosses into
# another day's group. The recording of a later version is a minute newer.
NOON = int(time.mktime((*time.localtime()[:3], 12, 0, 0, 0, 0, -1)))


def shown(report, name):
    """What the last picture of the Library says at a control."""
    last = report.rsplit("Dialog oa_library ", 1)[-1]
    found = re.search(rf"^Dialog value {re.escape(name)} (.*)$", last, re.MULTILINE)
    return found.group(1) if found else None


def expect(report, name, words, label):
    said = shown(report, name)
    if said is None or not said.startswith(words):
        sys.exit(f"{label}: {name} says {said!r}, not {words!r}\n{report}")


def middle(report, name):
    """The middle of a control in the last picture of the Library."""
    last = report.rsplit("Dialog oa_library ", 1)[-1]
    found = re.search(rf"^Dialog control {re.escape(name)} (\d+) (\d+) (\d+) (\d+)$", last, re.MULTILINE)
    if found is None:
        sys.exit(f"no control {name}\n{report}")
    x, y, width, height = map(int, found.groups())
    return x + width // 2, y + height // 2


def recorded_today(source, version=None):
    """A recording's bytes as if it began at noon."""
    data = bytearray(source.read_bytes())
    struct.pack_into("<Q", data, 8, NOON * 1000)
    if version is not None:
        struct.pack_into("<H", data, 4, version)
    return data


class Check:
    def __init__(self, command, home):
        self.command = command
        self.home = home
        self.profile = ["--preferences-file", str(native_offline.ensure(home / "preferences.conf"))]

    def game(self, name, files, events, frames):
        """Runs the game with files in a mod's folder; returns its report and that folder."""
        user = self.home / name
        folder = user / "Recordings" / "default"
        folder.mkdir(parents=True)
        for file, data in files.items():
            (folder / file).write_bytes(data)
            made = NOON + 60 if file == "newer.tkd" else NOON
            os.utime(folder / file, (made, made))
        done = run(
            self.command,
            ["--headless-check", "--user-folder", str(user), *self.profile],
            self.home,
            frames=frames,
            script=steps(self.home / f"{name}.json", events),
        )
        if done.returncode:
            sys.exit(f"{name} exited {done.returncode}\n{done.stdout}\n{done.stderr}")
        return done.stdout, folder


def check_list(check, game, newer, log):
    """The button opens the list, and Escape closes it on the connection screen."""
    files = {"hosts.tkd": game, "newer.tkd": newer, "steve.cgr1": log}
    out, _ = check.game("list", files, OPEN_RECORDINGS, 14)
    require(out, ["Multiplayer screen selectgame\n", "OA screen oa_library"], "the list")
    listed = [shown(out, f"library.row.replay.{place}") or "" for place in (1, 2, 3)]
    for words in (GAME_ROW, LOG_ROW, "newer.tkd · "):
        if sum(row.startswith(words) for row in listed) != 1:
            sys.exit(f"no row, or two, say {words!r}: {listed}\n{out}")
    expect(out, "library.tab.replays", "Replays (3)", "the list")
    if " library.replays.source.core-prime " in out:
        sys.exit(f"the list offers Core Prime's replays\n{out}")

    out, _ = check.game("closed", files, [*OPEN_RECORDINGS, (11, press_escape())], 16)
    after = out.split("OA screen oa_library", 1)[1]
    if "OA screen selectgame" not in after or "Multiplayer closed." in after:
        sys.exit(f"Escape did not leave the connection screen open\n{out}")


def check_watch(check, game, newer):
    """No Library stays over the battle, and Stop watching comes back to the row."""
    events = [
        *OPEN_RECORDINGS,
        (11, click(*SECOND_ROW)),
        (14, click(*DETAILS)),
        (17, click(*WATCH)),
        (33, press_f1()),
        (38, click(*STOP)),
        (42, click(*DETAILS)),
    ]
    out, folder = check.game("watch", {"hosts.tkd": game, "newer.tkd": newer}, events, 47)
    if " library.action.export " in out:
        sys.exit(f"the card offers Export\n{out}")
    require(out, ["Terrain: abnar's terrace,", "Recorded battle at tick 1,", "Stop watching\n"], "watch")
    battle, after = out.split("Recorded battle at tick 1,", 1)[1].split("Stop watching\n", 1)
    if "oa_library" in battle:
        sys.exit(f"the Library stayed over the battle\n{out}")
    require(after, ["Multiplayer screen selectgame\n", "OA screen oa_library"], "after the battle")
    expect(after, "library.status", GAME_ROW, "the recording that played")
    if not shown(after, "library.fact.file").endswith("· hosts.tkd"):
        sys.exit(f"another recording is on the card\n{after}")
    if sorted(path.name for path in folder.iterdir()) != ["hosts.tkd", "newer.tkd"]:
        sys.exit(f"watching left {sorted(folder.iterdir())}")


def check_log(check, log):
    """A kept log becomes a kept recording of the same name and title."""
    opened, watch = WATCH_LISTED[:-1], WATCH_LISTED[-1][1]
    events = [
        *opened,
        (14, click(*KEEP)),
        (17, watch),
        (33, press_f1()),
        (38, click(*STOP)),
        (42, click(*DETAILS)),
    ]
    out, folder = check.game("log", {"steve.cgr1": log}, events, 47)
    require(out, ["Imported 1 relay logs into steve.tkd.", "Stop watching\n"], "log")
    before, after = out.split("Imported 1 relay logs", 1)
    expect(before, "library.action.keep", "Kept", "the log")
    expect(after, "library.status", LOG_ROW, "the log's recording")
    expect(after, "library.action.keep", "Kept", "the log's recording")
    if not shown(after, "library.fact.file").endswith("· steve.tkd"):
        sys.exit(f"the log's recording is not on the card\n{after}")


def check_refused(check, newer):
    """A recording that cannot be watched says why, and Delete asks before it goes."""
    out, _ = check.game("refused", {"newer.tkd": newer}, WATCH_LISTED, 24)
    expect(out, "library.status", "newer.tkd · ", "the refused recording")
    expect(out, "library.note", NEWER, "the refused recording")
    if "Recorded battle" in out or out.count(f"\n{NEWER}\n") != 1:
        sys.exit(f"Watch did not refuse it\n{out}")

    asked = [*WATCH_LISTED[:-1], (14, click(*DELETE))]
    out, folder = check.game("asked", {"newer.tkd": newer}, asked, 20)
    if not (folder / "newer.tkd").exists():
        sys.exit(f"Delete did not ask\n{out}")
    out, folder = check.game("deleted", {"newer.tkd": newer}, [*asked, (17, click(*CONFIRM))], 24)
    if (folder / "newer.tkd").exists():
        sys.exit(f"Delete left the file\n{out}")
    expect(out, "library.tab.replays", "Replays (0)", "after Delete")


def check_opened(check, home, game, newer):
    """An empty list offers Open a replay file; the one chosen is copied and shown."""
    label = "the empty list"
    out, _ = check.game("empty", {}, OPEN_RECORDINGS, 14)
    expect(out, "library.status", "No replays yet.", label)
    expect(out, "library.action.open-replay-file", "Open a replay file", label)
    open_file = middle(out, "library.action.open-replay-file")
    if "library.replays.source." in out:
        sys.exit(f"one list has a switch\n{out}")
    # Elsewhere the system's own dialog asks, and nobody would answer it.
    if not sys.platform.startswith("linux"):
        return
    for name, data in (("chosen", game), ("refused-file", newer)):
        picked = home / f"{name}-picked"
        picked.mkdir()
        (picked / f"{name}.tkd").write_bytes(data)
        # SDL asks for a file with the program zenity where it is told to.
        asked = picked / "zenity"
        asked.write_text(
            f'#!/bin/sh\ncase " $* " in\n*" --version "*) echo 4.0.1 ;;\n'
            f"*) echo '{picked / name}.tkd' ;;\nesac\n",
            encoding="utf-8",
        )
        asked.chmod(0o755)
        told = Check(
            ["env", "SDL_FILE_DIALOG_DRIVER=zenity", f"PATH={picked}{os.pathsep}{os.environ['PATH']}",
             *check.command],
            home,
        )
        # Escape closes the notice of what became of it, and the list shows again.
        events = [*OPEN_RECORDINGS, (11, click(*open_file)), (15, press_escape())]
        out, folder = told.game(name, {}, events, 20)
        copy = folder.parent / "Imported" / f"{name}.tkd"
        if name == "chosen":
            if not copy.exists() or copy.read_bytes() != bytes(data):
                sys.exit(f"the chosen recording was not copied\n{out}")
            require(out, ["Added abnar's terrace to Replays"], "the chosen recording")
            expect(out, "library.row.replay.1", GAME_ROW, "the chosen recording")
        else:
            if copy.exists():
                sys.exit(f"a recording that cannot be watched was copied\n{out}")
            require(out, [NEWER], "the refused file")


def main(argv):
    args = list(argv)
    if "--" not in args or "--home" not in args:
        sys.exit("pass --home and the game after --")
    home = Path(args[args.index("--home") + 1])
    command = args[args.index("--") + 1 :]
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    os.environ["OA_NOTE_LIBRARY"] = "1"
    os.environ["XDG_DATA_HOME"] = str(home / "data")  # the trash
    source = Path(__file__).resolve().parent / "data" / "original-hosts-game.tkd"
    relay = Path(os.environ["OA_KINGDOMS_CORPUS_DIR"]) / "relay" / "513a65dedcef72"
    game, newer = recorded_today(source), recorded_today(source, version=2)
    log = (relay / "513a65dedcef72-steve-out.rec.zst").read_bytes()
    check = Check(command, home)
    with ThreadPoolExecutor() as pool:
        parts = [
            pool.submit(check_list, check, game, newer, log),
            pool.submit(check_watch, check, game, newer),
            pool.submit(check_log, check, log),
            pool.submit(check_refused, check, newer),
            pool.submit(check_opened, check, home, game, newer),
        ]
        for part in parts:
            part.result()
    print("recordings check: listed, watched, kept, refused, deleted and opened in the Library")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
