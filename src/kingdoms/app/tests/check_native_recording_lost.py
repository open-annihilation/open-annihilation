#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A skirmish's recording that the disk refuses, and what the player is told of it.

The system lets the game's files grow only to a size, as a full disk does. The
battle goes on in each case and ends as it does with a whole recording. The
player reads of it in the battle, over the menu, in the battle that Restart
opens, or in the error output once the game closes. A network match of a set
length ends by closing, so it is told there too. With no Text Lines there is no
message list, and the box over the menu tells it. The box speaks the interface's
language.
"""

import json
import os
from pathlib import Path
import resource
import signal
import subprocess
import sys
import tempfile

from battle_steps import click, leave_battle, native_offline
from check_native_skirmish import fixed_start
from kingdoms_lan import play as play_match

PLAYED = fixed_start() + [None] * 180
MENU, EXIT, _MAIN_MENU = leave_battle()
LEFT = [*leave_battle(), *[None] * 5]
RESTARTED = [MENU, EXIT, click(325, 200), *[None] * 20]
TOLD = {
    "battle": "This game is not being recorded. ",
    "after": "The recording is incomplete. ",
    "german": "Die Aufnahme ist unvollst",
    "box": "OA screen oa_box_recording_lost",
    "closed": "The recording could not be finished: ",
}
NO_LINES = '"InterfaceOptions\\\\MaxTextLines" "0"\n'
GERMAN = '"open-annihilation.language" "de"\n'
MATCH = ["--match-ticks", "300"]
ATTEMPTS = 5  # a match can hold a datagram more or less than the one before


def filled(room):
    """The options that start a program whose files cannot grow past `room` bytes, unless that is None."""
    def fill_the_disk():
        signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
        resource.setrlimit(resource.RLIMIT_FSIZE, (room, room))

    return {} if room is None else {"preexec_fn": fill_the_disk, "restore_signals": False}


def hand_on(room, command):
    """Runs a game on such a disk and hands on what it prints, which may be longer."""
    with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, **filled(room)) as game:
        for line in game.stdout:
            sys.stdout.buffer.write(line)
            sys.stdout.buffer.flush()
    return game.returncode


def match(command, folder, room):
    """Plays a network match and returns the host's report and the size of its recording."""
    if room is not None:
        command = [sys.executable, __file__, "--room", str(room), *command]
    texts, _logs = play_match([*command, *MATCH], folder,
                              lambda own, _name: ["--net-record", str(own / "match.tkd")])
    return texts[0], (folder / "host" / "match.tkd").stat().st_size


def play(command, folder, ending, room, preferences=""):
    """Plays a skirmish to an ending. Its files cannot grow past `room` bytes, unless that is None."""
    folder.mkdir()
    steps = PLAYED + ending
    events = folder / "events.json"
    events.write_text(json.dumps({"steps": [
        {"frame": frame, "events": step} for frame, step in enumerate(steps, 1) if step]}), encoding="utf-8")
    replay = folder / "battle.tkd"
    profile = native_offline.ensure(folder / "preferences.conf")
    with profile.open("a", encoding="utf-8") as file:
        file.write(preferences)
    result = subprocess.run(
        [*command, "--user-folder", str(folder / "player"), "--preferences-file", profile,
         "--frames", str(len(steps)), "--input-events", events, "--net-record", replay],
        env=dict(os.environ, HOME=str(folder), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60, check=False, **filled(room))
    report = result.stdout.decode("cp1252", errors="replace")
    if result.returncode or "Skirmish battle at tick 1," not in report:
        sys.exit(f"The game ended with {result.returncode}.\n{report}")
    return report, replay.stat().st_size


def main(command):
    """Plays each ending with a whole recording first, then with its last write refused."""
    wrong = []

    def expect(name, report, *places):
        """Holds a run to the places the player is told in, once in each."""
        told = {place: report.count(line) for place, line in TOLD.items() if line in report}
        if "german" in places and ("could not be written" in report or "battle.tkd" not in report):
            wrong.append(f"{name}: the notice needs the file name in the chosen language\n{report}")
        print(f"{name}: told {told}")
        if told != dict.fromkeys(places, 1):
            wrong.append(f"{name}: expected once in {places}\n{report}")

    with tempfile.TemporaryDirectory() as scratch:
        root = Path(scratch)
        for name, ending, preferences, places in (
                ("left", LEFT, "", ("after", "box")), ("left in German", LEFT, GERMAN, ("german", "box")),
                ("restarted", RESTARTED, "", ("after",)),
                ("restarted without lines", RESTARTED + LEFT, NO_LINES, ("after", "box")),
                ("closed", [], "", ("closed",))):
            report, size = play(command, root / name, ending, None, preferences)
            expect(f"{name}, whole", report)
            report, _size = play(command, root / f"{name}, last", ending, size - 1, preferences)
            expect(f"{name}, the last write refused", report, *places)
        # A file is written some kilobytes at a time, and this one has only ten: past a
        # quarter of it the battle still goes on when the refusal is seen, on a Mac too.
        report, _size = play(command, root / "middle", LEFT, size // 4)
        expect("a write in the battle refused", report, "battle")
        report, _size = play(command, root / "middle without lines", LEFT, size // 4, NO_LINES)
        expect("a write in the battle refused without lines", report, "after", "box")
        report, size = match(command, root / "match", None)
        expect("a network match, whole", report)
        for attempt in range(ATTEMPTS):
            report, kept = match(command, root / f"match-last-{attempt}", size - 1)
            if TOLD["closed"] in report:
                break
            if TOLD["battle"] not in report:
                # This match held less than the one before, and all of it was recorded.
                size = kept
        expect("a network match, the last write refused", report, "closed")
    if wrong:
        sys.exit("\n".join(wrong))


if __name__ == "__main__":
    if sys.argv[1] == "--room":
        sys.exit(hand_on(int(sys.argv[2]), sys.argv[3:]))
    main(sys.argv[1:])
