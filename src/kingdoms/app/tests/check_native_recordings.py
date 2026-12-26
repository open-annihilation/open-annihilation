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

Export writes the recording as it is, into the player's folder, and marks it; a log is
written as the recording it becomes, and the log's folder keeps the log alone. Watch from
starts where a recording was left, with the units a Watch from its start has there, and a
recording that has ended offers no place. The card offers nothing of Core Prime's.

An empty list offers Open a replay file. The recording chosen in the system's dialog
is copied into the folder and is in the list.
"""

from concurrent.futures import ThreadPoolExecutor
import json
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
# The question's Delete.
CONFIRM = (371, 281)
SECOND_ROW = (380, 276)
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
    def __init__(self, command, home, window=None):
        self.command = command
        self.home = home
        # A run with a window draws at its size, and a press waits for its workers.
        self.shape = ["--resolution", window] if window else ["--headless-check"]
        self.space = {"space": "window"} if window else {}
        self.gap = 120 if window else 3
        self.profile = ["--preferences-file", str(native_offline.ensure(home / "preferences.conf"))]

    def game(self, name, files, events, frames, index=None, more=()):
        """Runs the game with files in a mod's folder; returns its report and that folder."""
        user = self.home / name
        folder = user / "Recordings" / "default"
        folder.mkdir(parents=True)
        for file, data in files.items():
            (folder / file).write_bytes(data)
            made = NOON + 60 if file == "newer.tkd" else NOON
            os.utime(folder / file, (made, made))
        if index is not None:
            (folder.parent / ".replays").mkdir()
            (folder.parent / ".replays" / "index.json").write_text(index, encoding="utf-8")
        done = run(
            self.command,
            [*self.shape, *more, "--user-folder", str(user), *self.profile],
            self.home,
            frames=frames,
            script=steps(self.home / f"{name}.json", events),
        )
        if done.returncode:
            sys.exit(f"{name} exited {done.returncode}\n{done.stdout}\n{done.stderr}")
        return done.stdout, folder


def press(check, name, files, events, control, **more):
    """Adds a press on a control of the picture those events lead to."""
    then = events[-1][0] + check.gap
    out, _ = check.game(f"{name}-{len(events)}", files, events, then, **more)
    return [*events, (then, [{**step, **check.space} for step in click(*middle(out, control))])]


def opened_card(check, name, files, **more):
    """The events that open the list and the card of its newest recording."""
    out, _ = check.game(f"{name}-list", files, OPEN_RECORDINGS, 8 + check.gap, **more)
    if "Dialog control library.details " not in out:
        return OPEN_RECORDINGS
    return press(check, name, files, OPEN_RECORDINGS, "library.details", **more)


def check_export(check, name, files, saved_as, expected):
    """Export writes the one kind of file there is, into the player's own folder."""
    events = opened_card(check, name, files)
    events = press(check, name, files, events, "library.action.export")
    out, folder = check.game(f"{name}-form", files, events, events[-1][0] + check.gap)
    size = len(expected)
    unit = f"{size / 1024 / 1024:.1f} MB" if size >= 1024 * 1024 else f"{size // 1024} KB"
    said = shown(out, "library.export.format") or ""
    if not said.startswith("Open Annihilation replay (.tkd) · "):
        sys.exit(f"{name}: the form offers {said!r} for {unit}\n{out}")
    if "library.export.format.tad" in out or "library.export.oa-sectors" in out:
        sys.exit(f"{name}: the form offers a .tad\n{out}")
    if list(folder.parent.parent.glob("*.tkd")):
        sys.exit(f"{name}: a file was written before Export was pressed")
    events = press(check, name, files, events, "library.export.export")
    out, folder = check.game(f"{name}-saved", files, events, events[-1][0] + 4 * check.gap)
    user = folder.parent.parent
    expect(out, "library.export.note", "Saved to ", name)
    written = sorted(path.name for path in user.iterdir() if path.is_file() and path.suffix != ".conf")
    if saved_as not in written or any(path.endswith(".part") for path in written):
        sys.exit(f"{name}: Export wrote {written}, not {saved_as}\n{out}")
    if (user / saved_as).read_bytes() != expected:
        sys.exit(f"{name}: {saved_as} is not the recording\n{out}")
    if sorted(path.name for path in folder.iterdir()) != sorted(files):
        sys.exit(f"{name}: Export left {sorted(folder.iterdir())}")
    if list((folder.parent / ".replays").glob("export-*")):
        sys.exit(f"{name}: Export left a scratch file")
    if not (folder.parent / ".replays" / "exported.json").exists():
        sys.exit(f"{name}: the recording is not marked exported\n{out}")
    for name_of in re.findall(r"^Dialog (?:control|value) (\S+)", out, re.MULTILINE):
        if re.search(r"core-prime|sign-in|sign-out|share", name_of):
            sys.exit(f"{name}: the page offers {name_of}\n{out}")


def stops(out):
    """The tick and the units each Stop watching of a run reported."""
    found = re.findall(r"^Stopped at tick (\d+)\.\n((?:WATCH .*\n)*)", out, re.MULTILINE)
    return [(int(tick), units) for tick, units in found]


def check_watch_from(check, game):
    """Watch from goes on where a recording was left, as a Watch that never stopped."""
    files = {"hosts.tkd": game}
    card = opened_card(check, "from", files)
    if card is OPEN_RECORDINGS:
        sys.exit("no card opened")
    begun = press(check, "from", files, card, "library.action.watch")
    at = begun[-1][0]
    left = [*begun, (at + 400, press_f1()), (at + 405, click(*STOP))]
    out, folder = check.game("from-left", files, left, at + 410)
    index = (folder.parent / ".replays" / "index.json").read_text(encoding="utf-8")
    ((tick, _),) = stops(out)
    if json.loads(index)["replays"][0].get("watched_tick") != tick:
        sys.exit(f"the place {tick} was not kept\n{index}\n{out}")
    if shown(out, "library.action.watch-from") is None:
        left = press(check, "from", files, left, "library.details")
    out, _ = check.game("from-card", files, left, left[-1][0] + 4)
    seconds = tick // 30
    expect(out, "library.action.watch-from", f"Watch from {seconds // 60}:{seconds % 60:02}", "the card")
    again = press(check, "from", files, left, "library.action.watch-from")
    then = again[-1][0]
    again += [(then + 200, press_f1()), (then + 205, click(*STOP))]
    out, _ = check.game("from-again", files, again, then + 210)
    require(out, [f"Recorded battle at tick {tick + 1},"], "Watch from")
    _, (later, units) = stops(out)
    if later <= tick or not units:
        sys.exit(f"Watch from stopped at {later}\n{out}")
    straight = [*begun, (at + 400 + later - tick, press_f1()), (at + 405 + later - tick, click(*STOP))]
    out, _ = check.game("from-straight", files, straight, straight[-1][0] + 5)
    if stops(out) != [(later, units)]:
        sys.exit(f"at {later} Watch from has\n{units}\nand Watch has\n{stops(out)}")

    # A place near the end is far away, and the end keeps none.
    near = index.replace(f'"watched_tick":{tick}', '"watched_tick":4990').replace(
        f'"watched_tick": {tick}', '"watched_tick": 4990'
    )
    ended = opened_card(check, "end", files, index=near)
    ended = press(check, "end", files, ended, "library.action.watch-from", index=near)
    then = ended[-1][0]
    ended += [(then + 40, press_f1()), (then + 45, click(*STOP))]
    out, folder = check.game("end", files, ended, then + 50, index=near)
    require(out, ["Recorded battle at tick 4991,", "Recording ended at tick 5000,"], "the end")
    index = json.loads((folder.parent / ".replays" / "index.json").read_text(encoding="utf-8"))
    if "watched_tick" in index["replays"][0] or shown(out, "library.action.watch-from") is not None:
        sys.exit(f"a recording that ended keeps a place\n{index}\n{out}")


def check_pictures(check, name, game, log):
    """A recording that names its map shows it, and a log, which does not, a plain tile."""
    snapshot = check.home / f"{name}.ppm"
    out, _ = check.game(
        name,
        {"hosts.tkd": game, "steve.cgr1": log},
        OPEN_RECORDINGS,
        600,  # the log is listed once it has been read
        more=["--snapshot", str(snapshot)],
    )
    head, size, _, pixels = snapshot.read_bytes().split(b"\n", 3)
    width = int(size.split()[0])
    if head != b"P6":
        sys.exit(f"{name}: the picture is a {head!r}")
    last = out.rsplit("Dialog oa_library ", 1)[-1]
    row = re.compile(r"^Dialog control (library\.row\.replay\.\d+) (\d+) (\d+) \d+ (\d+)$", re.MULTILINE)
    seen = {}
    for control, *place in row.findall(last):
        left, top, high = map(int, place)
        inside = range(high // 4, high * 3 // 4)
        colours = set()
        for y in inside:
            for x in inside:
                at = 3 * ((top + y) * width + left + x)
                colours.add(pixels[at : at + 3])
        seen[shown(out, control).startswith(GAME_ROW)] = len(colours)
    if set(seen) != {True, False} or seen[True] < 16 or seen[False] != 1:
        sys.exit(f"{name}: the tiles have {seen} colours\n{out}")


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
        *press(check, "log-keep", {"steve.cgr1": log}, opened, "library.action.keep"),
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

    files = {"newer.tkd": newer}
    asked = press(check, "ask", files, WATCH_LISTED[:-1], "library.action.delete")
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
    os.environ["XDG_CONFIG_HOME"] = str(home / "config")  # names no Downloads folder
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
            pool.submit(check_watch_from, check, game),
        ]
        # Elsewhere the system's Downloads folder is the machine's own.
        if sys.platform.startswith("linux"):
            small, large = Check(command, home, "640x480"), Check(command, home, "1920x1080")
            _, watched = check.game("made", {"steve.cgr1": log}, WATCH_LISTED, 24)
            made = (watched / "steve.tkd").read_bytes()
            title = "abnar's terrace.tkd"
            parts += [
                pool.submit(check_pictures, small, "pictures", game, log),
                pool.submit(check_pictures, large, "pictures-large", game, log),
                pool.submit(check_export, check, "export", {"hosts.tkd": game}, title, bytes(game)),
                pool.submit(check_export, large, "export-large", {"hosts.tkd": game}, title, bytes(game)),
                pool.submit(check_export, check, "export-log", {"steve.cgr1": log}, "steve.tkd", made),
            ]
        for part in parts:
            part.result()
    print("recordings check: listed, watched, kept, exported, refused, deleted and opened in the Library")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
