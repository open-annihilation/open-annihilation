#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Show the Kingdoms test extension runs only while Kingdoms does.

The game is the path after --game. Kingdoms (--game kingdoms
--headless-check --skip-intro --mute) must exit 0, print the main-menu
report, leave standard error
empty but for the line that names the machine's budgets, and append "kingdoms extension: init" to the probe file. Total
Annihilation (--game totala --headless-check --skip-intro --mute, with
--game-dir) must exit 0, print the headless menu line, and leave its probe
file unwritten. Each
run has a HOME of its own. OA_KINGDOMS_GAME_DIR and OA_GAME_DIR come from
the environment. Built only with -DOA_KINGDOMS_EXTENSION_PROBE=ON.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

# The helpers live with the other native checks: importing native_offline
# gives each game run offline preferences and a private data folder.
_TOOLS = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(_TOOLS))
import native_offline  # noqa: E402,F401

INIT_LINE = "kingdoms extension: init\n"
MENU_LINE = "native check: main menu open, 0 dialogs over it"


def run_game(game, arguments, home, probe):
    """Run the game once. Returns the completed process."""
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    probe.unlink(missing_ok=True)
    environment = dict(os.environ, HOME=str(home), OA_KINGDOMS_EXTENSION_PROBE=str(probe))
    return subprocess.run(
        [game, *arguments], capture_output=True, env=environment, timeout=110, check=False
    )


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--scratch", required=True, help="a folder this check may empty")
    args = parser.parse_args(argv)
    if not os.environ.get("OA_KINGDOMS_GAME_DIR"):
        print("check_native_kingdoms_probe: OA_KINGDOMS_GAME_DIR is unset")
        return 1
    if not os.environ.get("OA_GAME_DIR"):
        print("check_native_kingdoms_probe: OA_GAME_DIR is unset")
        return 1

    scratch = Path(args.scratch)
    failures = []
    kingdoms = run_game(
        args.game,
        ["--game", "kingdoms", "--headless-check", "--skip-intro", "--mute"],
        scratch / "kingdoms-home",
        scratch / "kingdoms-called",
    )
    kingdoms_out = kingdoms.stdout.decode("utf-8", "replace")
    kingdoms_err = re.sub(r"^open-annihilation: device budget: [^\n]*\n", "",
                          kingdoms.stderr.decode("utf-8", "replace"), flags=re.M)
    called = (scratch / "kingdoms-called").read_text(encoding="utf-8") if (
        scratch / "kingdoms-called"
    ).is_file() else ""
    if kingdoms.returncode != 0:
        failures.append(f"Kingdoms ended with {kingdoms.returncode}, not 0")
    if "Total Annihilation: Kingdoms\n" not in kingdoms_out or "\nmain menu\n" not in kingdoms_out:
        failures.append("Kingdoms did not print the main-menu report")
    if kingdoms_err:
        failures.append("Kingdoms wrote to standard error")
    if called != INIT_LINE:
        failures.append(f"the Kingdoms probe file is {called!r}, not the init line")

    totala = run_game(
        args.game,
        ["--game", "totala", "--headless-check", "--skip-intro", "--mute", "--game-dir",
         os.environ["OA_GAME_DIR"]],
        scratch / "totala-home",
        scratch / "totala-called",
    )
    totala_out = totala.stdout.decode("utf-8", "replace")
    totala_err = totala.stderr.decode("utf-8", "replace")
    if totala.returncode != 0:
        failures.append(f"Total Annihilation ended with {totala.returncode}, not 0")
    if MENU_LINE not in totala_out:
        failures.append("Total Annihilation did not open the main menu")
    if "kingdoms extension:" in totala_out or "kingdoms extension:" in totala_err:
        failures.append("Total Annihilation printed the Kingdoms probe")
    if (scratch / "totala-called").exists():
        failures.append("Total Annihilation wrote the probe file")
    if failures:
        for failure in failures:
            print(f"check_native_kingdoms_probe: {failure}")
        print(f"Kingdoms standard output:\n{kingdoms_out}Kingdoms standard error:\n{kingdoms_err}", end="")
        print(f"Total Annihilation standard output:\n{totala_out}", end="")
        print(f"Total Annihilation standard error:\n{totala_err}", end="")
        return 1
    print("check_native_kingdoms_probe: Kingdoms called the extension; Total Annihilation did not")
    return 0


if __name__ == "__main__":
    sys.exit(main())
