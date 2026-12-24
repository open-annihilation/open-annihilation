#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Capture Kingdoms to a video (--capture-video), and play the video back.

A run in a window on the dummy display goes from the main menu into a battle
while it is captured. The video ffmpeg made must open on the main menu's
picture and end on the battle's, at the window's size and 30 frames a second,
with as much sound as picture and music in it. A second run's ffmpeg stops at
once: the game must end with its own words and ffmpeg's. With --game-dir the
same holds for Total Annihilation, and a switch to the other game, from either
side, must end the video, say so, and give the next game its sound back.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace

from check_native_display import Player, environment, roundtrip, write_steps
from check_native_overlay import SKIRMISH

SKIPPED = 77
SIZE = (800, 600)
FRAME_RATE = 30
SAMPLE_RATE = 48000
# Frames each scene is given: the menu, and the battle after its loading. The
# menu's take two seconds at the least, at 120 a second or fewer.
MENU_FRAMES = 240
MENU_SECONDS = 2
BATTLE_FRAMES = 90
# The least the loudest sample of a scene with music reaches.
MUSIC = 500
# The most the video's picture may differ from the window's, in levels of 255
# a channel, on average: the encoder's loss and a battle that moves on by the
# one frame between them. The menu and the battle are more than 40 apart.
NEAR = 6
FILES = ("capture-frames.mp4", "capture-mix.f32", "capture-log.txt")
REFUSAL = "Error opening input: this encoder encodes nothing."
ENDED = "video capture: it ends with the switch of game; the game that starts now is not captured"


def decoded(video, *arguments):
    """What ffmpeg makes of a video, on its standard output."""
    run = subprocess.run(["ffmpeg", "-v", "error", "-i", str(video), *arguments, "-"],
                         capture_output=True, timeout=120, check=False)
    if run.returncode or run.stderr:
        sys.exit(f"{video.name} does not play: {run.stderr.decode(errors='replace')}")
    return run.stdout


def frames_of(video, size):
    """The video's pictures as RGB, one after another, at its own size and rate."""
    told = subprocess.run(["ffmpeg", "-hide_banner", "-i", str(video)], capture_output=True,
                          text=True, errors="replace", timeout=60, check=False).stderr
    wanted = (rf"Video: h264 \(High\).* {size[0]}x{size[1]}\b.* {FRAME_RATE} fps",
              rf"Audio: aac.* {SAMPLE_RATE} Hz, stereo")
    for line in wanted:
        if not re.search(line, told):
            sys.exit(f"{video.name} has no stream {line!r}:\n{told}")
    pictures = decoded(video, "-map", "0:v:0", "-pix_fmt", "rgb24", "-f", "rawvideo")
    length = size[0] * size[1] * 3
    if not pictures or len(pictures) % length:
        sys.exit(f"{video.name} holds {len(pictures)} bytes of pictures of {length}")
    return [pictures[at:at + length] for at in range(0, len(pictures), length)]


def apart(picture, other):
    """The mean difference of two pictures' channels, over a spread of them."""
    if len(picture) != len(other):
        sys.exit(f"pictures of {len(picture)} and {len(other)} bytes")
    step = 7  # Every seventh channel, so all three have their share.
    pairs = list(zip(picture[::step], other[::step]))
    return sum(abs(one - two) for one, two in pairs) / len(pairs)


def left_beside(video):
    """The files of the capture that are still there."""
    return [suffix for suffix in FILES if video.with_suffix("." + suffix).exists()]


def check_battle(game, folder):
    """The menu, a battle and its music, in one video."""
    player = Player(game, folder, None, "capture")
    video = player.home / "battle.mp4"
    size = ("--resolution", "{}x{}".format(*SIZE))
    menu = player.play("menu", [None] * 5, *size)
    # play() adds --mute, which keeps the run silent: this one is heard.
    steps = [None] * MENU_FRAMES + [*SKIRMISH] + [None] * BATTLE_FRAMES
    picture = player.home / "battle.ppm"
    run = subprocess.run(
        [game, "--game", "kingdoms", "--skip-intro", *size, "--preferences-file",
         player.preferences, "--input-events", write_steps(player.home, steps), "--frames",
         str(len(steps) + 3), "--snapshot", picture, "--capture-video", video],
        env=environment(player.home), capture_output=True, text=True, errors="replace",
        timeout=200, check=False)
    report = run.stdout + run.stderr
    if run.returncode or not picture.is_file() or not video.is_file():
        sys.exit(f"capture: exit status {run.returncode}\n{report}")
    if "Play area: " not in report:
        sys.exit(f"capture: no battle was played\n{report}")
    if left_beside(video):
        sys.exit(f"capture: {left_beside(video)} stay beside the video\n{report}")
    pictures = frames_of(video, SIZE)
    wrote = re.search(r"^video capture: wrote (\d+) frames \(\S+ s\), (\d+) of them", report, re.M)
    if not wrote or int(wrote[1]) != len(pictures):
        sys.exit(f"capture: the video holds {len(pictures)} frames\n{report}")
    battle = picture.read_bytes().split(b"\n", 3)[3]
    if apart(menu.pixels, battle) < 4 * NEAR:
        sys.exit("capture: the menu and the battle are too alike to tell apart")
    for name, shown, wanted in (("first", pictures[0], menu.pixels), ("last", pictures[-1], battle)):
        if apart(shown, wanted) > NEAR:
            sys.exit(f"capture: the {name} picture is {apart(shown, wanted):.1f} from the window's")
    mix = decoded(video, "-map", "0:a:0", "-f", "s16le")
    seconds = len(mix) / (4 * SAMPLE_RATE)
    if abs(seconds - len(pictures) / FRAME_RATE) > 0.05:
        sys.exit(f"capture: {seconds} s of sound for {len(pictures)} frames")
    levels = [abs(level) for (level,) in struct.iter_unpack("<h", mix)]
    menu_end = 2 * SAMPLE_RATE * MENU_SECONDS
    loudest = {"menu": max(levels[:menu_end]), "battle": max(levels[-menu_end // 2:])}
    if min(loudest.values()) < MUSIC:
        sys.exit(f"capture: the loudest samples are {loudest}, so a scene has no music")
    print(f"capture: {len(pictures)} frames, {wrote[2]} repeated, from the menu to the battle; "
          f"loudest samples {loudest}")


def check_stopped(game, which, folder):
    """An encoder that stops at once ends the run of a game, with the reason.

    `which` is the game's name, and its folder where the run must be told it.
    """
    player = Player(game, folder, None, "stopped")
    programs = player.home / "programs"
    programs.mkdir()
    encoder = programs / "ffmpeg"
    encoder.write_text(f"#!/bin/sh\necho '{REFUSAL}' >&2\nexit 3\n", encoding="utf-8")
    encoder.chmod(0o755)
    video = player.home / "stopped.mp4"
    surroundings = environment(player.home)
    surroundings["PATH"] = f"{programs}{os.pathsep}{surroundings['PATH']}"
    run = subprocess.run(
        [game, "--game", *which, "--skip-intro", "--mute", "--preferences-file",
         player.preferences, "--frames", "600", "--capture-video", video],
        env=surroundings, capture_output=True, text=True, errors="replace", timeout=120,
        check=False)
    wanted = ("open-annihilation: video capture: the video is not made: ffmpeg stopped while it "
              f"was encoding the frames (exit status 3) and said:\n{REFUSAL}\n")
    if run.returncode != 1 or wanted not in run.stderr or video.exists():
        sys.exit(f"stopped: {which[0]}: exit status {run.returncode}, not 1 with {wanted!r}\n"
                 f"{run.stdout}{run.stderr}")
    print(f"stopped: {which[0]} ends with ffmpeg's reason")


def check_switch(game, game_dir, first, folder):
    """The first game's video ends at the switch, and the next has its sound."""
    video = Path(folder) / f"{first}.mp4"
    output = roundtrip.run_order(SimpleNamespace(native=game, game_dir=game_dir), Path(folder),
                                 first, 1, ("--capture-video", str(video)))
    lines = output.splitlines()
    made = [at for at, line in enumerate(lines) if line.startswith("video capture: wrote ")]
    ended = [at for at, line in enumerate(lines) if line == ENDED]
    if len(made) != 1 or len(ended) != 1 or made[0] > ended[0]:
        sys.exit(f"switch from {first}: the video does not end once, and say so\n{output}")
    if left_beside(video):
        sys.exit(f"switch from {first}: {left_beside(video)} stay beside the video\n{output}")
    after = "\n".join(lines[ended[0]:])
    if "SDL's disk driver" in after or "SDL's dummy driver plays" not in after:
        sys.exit(f"switch from {first}: the next game's sound is not its own\n{output}")
    print(f"switch from {first}: {len(frames_of(video, (640, 480)))} frames, ended at the switch")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game")
    parser.add_argument("--game-dir", type=Path, help="Total Annihilation, for the switch")
    args = parser.parse_args()
    if not shutil.which("ffmpeg"):
        print("ffmpeg is not installed: no video can be made")
        return SKIPPED
    checks = [(check_battle, args.game), (check_stopped, args.game, ("kingdoms",))]
    if args.game_dir:
        checks.append((check_stopped, args.game, ("totala", "--game-dir", args.game_dir)))
        checks += [(check_switch, args.game, args.game_dir, first) for first in ("kingdoms", "totala")]

    def isolated(check):
        with tempfile.TemporaryDirectory() as folder:
            function, *arguments = check
            function(*arguments, folder)

    with ThreadPoolExecutor() as pool:
        list(pool.map(isolated, checks))
    return 0


if __name__ == "__main__":
    sys.exit(main())
