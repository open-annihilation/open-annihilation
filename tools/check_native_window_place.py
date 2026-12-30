#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that a window opens again at the size it was left.

The game starts twice on the dummy video driver with --check-window-place.
The first start saves a window that fits the display. The second start must
open at that size and say so. A run with --resolution, and a run with -d,
must leave the saved place byte for byte and say the command line was kept.
"""
import native_check
from native_offline import Failure, preferences_text

RUN_TIMEOUT = 180
PLACE_KEY = "open-annihilation.window-place"


def run_game(native, game_dir, workdir, preferences, extra):
    """Starts one check and returns its combined output and status."""
    output = native_check.printed(native_check.play(
        native, game_dir, workdir, preferences.stem, "--check-window-place", *extra, timeout=RUN_TIMEOUT))
    return output


def place_line(output, label):
    """Returns the size text of the window-place line `label` names."""
    prefix = f"open-annihilation: window place: {label} "
    for line in output.splitlines():
        if line.startswith(prefix):
            return line[len(prefix) :]
    print(output, end="")
    raise Failure(f"no window place line saying {label}")


def write_place(preferences, value):
    """Writes a preferences file whose only entry is the window place."""
    preferences.write_text(
        preferences_text() +
        f'"{PLACE_KEY}" "{value}"\n',
        encoding="utf-8",
    )


def main():
    args = native_check.arguments(__doc__)
    native = args.native
    game_dir = args.game_dir
    workdir = args.scratch_root / "native-window-place"
    workdir.mkdir(parents=True, exist_ok=True)
    preferences = workdir / "window-place.conf"
    if preferences.exists():
        preferences.unlink()
    saved = place_line(run_game(native, game_dir, workdir, preferences, []), "saved")
    stored = preferences.read_bytes()
    opened = place_line(run_game(native, game_dir, workdir, preferences, []), "opened")
    if opened != saved:
        raise Failure(f"opened {opened} after saving {saved}")
    if preferences.read_bytes() != stored:
        raise Failure("the second start rewrote the saved place")

    command = workdir / "command-line.conf"
    write_place(command, "window 800x600 at 10,20 on 0,0,1920,1080")
    before = command.read_bytes()
    kept = run_game(native, game_dir, workdir, command, ["--resolution", "640x480"])
    if "open-annihilation: window place: command line kept" not in kept.splitlines():
        print(kept, end="")
        raise Failure("--resolution did not keep the command line")
    if command.read_bytes() != before:
        raise Failure("--resolution rewrote the saved place")

    write_place(command, "full-screen on 0,0,1920,1080 window 800x600 at 10,20")
    before = command.read_bytes()
    kept = run_game(native, game_dir, workdir, command, ["-d"])
    if "open-annihilation: window place: command line kept" not in kept.splitlines():
        print(kept, end="")
        raise Failure("-d did not keep the command line")
    if command.read_bytes() != before:
        raise Failure("-d rewrote the saved place")


if __name__ == "__main__":
    native_check.run(main, "native-window-place")
