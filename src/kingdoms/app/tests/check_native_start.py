#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Run the game once and hold it to what a Kingdoms start must do.

The game runs with the arguments after --, in a HOME of its own that is
emptied first, so it reads and writes nothing of the user's, and without
the environment variables --unset names. The check
fails unless the exit status is --status, standard output is the whole of
the --stdout file and standard error the whole of the --stderr file (no
file: nothing at all), and the file --absent names was not written.
"""
import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path


def read_expected(path):
    """Returns the text a stream must hold: the file's, or nothing without one."""
    return Path(path).read_text(encoding="utf-8") if path else ""


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--status", type=int, required=True, help="the exit status the game must end with")
    parser.add_argument("--stdout", help="the file standard output must equal")
    parser.add_argument("--stderr", help="the file standard error must equal")
    parser.add_argument("--absent", help="a file the game must not write")
    parser.add_argument("--home", required=True, help="the game's HOME, emptied first")
    parser.add_argument("--unset", action="append", default=[], help="an environment variable the game runs without")
    parser.add_argument("command", nargs=argparse.REMAINDER, help="-- then the game and its arguments")
    args = parser.parse_args(argv)
    command = args.command[1:] if args.command[:1] == ["--"] else args.command
    if not command:
        parser.error("the game and its arguments follow --")

    home = Path(args.home)
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    if args.absent:
        Path(args.absent).unlink(missing_ok=True)
    environment = dict(os.environ, HOME=str(home))
    for name in args.unset:
        environment.pop(name, None)
    run = subprocess.run(command, capture_output=True, env=environment, timeout=110, check=False)
    out = run.stdout.decode("utf-8", "replace")
    err = run.stderr.decode("utf-8", "replace")

    failures = []
    if run.returncode != args.status:
        failures.append(f"the game ended with {run.returncode}, not {args.status}")
    if out != read_expected(args.stdout):
        failures.append(f"standard output differs from {args.stdout or 'nothing'}")
    if err != read_expected(args.stderr):
        failures.append(f"standard error differs from {args.stderr or 'nothing'}")
    if args.absent and Path(args.absent).exists():
        failures.append(f"the game wrote {args.absent}")
    if failures:
        for failure in failures:
            print(f"check_native_start: {failure}")
        print(f"standard output:\n{out}standard error:\n{err}", end="")
        return 1
    print(f"check_native_start: status {run.returncode}, standard output and standard error as expected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
