#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Go from the Kingdoms main menu to a battle with gamepad buttons alone.

The D-pad walks the controls in the order the screen file lists them, A clicks
the focused one, B is Escape and Start is Enter. The start also names the
machine's budgets on standard error.
"""

import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline


def pad(button):
    """One press and release of a gamepad button."""
    return [{"kind": "pad_down", "button": button}, {"kind": "pad_up", "button": button}]


def main():
    game = sys.argv[1]
    steps = [
        # From no focus, back reaches the last of Open Annihilation's marks.
        pad("left"),
        # The first control of mainmenu.gui is Play the Machine.
        pad("right"), pad("a"), [],
        # B leaves the skirmish setup as Escape does.
        pad("b"), [],
        pad("right"), pad("a"), [],
        # The room's controls in battlemenusingle.gui's order; down moves from
        # the side cell to the team cell below it.
        pad("right"), pad("right"), pad("right"), pad("right"), pad("right"), pad("down"),
        # Start presses the default button, as Enter does: Play.
        pad("start"), [], [],
    ]
    expected = [
        "Pad focus oa.settings",
        "Pad focus PlayComputer",
        "OA screen battlemenusingle",
        "OA screen mainmenu1",
        "Pad focus PlayComputer",
        "OA screen battlemenusingle",
        "Pad focus Play",
        "Pad focus Previous",
        "Pad focus PlayerColor",
        "Pad focus PlayerName",
        "Pad focus PlayerSide",
        "Pad focus PlayerTeam",
        "Ready for play.",
    ]
    with tempfile.TemporaryDirectory() as home:
        script = Path(home, "input.json")
        script.write_text(json.dumps({"steps": [
            {"frame": index + 2, "events": events} for index, events in enumerate(steps)
        ]}), encoding="utf-8")
        preferences = native_offline.ensure(Path(home, "preferences.conf"))
        command = [game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check",
                   "--preferences-file", str(preferences), "--input-events", str(script),
                   "--frames", str(len(steps) + 4)]
        env = dict(os.environ, HOME=home, XDG_DATA_HOME=str(Path(home) / "data"),
                   XDG_CONFIG_HOME=str(Path(home) / "config"), SDL_VIDEO_DRIVER="dummy",
                   SDL_AUDIO_DRIVER="dummy")
        run = subprocess.run(command, env=env, timeout=300, capture_output=True,
                             encoding="utf-8", errors="replace", check=False)
    lines = [line for line in run.stdout.splitlines()
             if line.startswith(("Pad focus ", "OA screen battlemenusingle",
                                 "OA screen mainmenu1", "Ready for play."))]
    failures = []
    if run.returncode:
        failures.append(f"the game ended with {run.returncode}")
    if lines != expected:
        failures.append(f"expected {expected}, got {lines}")
    budget = re.findall(r"^open-annihilation: device budget: (.+) \(terrain cache \d+ units\)$",
                        run.stderr, flags=re.M)
    if len(budget) != 1:
        failures.append(f"standard error names the device budget {len(budget)} times")
    if failures:
        print("\n".join(failures))
        print(run.stdout[-4000:], run.stderr[-2000:])
        return 1
    print(f"pad journey: {len(lines)} steps, device budget {budget[0]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
