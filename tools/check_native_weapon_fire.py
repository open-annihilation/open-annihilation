#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that a unit fires a weapon past 255 at a unit and a feature.

Two headless skirmishes of one seed, over the mod directory, must each exit
0 and print the weapon-fire lines for the named type and weapon. The two
runs print the same lines and write byte-identical trace files.
"""
from pathlib import Path
import tempfile

import native_check


TICKS = 600
SEED = 4242


def fire_lines(text):
    return [line for line in text.splitlines() if line.startswith("weapon fire check:")]


def skirmish(native, game_dir, workdir, mod_dir, unit_type, trace):
    return native_check.play(
        native, game_dir, workdir, "preferences", "--headless-check", "--match-ticks", TICKS,
        "--seed", SEED, "--weapon-fire-check", unit_type, "--trace-digest", trace,
        rows=(), mod_dir=mod_dir, status=None, timeout=600)


def require_ok(result, name):
    if result.returncode != 0:
        print(result.stdout + result.stderr, end="")
        raise SystemExit(f"{name} exited with {result.returncode}")
    return result.stdout + result.stderr


def require_weapon(lines, unit_type, weapon):
    text = "\n".join(lines)
    needed = (
        f"weapon fire check: {unit_type} fires weapon {weapon}",
        f"shots of weapon {weapon}",
        "weapon fire check: unit T took ",
        f"weapon fire check: weapon {weapon} hit the feature at ",
        "weapon fire check: tick ",
    )
    missing = [line for line in needed if line not in text]
    if missing:
        raise SystemExit(f"missing {missing} in:\n{text}")
    if " digest " not in text:
        raise SystemExit(f"missing the digest line in:\n{text}")


def main():
    args = native_check.arguments(
        __doc__,
        mod_dir={"type": Path, "required": True},
        type={"required": True},
        weapon={"required": True})
    native = args.native
    game_dir = args.game_dir
    mod_dir = args.mod_dir
    if not mod_dir.is_dir():
        raise SystemExit(f"{mod_dir} is not a directory")
    with tempfile.TemporaryDirectory(
        prefix="native-weapon-fire-", dir=args.scratch_root
    ) as temporary:
        root = Path(temporary)
        lines = []
        traces = []
        for index in (1, 2):
            workdir = root / f"run-{index}"
            workdir.mkdir()
            trace = workdir / "trace.bin"
            output = require_ok(
                skirmish(native, game_dir, workdir, mod_dir, args.type, trace),
                f"run {index}",
            )
            found = fire_lines(output)
            require_weapon(found, args.type, args.weapon)
            if not trace.is_file():
                raise SystemExit(f"run {index} wrote no trace")
            lines.append(found)
            traces.append(trace.read_bytes())
        if lines[0] != lines[1]:
            raise SystemExit(f"the runs printed different lines:\n{lines[0]}\n{lines[1]}")
        if traces[0] != traces[1]:
            raise SystemExit("the runs wrote different traces")
    print(
        f"native weapon fire: {args.type} fires weapon {args.weapon} twice, "
        "one digest and one trace"
    )


if __name__ == "__main__":
    native_check.run(main, "weapon fire")
