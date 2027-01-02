#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A jump back in a Kingdoms recording continues from a kept moment.

A skirmish recording and a network recording are each played straight to tick
900, and again with a jump from tick 800 back to tick 500 and to tick 700. The
units at tick 900 agree, whichever kept moment the jump continued from. Each jump says which kept moment it restored, and the ticks it
simulated are only the ones after that moment.
"""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

from battle_steps import check, click, fixed_start, leave_battle
from kingdoms_lan import DRIVERS, fail, play

JUMP = re.compile(
    r"^Recording keyframe restored at tick (\d+); jump to (\d+) simulated (\d+) ticks in (\d+) ms\.$",
    re.M,
)
FINAL = re.compile(r"^FINAL .*$", re.M)
SCORE = re.compile(r"^Recorded score .*$", re.M)
TICKS = re.compile(r"^Ticks run: (\d+) of (\d+)\.$", re.M)
END = 900
ARM = 800
# Two landings with different kept moments before them.
LANDS = (500, 700)


def command_of(words):
    """The game and its arguments, without the '--' a remainder keeps."""
    return words[1:] if words[:1] == ["--"] else words


def allowed_notice(line):
    """A notice a playback may print while it is still learning to save."""
    return line.startswith("open-annihilation: device budget:") or line.startswith(
        "open-annihilation: no keyframe at tick "
    )


def play_recording(command, path, scratch, land):
    """Plays one recording to tick 900, with a jump back to `land` if there is one, and returns its text."""
    args = [
        *command,
        "--play-demo",
        str(path),
        "--match-ticks",
        str(END),
        "--user-folder",
        str(scratch / "watch"),
    ]
    if land is not None:
        args += ["--replay-seek", f"{ARM}:{land}"]
    result = subprocess.run(
        args,
        capture_output=True,
        timeout=600,
        check=False,
        env=dict(os.environ, **DRIVERS),
    )
    text = result.stdout.decode("cp1252", errors="replace").replace("\r\n", "\n")
    errors = [
        line
        for line in result.stderr.decode("utf-8", errors="replace").splitlines()
        if line and not allowed_notice(line)
    ]
    if result.returncode or errors:
        sys.exit(
            f"playback of {path.name} exited {result.returncode}\n{text}\n" + "\n".join(errors)
        )
    return text


def same_ending(command, path, scratch):
    """The straight ending and the ending after each jump back are the same battle."""
    straight = play_recording(command, path, scratch, None)
    if JUMP.search(straight):
        sys.exit(f"{path.name} restored a moment without a jump\n{straight}")
    ran = TICKS.findall(straight)
    if not ran or ran[-1] != (str(END), str(END)):
        sys.exit(f"{path.name} did not play {END} ticks\n{straight}")
    moments = {same_jump(command, path, scratch, straight, land) for land in LANDS}
    if len(moments) != len(LANDS):
        sys.exit(f"{path.name} restored only the kept moments {sorted(moments)}")


def same_jump(command, path, scratch, straight, land):
    """One jump back ends on the straight battle. Returns the tick it restored."""
    jumped = play_recording(command, path, scratch, land)
    found = JUMP.findall(jumped)
    if len(found) != 1:
        sys.exit(f"{path.name} jumped {len(found)} times\n{jumped}")
    restored, target, simulated, _milliseconds = (int(part) for part in found[0])
    if restored <= 0 or target != land or simulated != land - restored or simulated >= land:
        sys.exit(
            f"{path.name} restored tick {restored} and simulated {simulated} to reach {target}\n{jumped}"
        )
    sentence = JUMP.search(jumped).group(0)
    after = jumped.split(sentence, 1)[1]
    if FINAL.findall(after) != FINAL.findall(straight) or SCORE.findall(after) != SCORE.findall(
        straight
    ):
        sys.exit(f"{path.name} ended on a different battle after the jump\n{straight}\n{jumped}")
    print(
        f"{path.name}: restored tick {restored}, simulated {simulated}, "
        f"{len(FINAL.findall(straight))} units agreed"
    )
    return restored


def record_skirmish(command, scratch):
    """Leaves a skirmish recording long enough to reach tick 900."""
    home = scratch / "skirmish-home"
    user = home / "player"
    replay = user / "Recordings" / "default" / "skirmish.tkd"
    replay.parent.mkdir(parents=True)
    steps = fixed_start() + [click(256, 185), None, None, click(320, 185)]
    steps += [None] * 1600 + leave_battle()
    check(
        command,
        "record a skirmish",
        steps,
        None,
        "Skirmish battle at tick 1,",
        extra=["--net-record", str(replay), "--user-folder", str(user)],
        profile_home=home,
        timeout=420,
    )
    if not replay.is_file():
        sys.exit("The skirmish did not leave a recording.")
    return replay


def record_network(command, scratch):
    """Leaves the host's recording of a two-player game that plays 1000 ticks."""
    replay = scratch / "network.tkd"

    def arguments(_folder, name):
        extra = ["--net-record", str(replay)] if name == "host" else []
        return ["--seed", "7", "--match-ticks", "1000", *extra]

    _texts, logs = play(command, scratch / "network", arguments, past_end=True)
    if not replay.is_file():
        fail("the host did not leave a recording", logs)
    return replay


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = command_of(args.game)
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    args.scratch.mkdir(parents=True)
    same_ending(command, record_skirmish(command, args.scratch), args.scratch)
    same_ending(command, record_network(command, args.scratch), args.scratch)


if __name__ == "__main__":
    main()
