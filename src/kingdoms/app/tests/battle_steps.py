#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Run installed Kingdoms menu and battle steps in an isolated offline profile."""

import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline


def click(x, y):
    """Move before pressing and releasing at the same point."""
    return [{"kind": "pointer_move", "x": x, "y": y}, {"kind": "button_down"}, {"kind": "button_up"}]


def secondary(x, y):
    """Click with the secondary pointer button."""
    move, press, release = click(x, y)
    return [move, dict(press, button="right"), dict(release, button="right")]


def key(code, scan):
    """Press and release a keyboard key."""
    return [{"kind": kind, "keycode": code, "scancode": scan} for kind in ("key_down", "key_up")]


# The display expands RGB565 samples with a zero low green bit.
DARIEN_FRAME = "316d9dfe8ae491ce6782b505640f03b2259dae35aead24e858a6780b09f332a0"


def darien_steps():
    """Choose Walk and start the first chapter of the Book of Darien."""
    shift_down, shift_up = key(1073742049, 225)
    player = click(199, 138) + [shift_down] + key(119, 26) + [shift_up]
    player += key(97, 4) + key(108, 15) + key(107, 14)
    door = click(320, 300)
    ok = click(501, 374)
    start = click(562, 431) + key(27, 41)  # Skip the chapter movie.
    return [door, player, ok, start]


def check(command, name, steps, digest, *facts, moves=(), display=None, turned=False, snapshot=False,
          region=None, preferences=None, preferences_file=None, size=(640, 480), menu=None,
          timeout=60):
    """Pin the entire native PPM and verify the matching report from this run."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        picture = home / "frame.ppm"
        inputs = home / "events.json"
        events = [{"frame": i, "events": step} for i, step in enumerate(steps, 1) if step]
        script = {"steps": events}
        if menu:
            script["menu"] = menu
        if display:
            script.update(display)
        if moves:
            script["moves"] = [dict(tick=t, slot=slot, x=x, z=z) for t, slot, x, z in moves]
        inputs.write_text(json.dumps(script), encoding="utf-8")
        capture = ["--snapshot", picture] if digest is not None or turned or snapshot or region else []
        profile = native_offline.ensure(preferences_file or home / "preferences.conf")
        if preferences:
            with profile.open("a", encoding="utf-8") as file:
                for option, value in preferences.items():
                    print(json.dumps(option), json.dumps(str(value)), file=file)
        result = subprocess.run(
            [*command, "--preferences-file", profile,
             "--frames", str(len(steps)), "--input-events", inputs, *capture],
            env=dict(os.environ, HOME=folder, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            capture_output=True, timeout=timeout, check=False,
        )
        report = result.stdout.decode("cp1252", errors="replace")
        if result.returncode or result.stderr:
            sys.exit(f"{name} exited {result.returncode}\n{report}\n{result.stderr!r}")
        for fact in facts:
            if fact not in report:
                sys.exit(f"{name} missing {fact!r}\n{report}")
        if turned or snapshot or region:
            from check_native_start import ppm_size, region_digest

            data = picture.read_bytes()
            if ppm_size(data) != size:
                sys.exit(f"{name} has the wrong picture size")
            if region:
                x, y, width, height, expected = region
                actual = region_digest(data, size[0], x, y, width, height)
                if actual != expected:
                    sys.exit(f"{name} region {region[:4]} has digest {actual}, expected {expected}")
        if digest is None:
            return report
        actual = hashlib.sha256(picture.read_bytes()).hexdigest()
        if actual != digest:
            sys.exit(f"{name} frame {actual} differs from {digest}\n{report}")
        print(name, actual)
        return report
