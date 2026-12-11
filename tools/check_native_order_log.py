#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""An order log of two built-in seats repeats, and the match does not change.

Two built-in players play Ashap Plateau at seed 4242 for 1800 ticks. The
order log is written twice. Both files are the same, both seats give orders,
and the digest matches a run that writes no log.
"""

import argparse
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import native_offline

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through; empty runs the executable directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))

MAP = "Ashap Plateau"
SEED = "4242"
TICKS = "1800"
RUN_TIMEOUT_SECONDS = 300

DIGEST = re.compile(r"^brain match: digest ([0-9a-f]{16})$")
ORDER_NAMES = {
    "move",
    "patrol",
    "attack",
    "attack_ground",
    "guard",
    "build",
    "reclaim",
    "repair",
    "capture",
    "resurrect",
    "dgun",
    "stop",
    "wait",
    "self_destruct",
    "on",
    "off",
    "stance",
}


class ScriptFailure(Exception):
    """A play that did not do what the check asked."""


def fresh_preferences(path):
    """A preferences file with no remembered skirmish."""
    path.write_text(
        "open-annihilation-preferences 1\n"
        "\"open-annihilation.update-check\" \"never\"\n"
        "\"open-annihilation.content-updates\" \"never\"\n",
        encoding="utf-8",
    )


def launch(native, game_dir, work, user, preferences, extra):
    """Runs one brain match. Returns the status and the combined output."""
    environment = dict(
        os.environ,
        SDL_VIDEO_DRIVER="dummy",
        SDL_AUDIO_DRIVER="dummy",
    )
    command = [
        *RUNNER,
        str(native),
        "--game-dir",
        str(game_dir),
        "--skip-intro",
        "--mute",
        "--preferences-file",
        str(preferences),
        "--user-folder",
        str(user),
        *extra,
    ]
    result = subprocess.run(
        command,
        cwd=work,
        env=environment,
        timeout=RUN_TIMEOUT_SECONDS,
        check=False,
        capture_output=True,
        text=True,
        errors="replace",
    )
    return result.returncode, result.stdout + result.stderr


def require(condition, output, message):
    """Stops the check when a play did not do what it should."""
    if condition:
        return
    print(output, end="" if output.endswith("\n") or output == "" else "\n")
    raise ScriptFailure(message)


def play(native, game_dir, work, user, name, extra):
    """One fresh preferences file and one run. Returns status and output."""
    preferences = work / f"{name}.conf"
    fresh_preferences(preferences)
    return launch(native, game_dir, work, user, preferences, extra)


def match_command(extra):
    """The shared headless command, plus the file this play writes."""
    return [
        "--headless-check",
        "--brain-match",
        "builtin,builtin",
        "--brain-map",
        MAP,
        "--seed",
        SEED,
        "--match-ticks",
        TICKS,
        *extra,
    ]


def digest_of(output):
    """The match report's digest, or None when that line is absent."""
    for line in output.splitlines():
        found = DIGEST.match(line)
        if found:
            return found.group(1)
    return None


def log_ok(path, output):
    """The order log: a header, then orders from both built-in seats."""
    text = path.read_bytes()
    require(b"\r" not in text, output, "the order log is not plain line feeds")
    lines = text.decode("utf-8").splitlines()
    require(len(lines) > 1, output, "the order log has no orders")
    header = json.loads(lines[0])
    require(header["kind"] == "header" and header["format"] == 1, output, "the header kind is wrong")
    require(header["map"] == MAP and header["seed"] == int(SEED), output, "the header map or seed is wrong")
    seats = header["seats"]
    require(len(seats) == 2, output, f"the header has {len(seats)} seats")
    require(
        seats[0] == {"seat": 1, "controller": "builtin", "brain": None},
        output,
        f"seat 1 was {seats[0]!r}",
    )
    require(
        seats[1] == {"seat": 2, "controller": "builtin", "brain": None},
        output,
        f"seat 2 was {seats[1]!r}",
    )
    seen = set()
    for line in lines[1:]:
        order = json.loads(line)
        require(order["kind"] == "order", output, f"a line was {order.get('kind')!r}")
        require(isinstance(order["tick"], int) and order["tick"] >= 0, output, "a tick is not a count")
        require(order["seat"] in (1, 2), output, f"an order seat was {order['seat']!r}")
        require(isinstance(order["unit"], int), output, "a unit is not a number")
        require(isinstance(order["type"], str) and order["type"], output, "a type name is empty")
        require(isinstance(order["order"], str) and order["order"], output, "an order name is empty")
        if order["order"] not in ORDER_NAMES:
            require(order["order"][:1].isalpha(), output, f"an order name was {order['order']!r}")
        require(isinstance(order["x"], int) and isinstance(order["z"], int), output, "a point is not whole")
        require(order["target"] is None or isinstance(order["target"], int), output, "a target is not a unit")
        require(order["build"] is None or isinstance(order["build"], str), output, "a build is not a type")
        require(order["queued"] in (True, False), output, "queued is not true or false")
        if order["order"] == "build" and order["build"] is not None:
            require(order["build"], output, "a build name is empty")
        seen.add(order["seat"])
    require(seen == {1, 2}, output, f"order seats were {sorted(seen)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--scratch-root", type=Path)
    arguments = parser.parse_args()
    native = arguments.native.resolve()
    game_dir = arguments.game_dir.resolve()
    if arguments.scratch_root:
        arguments.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="F03-order-log-", dir=arguments.scratch_root) as scratch:
        work = Path(scratch)
        user = work / "empty-user"
        user.mkdir()
        first_log = work / "first.jsonl"
        status, first_out = play(
            native,
            game_dir,
            work,
            user,
            "first",
            match_command(["--order-log", str(first_log)]),
        )
        require(status == 0, first_out, f"the first play exited {status}")
        first_digest = digest_of(first_out)
        require(first_digest is not None, first_out, "the first digest is missing")
        log_ok(first_log, first_out)

        second_log = work / "second.jsonl"
        status, second_out = play(
            native,
            game_dir,
            work,
            user,
            "second",
            match_command(["--order-log", str(second_log)]),
        )
        require(status == 0, second_out, f"the second play exited {status}")
        require(digest_of(second_out) == first_digest, second_out, "the two digests differ")
        require(second_log.read_bytes() == first_log.read_bytes(), second_out, "the order logs differ")

        status, plain_out = play(native, game_dir, work, user, "plain", match_command([]))
        require(status == 0, plain_out, f"the play without a log exited {status}")
        require(digest_of(plain_out) == first_digest, plain_out, "the digest changed when no log was written")

    print("order log check: two plays agree, both seats order, and the digest is unchanged")


if __name__ == "__main__":
    try:
        main()
    except ScriptFailure as failure:
        print(f"order log check: {failure}")
        raise SystemExit(1) from None
