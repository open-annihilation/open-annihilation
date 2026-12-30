# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Plumbing the native checks in this folder share."""
import argparse
import contextlib
from pathlib import Path
import queue
import socket
import subprocess
import sys
import tempfile
import threading
import time

import native_offline
from native_offline import Failure, RUNNER


def arguments(doc, **more):
    """Reads a check's command line: the game, its data and a folder for scratch files, which is made.

    more is each further option's name and add_argument's keywords for it.
    """
    parser = argparse.ArgumentParser(description=doc.strip().splitlines()[0])
    parser.add_argument("--native", type=Path, required=True, help="the open-annihilation program")
    parser.add_argument("--game-dir", type=Path, required=True, help="the installed game")
    parser.add_argument("--scratch-root", type=Path, default=Path(tempfile.gettempdir()),
                        help="where the check makes its scratch folder")
    for name, keywords in more.items():
        parser.add_argument("--" + name.replace("_", "-"), **keywords)
    args = parser.parse_args()
    for name, value in vars(args).items():
        if isinstance(value, Path):
            setattr(args, name, value.resolve())
    args.scratch_root.mkdir(parents=True, exist_ok=True)
    return args


def run(main, label):
    """Exits with main's status, or with 1 and the failure under the check's label."""
    try:
        sys.exit(main())
    except Failure as failure:
        print(f"{label}: {failure}", file=sys.stderr)
        sys.exit(1)


def free_port(address="127.0.0.1"):
    """Returns a UDP port of an address that nothing holds now."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        probe.bind((address, 0))
        return probe.getsockname()[1]


def show(output):
    """Prints what a game wrote, so that a failure carries it."""
    print(output, end="" if output.endswith("\n") or not output else "\n")


def require(condition, output, message):
    """Prints a game's output and raises Failure with the message unless the condition holds."""
    if not condition:
        show(output)
        raise Failure(message)


def fail(result, message):
    """Prints what a finished process wrote and raises Failure."""
    require(False, printed(result), message)


def printed(result):
    """Returns what a finished process wrote: its standard output, then its errors."""
    return result.stdout + result.stderr


def finished(command, *, cwd, timeout, environment=None, name="the program"):
    """Runs a program to its end and returns the finished process.

    When time runs out it prints the end of the output and raises Failure under the name.
    """
    try:
        return subprocess.run(
            [str(word) for word in command], cwd=cwd, timeout=timeout, check=False,
            env=native_offline.quiet_environment() if environment is None else environment,
            stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace")
    except subprocess.TimeoutExpired as expired:
        parts = [part if isinstance(part, str) else (part or b"").decode("utf-8", "replace")
                 for part in (expired.stdout, expired.stderr)]
        show("".join(parts)[-4000:])
        raise Failure(f"{name} did not end within {timeout} s") from None


def play(native, game_dir, workdir, name, *arguments, rows=None, user_folder=None, mod_dir=None,
         status=0, timeout=900, **variables):
    """Runs a game in a folder to its end and returns the finished process.

    name.conf there holds its preferences. rows are written to it beside the
    two that keep both online checks off, which stand alone in a file that is
    not there. name.txt keeps what the game printed. Raises Failure when it
    ends with another status; None allows any. variables are more of its
    environment.
    """
    preferences = workdir / f"{name}.conf"
    if rows is not None:
        preferences.write_text(native_offline.preferences_text(*rows), encoding="utf-8")
    folders = [word for option, folder in (("--mod-dir", mod_dir), ("--user-folder", user_folder))
               if folder is not None for word in (option, folder)]
    result = finished(
        [*RUNNER, native, "--game-dir", game_dir, *folders, "--skip-intro", "--mute",
         "--preferences-file", preferences, *arguments],
        cwd=workdir, timeout=timeout, environment=native_offline.quiet_environment(**variables),
        name=f"the {name} run")
    (workdir / f"{name}.txt").write_text(printed(result), encoding="utf-8")
    if status is not None and result.returncode != status:
        fail(result, f"the {name} run exited with {result.returncode}, not {status}")
    return result


def launch(native, game_dir, workdir, name, *arguments, **options):
    """Runs a game like play, whatever its end, and returns its status and what it printed."""
    result = play(native, game_dir, workdir, name, *arguments, status=None, **options)
    return result.returncode, printed(result)


def run_game(native, game_dir, workdir, *arguments, timeout):
    """Runs a game whose arguments name its preferences, and returns its status and what it printed."""
    result = finished([*RUNNER, native, "--game-dir", game_dir, "--skip-intro", "--mute", *arguments],
                      cwd=workdir, timeout=timeout)
    return result.returncode, printed(result)


class Running:
    """A game that runs beside the check, its output read line by line.

    timeout is how many seconds it may take to print a line the check waits
    for, or to end. piped is written to its standard input, which is then
    closed; "" leaves the pipe open and idle, and None gives it no input.
    """

    def __init__(self, name, command, *, cwd, timeout, piped=None):
        self.name = name
        self.timeout = timeout
        self.lines = []
        self._queue = queue.Queue()
        self._ended = False
        self.process = subprocess.Popen(
            command, cwd=cwd, env=native_offline.quiet_environment(),
            stdin=subprocess.DEVNULL if piped is None else subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        if piped:
            self.process.stdin.write(piped)
            self.process.stdin.close()
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.process.stdout:
            self._queue.put(line.rstrip("\n"))
        self._queue.put(None)

    def _take(self, timeout=0.0):
        """Moves the next line into self.lines, waiting up to timeout seconds; False if none came."""
        if self._ended:
            return False
        try:
            line = self._queue.get(block=timeout > 0, timeout=timeout or None)
        except queue.Empty:
            return False
        if line is None:
            self._ended = True
            return False
        self.lines.append(line)
        return True

    def drain(self):
        """Takes every line already read."""
        while self._take():
            pass

    def _take_rest(self):
        """Takes what an ended game printed last, which its reader can still be copying."""
        deadline = time.monotonic() + self.timeout
        while not self._ended and time.monotonic() < deadline:
            self._take(0.5)

    def wait_until(self, wanted, reached):
        """Waits until reached(self.lines) is true; wanted names that in the failure."""
        deadline = time.monotonic() + self.timeout
        while not reached(self.lines):
            if self._ended:
                raise Failure(f"{self.name} ended before: {wanted}")
            if time.monotonic() >= deadline:
                raise Failure(f"{self.name} never reached in {self.timeout} s: {wanted}")
            self._take(0.5)

    def wait_for(self, line):
        """Waits for a whole line of the output."""
        self.wait_until(line, lambda lines: line in lines)

    def found(self, pattern):
        """Returns the matches of a pattern in the lines, in order."""
        self.drain()
        return [match for match in map(pattern.search, self.lines) if match]

    def count(self, line):
        """Returns how many times the game wrote this line whole."""
        self.drain()
        return self.lines.count(line)

    def wait_end(self, status=0):
        """Waits for the game to end by itself, with that status."""
        try:
            ended = self.process.wait(timeout=self.timeout)
        except subprocess.TimeoutExpired:
            self.stop()
            raise Failure(f"{self.name} did not end within {self.timeout} s") from None
        self._take_rest()
        if ended != status:
            raise Failure(f"{self.name} exited with {ended}, not {status}")

    def stop(self):
        """Ends the game if it still runs, and reads the rest of its output."""
        if self.process.poll() is None:
            self.process.kill()
            self.process.wait()
        if self.process.stdin is not None and not self.process.stdin.closed:
            self.process.stdin.close()
        self._take_rest()

    def output(self):
        """Returns what the game printed, each line under its name."""
        self.drain()
        return "".join(f"{self.name}: {line}\n" for line in self.lines)


@contextlib.contextmanager
def stopped_at_end():
    """Yields a list for running games: all are stopped, and a failure prints what each printed."""
    games = []
    try:
        yield games
    except Exception:
        for game in games:
            game.stop()
            print(game.output(), end="")
        raise
    finally:
        for game in games:
            game.stop()
