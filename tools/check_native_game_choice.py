#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive the chooser before the first runtime, then start again with the same profile."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import native_offline


def check(game, device, choice, presses):
    """Choose a game, then check the remembered game and an explicit override."""
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        profile = root / "preferences.conf"
        events = root / "choose.json"
        events.write_text(json.dumps({"choose": presses, "steps": []}), encoding="utf-8")
        env = dict(os.environ, HOME=directory, XDG_DATA_HOME=str(root / "offline-data"),
                   XDG_CONFIG_HOME=str(root / "config"), SDL_VIDEO_DRIVER="dummy",
                   SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software")
        command = [game, "--skip-intro", "--mute", "--frames", "2",
                   "--game-dir", env["OA_GAME_DIR"], "--preferences-file", str(profile)]

        def play(expected, *extra):
            args = command.copy()
            if "--game" in extra and expected == "kingdoms":
                args[args.index("--game-dir") + 1] = env["OA_KINGDOMS_GAME_DIR"]
            run = subprocess.run([*args, *extra], env=env, cwd=root, stdin=subprocess.DEVNULL,
                                 capture_output=True, text=True, timeout=60)
            if run.returncode or ("Archives mounted: 16" in run.stdout) != (expected == "kingdoms"):
                sys.exit(f"{device} failed to start {expected} ({run.returncode})\n"
                         f"{run.stdout}\n{run.stderr}")
            return run.stdout

        first = play(choice, "--input-events", str(events))
        if "oa_choose_game neutral totala-play 410x44 kingdoms-play 410x44" not in first:
            sys.exit(f"Missing neutral game chooser for {device}: {first}")
        if first.count("Play the Demo") < 2:
            sys.exit(f"Play the Demo was not offered for {device}: {first}")
        saved = f'"open-annihilation.last-game" "{choice}"'
        if saved not in profile.read_text(encoding="utf-8"):
            sys.exit(f"Choice was not remembered for {device}")
        if "oa_choose_game" in play(choice):
            sys.exit("The chooser appeared again")
        other = "totala" if choice == "kingdoms" else "kingdoms"
        if "oa_choose_game" in play(other, "--game", other):
            sys.exit("The command line did not bypass the chooser")
        if saved not in profile.read_text(encoding="utf-8"):
            sys.exit("An explicit game overwrote the player's choice")
        print(f"{device} chose {choice}, remembered it and honoured --game {other}")


def locate(game):
    """Choose the missing Kingdoms folder and drive the normal Game files check."""
    with tempfile.TemporaryDirectory() as home:
        root = Path(home)
        events = root / "locate.json"
        events.write_text(json.dumps({"choose": [
            {"kind": "key_down", "scancode": 79},
            {"kind": "key_down", "scancode": 40}
        ], "steps": []}), encoding="utf-8")
        env = dict(os.environ, HOME=home, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                   SDL_RENDER_DRIVER="software", XDG_DATA_HOME=str(root / "offline-data"),
                   XDG_CONFIG_HOME=str(root / "config"))
        source = env.pop("OA_KINGDOMS_GAME_DIR")
        command = [game, "--skip-intro", "--mute", "--preferences-file", str(root / "prefs"),
                   "--check-game-files", "--game-files-source", source, "--game-files-route",
                   "folder", "--input-events", str(events), "--frames", "3"]
        run = subprocess.run(command, cwd=root, env=env, capture_output=True, text=True, timeout=240)
        copy = root / "Open Annihilation" / "Kingdoms" / "data.hpi"
        if (run.returncode or "kingdoms-play 410x44 Locate…" not in run.stdout or
                run.stdout.count("Play the Demo") < 2 or
                "game-files check: kingdoms: passed" not in run.stdout or not copy.is_file()):
            sys.exit(f"Locate did not import Kingdoms ({run.returncode})\n{run.stdout}\n{run.stderr}")
        print("Locate opened Game files and installed Kingdoms")


RIGHT = {"kind": "key_down", "scancode": 79}
ENTER = {"kind": "key_down", "scancode": 40}


def fresh_env(root):
    """A home of its own, with the dummy drivers the other native checks use."""
    return dict(os.environ, HOME=str(root), XDG_DATA_HOME=str(root / "offline-data"),
                XDG_CONFIG_HOME=str(root / "config"), SDL_VIDEO_DRIVER="dummy",
                SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software")


def run_choice(game, root, presses, extra, env, timeout):
    """Starts one picker choice and returns the process."""
    events = root / "choose.json"
    events.write_text(json.dumps({"choose": presses, "steps": []}), encoding="utf-8")
    command = [game, "--skip-intro", "--mute", "--preferences-file", str(root / "preferences.conf"),
               "--input-events", str(events), *extra]
    return subprocess.run(command, cwd=root, env=env, stdin=subprocess.DEVNULL,
                          capture_output=True, text=True, timeout=timeout)


# ctest's SKIP_RETURN_CODE. A demo run without its optional data skips.
SKIP = 77


def demo_installer_file():
    """The 1997 demo installer, when OA_DEMO_INSTALLER names a file."""
    named = os.environ.get("OA_DEMO_INSTALLER", "")
    if named and Path(named).is_file():
        return Path(named)
    return None


def kingdoms_demo_archive():
    """demo.hpi under OA_KINGDOMS_DEMO_DIR, or None when that folder has none.

    The variable may name the archive's folder, or the demo's root, whose
    archive is files/TA_Kingdoms_Demo/demo.hpi.
    """
    named = os.environ.get("OA_KINGDOMS_DEMO_DIR", "")
    if not named:
        return None
    folder = Path(named)
    for relative in (Path("demo.hpi"), Path("files") / "TA_Kingdoms_Demo" / "demo.hpi"):
        source = folder / relative
        if source.is_file():
            return source
    return None


def install_kingdoms_demo(root):
    """Copies the Kingdoms demo archive into the player's demo folder."""
    source = kingdoms_demo_archive()
    destination = root / "Open Annihilation" / "Games" / "kingdoms-demo"
    destination.mkdir(parents=True)
    shutil.copyfile(source, destination / "demo.hpi")


def demo_reached(stdout, profile):
    """The Kingdoms demo's first screen, remembered as the demo."""
    saved = profile.read_text(encoding="utf-8")
    return ("Total Annihilation: Kingdoms demo\n" in stdout and "Archives mounted: 1\n" in stdout and
            "main menu\n" in stdout and 'text "v2.0 Demo"' in stdout and
            '"open-annihilation.last-game" "kingdoms-demo"' in saved)


def fail_run(name, run):
    """Stops with the process output."""
    sys.exit(f"{name} failed ({run.returncode})\n{run.stdout}\n{run.stderr}")


def demo_only(game):
    """A demo-only Kingdoms card: Play opens that demo's first screen."""
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        install_kingdoms_demo(root)
        env = fresh_env(root)
        env.pop("OA_GAME_DIR", None)
        env.pop("OA_KINGDOMS_GAME_DIR", None)
        run = run_choice(game, root, [RIGHT, ENTER], ["--frames", "8"], env, 120)
        if (run.returncode or "Demo only" not in run.stdout or "Not found" not in run.stdout or
                not demo_reached(run.stdout, root / "preferences.conf")):
            fail_run("Demo only", run)
        print("Demo only opened the Kingdoms demo")


def play_the_demo(game):
    """Play the Demo, with the demo installed, opens the demo's first screen."""
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        install_kingdoms_demo(root)
        env = fresh_env(root)
        run = run_choice(game, root, [RIGHT, RIGHT, RIGHT, ENTER],
                         ["--frames", "8", "--game-dir", env["OA_GAME_DIR"]], env, 120)
        if (run.returncode or run.stdout.count("Found") < 2 or
                not demo_reached(run.stdout, root / "preferences.conf")):
            fail_run("Play the Demo", run)
        print("Play the Demo opened the Kingdoms demo")


def play_the_demo_without_one(game):
    """Play the Demo, with no demo, opens the installer chooser on the demo route."""
    installer = demo_installer_file()
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        picked = root / "picked" / installer.name
        picked.parent.mkdir()
        shutil.copyfile(installer, picked)
        env = fresh_env(root)
        # No --game-dir: that switch cannot be combined with the game-files
        # check. OA_GAME_DIR still shows the full install on the picker, and
        # choosing the missing demo then clears it for the installer.
        run = run_choice(
            game, root, [RIGHT, RIGHT, ENTER],
            ["--frames", "3", "--check-game-files", "--game-files-source", str(picked)],
            env, 240)
        if (run.returncode or "Play the Demo" not in run.stdout or
                "game-files check: demo: passed" not in run.stdout):
            fail_run("Play the Demo without a demo", run)
        print("Play the Demo with no demo opened the installer chooser")


def neither(game):
    """Neither game is present: both cards say Not found, and Play opens game files."""
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        env = fresh_env(root)
        source = env.pop("OA_KINGDOMS_GAME_DIR")
        env.pop("OA_GAME_DIR", None)
        run = run_choice(game, root, [RIGHT, ENTER],
                         ["--check-game-files", "--game-files-source", source, "--frames", "3"],
                         env, 240)
        text = run.stdout
        if (run.returncode or text.count("Not found") < 2 or text.count("Locate…") < 2 or
                "game-files check: kingdoms: passed" not in text or
                "game-files check: demo:" in text):
            fail_run("Neither game", run)
        print("Neither game opened Game files")


def demo_skip_reason():
    """Why the demo runs cannot start, or None when both optional files are present."""
    missing = []
    if kingdoms_demo_archive() is None:
        missing.append("OA_KINGDOMS_DEMO_DIR names no demo.hpi")
    if demo_installer_file() is None:
        missing.append("OA_DEMO_INSTALLER names no file")
    if not missing:
        return None
    return "skipped: " + "; ".join(missing)


def run_installed(game):
    """Both full installs, a missing Kingdoms folder, and key, pad and touch."""
    locate(game)
    neither(game)
    check(game, "key", "kingdoms", [{"kind": "key_down", "scancode": code} for code in (79, 40)])
    check(game, "pad", "totala", [{"kind": "pad_down", "button": name}
                                  for name in ("right", "left", "a")])
    check(game, "touch", "kingdoms", [{"kind": kind, "x": 1203, "y": 702}
                                      for kind in ("finger_down", "finger_up")])


def run_demos(game):
    """Demo only, Play the Demo, and Play the Demo with no demo. Skips without the files."""
    reason = demo_skip_reason()
    if reason:
        print(reason)
        raise SystemExit(SKIP)
    demo_only(game)
    play_the_demo(game)
    play_the_demo_without_one(game)


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[2] == "--demo":
        run_demos(sys.argv[1])
    else:
        run_installed(sys.argv[1])
