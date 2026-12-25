#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""When a battle's CD music plays, pauses and changes, as it is heard.

The game runs with its sound on, the disk audio driver writing what is heard
to a file, on a copy of the installation made of links whose music folder is
the check's own: every battle track is one tone and every calm track another.
A battle of the player's light infantry against the computer's is staged and
saved without a window, then loaded from the Load Game screen. As in 3.1c:

- the calm track plays on while the Tab bar is open, is silent while the
  in-game menu is, and plays on when that closes;
- the music's mood counts real time, also while the match is paused: the time
  the loaded game waits is its warm-up, so battle music is heard before the
  match itself has run for that long;
- the menu's hum does not start on the end screen of a lost battle, where
  only the counting is heard, but as the main menu opens after it.

Open Annihilation also plays battle music in the next fight when the first
ends during battle music. Load the same fight twice in one process to hear it.
"""
import argparse
import math
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import time
import wave

import check_native_options_pages as pages
from check_native_options_pages import Failure, click, require, wait_screen
from check_native_options_undo import linked_installation
import native_offline

# A disc of sixteen audio tracks: the game takes the first seven for battle
# music and the others for calm. A track's file is numbered from 2.
TRACK_FILES = range(2, 18)
FIRST_CALM_FILE = 9
BATTLE_HZ = 500
CALM_HZ = 900
TRACK_SECONDS = 100
TRACK_RATE = 22050
MIX_RATE = 44100
FRAME_BYTES = 4
# How much of the end of the mix is listened to, and every how many frames.
HEARD_FRAMES = MIX_RATE // 5
HEARD_STEP = 8
# The mean level under which nothing is heard, and the share of the power one
# tone must have to be the track that is heard.
SILENT_LEVEL = 20
TONE_SHARE = 0.6

# The Tab bar opens in a skirmish only with this hack. A mod's saved games are
# in a folder of its own.
MOD_ID = "battle-music-team-menu"
PROFILE = f"""oamod: 1
id: {MOD_ID}
name: Battle music team menu
version: "1.0"
requires: {{base: ta-3.1c, catalogue: 1}}
author: {{name: "Open Annihilation"}}
packaging: {{revision: 1, date: 2026-12-26, packager: Open Annihilation}}
hacks:
  teams.alliance-menu-all-game-types: true
"""
# Music by the track's kind, at full volume, and no other sound. The dummy
# driver's window never has the focus, which would pause the match.
CHOICES = '"open-annihilation.focus-lost" "keep-playing"\n' + "".join(
    f'"Total Annihilation|{name}" "{value}"\n'
    for name, value in (
        ("musicmode", 1), ("cdmode", 4), ("musicvol", 63), ("fxvol", 0),
        ("speechfx", 0), ("ackfx", 0), ("buildfx", 0), ("RestoreVolume", 0),
    )
)
# On Canal Crossing. Battle music needs over thirty units of the player's own.
STAGE = """group infantry
formation 0 ARMPW 40 1760 1860 10 30
group raid
formation 1 CORAK 12 1760 2040 6 50
group
at 9 attack infantry raid
"""
SEED = 4242
SAVE_TICK = 10
SAVE_NAME = "fight"

# Eleven mood updates, each over thirty 1/30 s apart, come before the first
# battle music: 341 of the match's own ticks, or this long in real time.
WARM_UP_SECONDS = 13
WARM_UP_TICKS = 341
MENU_SECONDS = 2
RESUME_SECONDS = 3
BATTLE_SECONDS = 20
END_WAIT_MS = 40000
END_SCREEN_SECONDS = 4
LEAVE_SECONDS = 20
HUM_LINE = "menu hum: starts"


def write_track(path, hertz):
    """A tone as a mono 16-bit sound file."""
    second = struct.pack(
        f"<{TRACK_RATE}h",
        *(int(6000 * math.sin(2 * math.pi * hertz * at / TRACK_RATE)) for at in range(TRACK_RATE)),
    )
    with wave.open(str(path), "wb") as track:
        track.setnchannels(1)
        track.setsampwidth(2)
        track.setframerate(TRACK_RATE)
        track.writeframes(second * TRACK_SECONDS)


def installation(game_dir, workdir):
    """The linked installation with the two tones as its sixteen tracks."""
    folder = linked_installation(game_dir, workdir / "game", disc=False)
    write_track(workdir / "battle.wav", BATTLE_HZ)
    write_track(workdir / "calm.wav", CALM_HZ)
    (folder / "music").mkdir()
    for number in TRACK_FILES:
        tone = "battle.wav" if number < FIRST_CALM_FILE else "calm.wav"
        (folder / "music" / f"{number}.wav").symlink_to(workdir / tone)
    return folder


def stage_save(native, game_dir, workdir, mod_dir):
    """Stages the fight without a window and saves it where Load Game looks."""
    stage = workdir / "fight.stage"
    stage.write_text(STAGE)
    preferences = native_offline.ensure(workdir / "stage.PREFERENCES")
    saves = workdir / "user" / "Saves" / MOD_ID
    saves.mkdir(parents=True)
    save = saves / f"{SAVE_NAME}.sav"
    result = subprocess.run(
        [*pages.RUNNER, str(native), "--game-dir", str(game_dir), "--mod-dir", str(mod_dir),
         "--skip-intro", "--mute", "--headless-check", "--seed", str(SEED),
         "--match-ticks", str(SAVE_TICK + 1), "--save-after", str(SAVE_TICK),
         "--save-file", str(save), "--stage", str(stage),
         "--preferences-file", str(preferences), "--user-folder", str(workdir / "stage-user")],
        cwd=workdir, env=dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
        timeout=pages.START_TIMEOUT, check=False, capture_output=True, text=True, errors="replace")
    require(
        result.returncode == 0 and save.exists(),
        f"the staged battle was not saved, exit {result.returncode}\n"
        f"{(result.stdout + result.stderr)[-2000:]}",
    )


def power(samples, hertz, rate):
    """The mean power of one tone in the samples."""
    turn = 2 * math.pi * hertz / rate
    real = sum(value * math.cos(turn * at) for at, value in enumerate(samples))
    imaginary = sum(value * math.sin(turn * at) for at, value in enumerate(samples))
    return 2 * (real * real + imaginary * imaginary) / (len(samples) ** 2)


def heard(mix):
    """What the end of the mix holds: battle, calm, silence or other."""
    size = mix.stat().st_size // FRAME_BYTES * FRAME_BYTES
    with mix.open("rb") as file:
        file.seek(max(0, size - HEARD_FRAMES * FRAME_BYTES))
        data = file.read(HEARD_FRAMES * FRAME_BYTES)
    count = len(data) // FRAME_BYTES
    left = struct.unpack(f"<{count * 2}h", data[:count * FRAME_BYTES])[::2 * HEARD_STEP]
    require(len(left) > 0, "the game has played nothing")
    if sum(abs(value) for value in left) / len(left) < SILENT_LEVEL:
        return "silence"
    whole = sum(value * value for value in left) / len(left)
    for name, hertz in (("battle", BATTLE_HZ), ("calm", CALM_HZ)):
        if power(left, hertz, MIX_RATE / HEARD_STEP) > TONE_SHARE * whole:
            return name
    return "other"


def listen(mix, seconds):
    """What is heard over that time, each change once."""
    end = time.monotonic() + seconds
    changes = []
    while time.monotonic() < end:
        now = heard(mix)
        if not changes or changes[-1] != now:
            changes.append(now)
        time.sleep(0.1)
    return changes


def tick_of(client):
    """The match's tick."""
    return int(client.body("game.status").get("tick") or 0)


def hums(workdir):
    """How often the menu's hum has started, by the game's log."""
    text = "".join(log.read_text(errors="replace") for log in (workdir / "logs").glob("*.log"))
    return text.count(HUM_LINE)


def tap(client, **key):
    """Presses one key: an action's, or a chord."""
    client.call("ui.key", {**key, "phase": "tap"})


def check_pauses(client, mix, wrong):
    """The calm track under the Tab bar and the in-game menu."""
    tap(client, action="game.team-menu")
    time.sleep(1)
    under_bar = listen(mix, WARM_UP_SECONDS)
    if under_bar != ["calm"]:
        wrong.append(f"under the Tab bar {', '.join(under_bar)} was heard, not the calm track")
    tap(client, action="game.team-menu")
    tap(client, action="game.menu")
    wait_screen(client, "match", "OK")
    time.sleep(1)
    under_menu = listen(mix, MENU_SECONDS)
    if under_menu != ["silence"]:
        wrong.append(f"under the in-game menu {', '.join(under_menu)} was heard, not silence")
    click(client, "OK")
    end = time.monotonic() + RESUME_SECONDS
    while heard(mix) == "silence" and time.monotonic() < end:
        time.sleep(0.05)
    if heard(mix) == "silence":
        wrong.append("the music did not play on after the in-game menu closed")
    print(f"native-battle-music: Tab bar: {', '.join(under_bar)}; menu: {', '.join(under_menu)}",
          flush=True)


def check_battle_tick(client, mix, wrong):
    """Battle music is heard before the match has run for the mood's warm-up."""
    end = time.monotonic() + BATTLE_SECONDS
    while heard(mix) != "battle":
        if time.monotonic() > end:
            wrong.append(f"no battle music was heard by tick {tick_of(client)}")
            return
        time.sleep(0.05)
    tick = tick_of(client)
    print(f"native-battle-music: battle music at tick {tick}", flush=True)
    if tick >= WARM_UP_TICKS:
        wrong.append(
            f"battle music was heard at tick {tick}: the time the match was paused did not count"
        )


def check_hum(client, workdir, wrong):
    """The hum is silent on the end screen and starts as the main menu opens."""
    before = hums(workdir)
    require(before > 0, "the main menu's hum was never started")
    tap(client, chord="Ctrl+A")
    tap(client, chord="Ctrl+D")
    wait_screen(client, "campaign_end", wait_ms=END_WAIT_MS)
    time.sleep(END_SCREEN_SECONDS)
    on_end = hums(workdir) - before
    if on_end != 0:
        wrong.append("the menu's hum started before the main menu, on the end screen")
    # A press while the figures still count does not leave the screen.
    end = time.monotonic() + LEAVE_SECONDS
    while pages.screen_name(client.body("ui.screen")) == "campaign_end":
        require(time.monotonic() < end, "Main Menu did not leave the end screen")
        click(client, "MainMenu")
        time.sleep(1)
    wait_screen(client, "main_menu")
    time.sleep(1)
    in_menu = hums(workdir) - before
    if in_menu != 1:
        wrong.append(f"the hum started {in_menu} times by the main menu, not once")
    print(f"native-battle-music: hum: {on_end} on the end screen, {in_menu} by the main menu",
          flush=True)


def load_fight(client):
    """Loads the staged fight from the main menu and pauses it for the music warm-up."""
    wait_screen(client, "main_menu")
    click(client, "SINGLE")
    wait_screen(client, "single_player")
    click(client, "LoadGame")
    wait_screen(client, "load_game")
    click(client, "LOAD")
    wait_screen(client, "match", wait_ms=pages.MATCH_WAIT_MS)
    # --save-after saved a running skirmish. Pause holds the fight but leaves the music on.
    require(client.body("game.status").get("paused") is False, "the running save loaded paused")
    client.call("game.pause", {"paused": True})
    require(client.body("game.status").get("paused") is True, "Pause did not hold the fight")


def walk(client, workdir, mix, wrong):
    """Leaves the first fight during battle music and listens for it again."""
    load_fight(client)
    check_pauses(client, mix, wrong)
    client.call("game.pause", {"paused": False})
    check_battle_tick(client, mix, wrong)
    check_hum(client, workdir, wrong)
    load_fight(client)
    warm_up = listen(mix, WARM_UP_SECONDS)
    if "calm" not in warm_up or "battle" in warm_up:
        wrong.append(f"second match started with {', '.join(warm_up)}")
    client.call("game.pause", {"paused": False})
    print("native-battle-music: second fight", flush=True)
    check_battle_tick(client, mix, wrong)
    client.call("game.quit")


def main():
    """Stages the fight, plays it and says what was heard."""
    parser = argparse.ArgumentParser()
    parser.add_argument("--native", required=True)
    parser.add_argument("--game-dir", required=True)
    parser.add_argument("--scratch-root", required=True)
    args = parser.parse_args()
    root = Path(args.scratch_root)
    root.mkdir(parents=True, exist_ok=True)
    wrong = []
    with tempfile.TemporaryDirectory(prefix="battle-music-", dir=root) as work:
        workdir = Path(work)
        mod_dir = workdir / "team-menu"
        mod_dir.mkdir()
        (mod_dir / "oamod.yaml").write_text(PROFILE)
        game_dir = installation(Path(args.game_dir).resolve(), workdir)
        stage_save(Path(args.native), game_dir, workdir, mod_dir)
        mix = workdir / "mix.raw"
        pages.launch(
            Path(args.native),
            game_dir,
            workdir,
            lambda client: walk(client, workdir, mix, wrong),
            choices=CHOICES,
            sound=True,
            mix=mix,
            arguments=("--mod-dir", str(mod_dir)),
        )
    require(not wrong, "\n".join(wrong))
    print("native-battle-music: ok")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (Failure, subprocess.TimeoutExpired, OSError) as error:
        print(f"native-battle-music: {error}", file=sys.stderr)
        sys.exit(1)
