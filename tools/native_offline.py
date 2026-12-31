#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Offline preferences and a private data folder for a script that starts the game.

Importing this module wraps subprocess.run and the start of every
subprocess.Popen. Popen stays the class it was, so a class derived from it, as
asyncio's on Windows, is wrapped too, before this import or after it. A command
that starts the game gains the flags from flags() when it does not already
carry them, and the bytes subprocess.run captures from it on Windows have
Unix line ends. A preferences file that is already there is left as the script
wrote it, so a loopback feed can keep the update check on. A file that is
absent is written with the update check at never and the catalogue check at
never, or at library when the command enters the Boneyards with -y.

A HOME a launch is given also becomes its CFFIXED_USER_HOME. macOS finds the
Documents and Application Support folders by that name and not by HOME, so
without it the game reads and writes the player's own files.
"""

import contextlib
import functools
import hashlib
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

_RUN = subprocess.run
_POPEN_START = subprocess.Popen.__init__

_LEAVE_UPDATE = (
    "--update-feed",
    "--check-engine-feed",
    "--check-update-offer",
    "--check-update-download",
    "--check-first-run",
    "--check-setup-window",
)

# Set in a launch's environment by a check that wrote the offline preferences
# (ensure) where its private home keeps the player's own, so that the game runs
# as a player's does and keeps its records beside them.
OWN_PROFILE = "OA_CHECK_OWN_PROFILE"

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through; empty runs it directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))

# What a check's own time limits are multiplied by, for a build that runs slowly.
TIMEOUT_SCALE = max(1.0, float(os.environ.get("OA_TEST_TIMEOUT_SCALE") or 1))


class Failure(Exception):
    """A native check found the game doing something else than it should."""


def preferences_of(*rows):
    """The text of a preferences file that holds those (key, value) rows."""
    def quoted(text):
        return '"' + str(text).replace("\\", "\\\\").replace('"', '\\"') + '"'

    lines = ["open-annihilation-preferences 1", *(f"{quoted(key)} {quoted(value)}" for key, value in rows)]
    return "\n".join(lines) + "\n"


def preferences_text(*rows, catalogue="never"):
    """The preferences text for a launch that must not fetch a catalogue, with more (key, value) rows."""
    return preferences_of(("open-annihilation.update-check", "never"),
                          ("open-annihilation.content-updates", catalogue), *rows)


def ensure(path, catalogue="never"):
    """Writes the offline preferences when the file is absent. Returns the path."""
    target = Path(path)
    if not target.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(preferences_text(catalogue=catalogue), encoding="utf-8")
    return target


def quiet_environment(**variables):
    """This process's environment for a game that shows no window and plays no sound, with more variables."""
    quiet = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software")
    quiet.update(variables)
    return quiet


def folders_in(home, data="data"):
    """The variables that give a launch its home, its data folder of that name and its settings in one folder."""
    return {"HOME": str(home), "XDG_DATA_HOME": str(Path(home) / data), "XDG_CONFIG_HOME": str(Path(home) / "config")}


def flags(preferences, data_dir, catalogue="never"):
    """The --preferences-file and --data-dir arguments for one launch.

    The preferences file is written when it is absent. The data folder is
    created. catalogue is never or library.
    """
    ensure(preferences, catalogue)
    data = Path(data_dir)
    data.mkdir(parents=True, exist_ok=True)
    return ["--preferences-file", str(preferences), "--data-dir", str(data)]


def _text(command):
    if isinstance(command, (str, bytes)):
        return None
    try:
        return [str(argument) for argument in command]
    except TypeError:
        return None


def _game(arguments):
    # oa-tool reads the game's data too, and starts nothing.
    if any(Path(argument).name in ("oa-tool", "oa-tool.exe") for argument in arguments[:len(RUNNER) + 1]):
        return False
    if "--game-dir" in arguments or "--fark" in arguments or "--headless-check" in arguments:
        return True
    if not arguments:
        return False
    return Path(arguments[0]).name in ("open-annihilation", "open-annihilation.exe")


def _catalogue(arguments):
    if "-y" in arguments or any("enter-boneyards" in argument for argument in arguments):
        return "library"
    return "never"


def _last_flag(arguments, flag):
    """The argument after the last flag. A later flag replaces an earlier one."""
    value = None
    for index, argument in enumerate(arguments):
        if argument == flag and index + 1 < len(arguments):
            value = arguments[index + 1]
    return value


def apply(command, env=None):
    """Returns the command with offline flags added when it starts the game."""
    arguments = _text(command)
    if arguments is None or not _game(arguments):
        return command
    if "--version" in arguments and "--game-dir" not in arguments:
        return command
    if any(flag in arguments for flag in ("--check-first-run", "--check-setup-window")):
        return command
    if env and env.get(OWN_PROFILE):
        return command
    catalogue = _catalogue(arguments)
    leave_update = any(flag in arguments for flag in _LEAVE_UPDATE)
    preferences = _last_flag(arguments, "--preferences-file")
    extra = []
    if "--data-dir" not in arguments and not any(argument.startswith("--data-dir=") for argument in arguments):
        if preferences is None:
            preferences = str(Path.cwd() / "offline.conf")
            if not leave_update:
                extra.extend(["--preferences-file", preferences])
        # A check of Kingdoms gives it a private home, which holds its data folder.
        if _last_flag(arguments, "--game") != "kingdoms":
            data_dir = str(Path(preferences).parent / "offline-data") if preferences else str(Path.cwd() / "offline-data")
            Path(data_dir).mkdir(parents=True, exist_ok=True)
            # A launch with a private home can already have selected this
            # very directory through its environment.
            if not env or env.get("XDG_DATA_HOME") != data_dir:
                extra.extend(["--data-dir", data_dir])
        elif os.name == "nt" and env and "HOME" in env:
            # Windows finds the data folder by the account, whatever HOME says,
            # so every check would share one. This is its place in a home on Linux.
            data_dir = Path(env.get("XDG_DATA_HOME") or Path(env["HOME"]) / ".local" / "share") / "open-annihilation"
            data_dir.mkdir(parents=True, exist_ok=True)
            extra.extend(["--data-dir", str(data_dir)])
    if preferences and not leave_update:
        ensure(preferences, catalogue)
    if not extra:
        return command
    return list(command) + extra


def with_room(command, size):
    """The command with no room for a file of `size` bytes, as on a full disk.

    A write past the limit fails; every file well below it is written. Only for
    a system with a POSIX shell, whose limit counts blocks of 512 or 1024 bytes.
    """
    return ["sh", "-c", 'trap "" XFSZ; ulimit -f "$0"; exec "$@"', str(size // 2048), *command]


def private_home(env=None):
    """Returns the environment of a launch, with macOS's name for its HOME too."""
    env = dict(os.environ if env is None else env)
    if "HOME" in env:
        env.setdefault("CFFIXED_USER_HOME", env["HOME"])
    return env


def link(item, place):
    """Makes a symbolic link at a place, and returns False where the system made none.

    A Windows account may not be allowed to make one, and Wine reports one that
    is not there. Every other system must make it.
    """
    place = Path(place)
    try:
        place.symlink_to(item, target_is_directory=(place.parent / item).is_dir())
    except OSError:
        if os.name != "nt":
            raise
    return os.path.lexists(place)


def bring_in(item, place):
    """Puts a file or folder of a game at another place, and leaves the game as it is.

    A link does it. Where the system makes none, files are hard links, and
    copies when they come from another drive: one copy of each file serves
    every check.
    """
    item, place = Path(item), Path(place)
    if link(item, place):
        return
    if item.is_dir():
        place.mkdir()
        for entry in item.iterdir():
            bring_in(entry, place / entry.name)
        return
    try:
        os.link(item, place)
        return
    except OSError:
        copy = _copy_for_links(item)
    try:
        os.link(copy, place)
    except OSError:  # the place is on another drive than the folder for temporary files
        shutil.copyfile(item, place)  # not the copy: Windows refuses it while another check puts it there


def _copy_for_links(item):
    """A copy of a file of a game in the folder for temporary files, made once."""
    facts = item.stat()
    name = f"{hashlib.sha256(os.fsencode(item)).hexdigest()[:16]}-{facts.st_size}-{facts.st_mtime_ns}"
    copy = Path(tempfile.gettempdir()) / "oa-game-files" / name
    if not copy.exists():
        copy.parent.mkdir(exist_ok=True)
        own = copy.with_name(f"{name}.{os.getpid()}-{threading.get_ident()}")
        shutil.copyfile(item, own)
        try:
            own.rename(copy)
        except OSError:  # another check made it meanwhile
            own.unlink()
    return copy


@contextlib.contextmanager
def own_folders(home):
    """The folders where a player whose home this is keeps the preferences and the documents.

    Windows finds both by the account, whatever HOME says. A check uses them
    there only while the account has no preferences, so never a player's own:
    otherwise this yields None. What a check puts under the documents it removes
    itself. Such a check runs alone on Windows (RUN_SERIAL).
    """
    home = Path(home)
    if os.name != "nt":
        if sys.platform == "darwin":
            folder = home / "Library" / "Application Support" / "net.coreprime.open-annihilation"
        else:
            folder = home / "config" / "open-annihilation"
        folder.mkdir(parents=True, exist_ok=True)
        yield folder, home / "Documents"
        return
    folder = _windows_folder(28) / "CorePrime" / "Open Annihilation"  # Local AppData
    kept = folder / "preferences.conf", folder / "renderer-state.conf"
    fresh = not folder.exists()
    if kept[0].exists():
        print("left out: this account has a player's own preferences", flush=True)
        yield None
        return
    folder.mkdir(parents=True, exist_ok=True)
    kept[1].unlink(missing_ok=True)
    try:
        yield folder, _windows_folder(5)  # Documents
    finally:
        for file in kept:
            file.unlink(missing_ok=True)
        if fresh:
            shutil.rmtree(folder, ignore_errors=True)


def _windows_folder(identifier):
    """The place of one of the account's folders, by the number Windows gives it."""
    import ctypes

    place = ctypes.create_unicode_buffer(260)
    if ctypes.windll.shell32.SHGetFolderPathW(None, identifier, None, 0, place):
        raise OSError(f"Windows names no folder {identifier}")
    return Path(place.value)


@contextlib.contextmanager
def unwritable(folder):
    """Lets the game change no file of a folder until the block ends.

    A folder's permissions do that, though not for the administrator. Windows
    has none for it, and refuses to replace a file that a program has open.
    """
    folder = Path(folder)
    if os.name == "nt":
        with contextlib.ExitStack() as held:
            for item in folder.iterdir():
                if item.is_file():
                    held.enter_context(item.open("rb"))
            yield
        return
    folder.chmod(0o555)
    try:
        yield
    finally:
        folder.chmod(0o755)


def _unix_lines(output):
    """Captured bytes with one line feed at each line's end, as text mode reads them."""
    return output.replace(b"\r\n", b"\n") if isinstance(output, bytes) else output


def _wrap_run(command, *args, **kwargs):
    arguments = _text(command)
    game = arguments is not None and _game(arguments)
    command = apply(command, kwargs.get("env"))
    kwargs["env"] = private_home(kwargs.get("env"))
    if kwargs.get("timeout"):
        kwargs["timeout"] *= TIMEOUT_SCALE
    result = _RUN(command, *args, **kwargs)
    # Windows ends each line the game prints with a carriage return as well.
    if game and os.name == "nt":
        result.stdout, result.stderr = _unix_lines(result.stdout), _unix_lines(result.stderr)
    return result


def _wrap_popen_start(self, args, *rest, **kwargs):
    args = apply(args, kwargs.get("env"))
    kwargs["env"] = private_home(kwargs.get("env"))
    _POPEN_START(self, args, *rest, **kwargs)


if os.name == "nt":
    # Windows removes no file that a program has open. Hard links to one file
    # of a game are that file, so another check's game may have it open. What
    # is left in the folder for temporary files is a name, not a copy.
    tempfile.TemporaryDirectory = functools.partial(tempfile.TemporaryDirectory, ignore_cleanup_errors=True)

subprocess.run = _wrap_run
subprocess.Popen.__init__ = _wrap_popen_start
