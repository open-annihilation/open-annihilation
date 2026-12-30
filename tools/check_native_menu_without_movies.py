#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that the installation offers its movies without its Data folder.

The rules for game data with no movies, which gray out INTRO, hide Credits
and end a won campaign with a notice instead of the ending movies, belong to
data such as the Total Annihilation demo (1997). An installation of the game
keeps its movies' menu entries and ending whether or not its Data folder
holds the movies, since its game disc's archives are there.

The game starts headless twice, with --skip-intro --frames 60 on the dummy
SDL drivers: once on the installation --game-dir names, and once on a scratch
folder that links to everything in it but its Data folder. Both must end
with status 0, say that the game offers movies, and draw the same main menu,
byte for byte.

Where the scratch folder cannot link to the installation's files, the check
prints one line and exits with 77, which ctest reports as skipped.
"""
from pathlib import Path
import tempfile

import native_check
from native_check import require
from native_offline import Failure

# ctest's SKIP_RETURN_CODE.
SKIP = 77
# The folder of the installation that holds the movies, matched in any case.
MOVIE_FOLDER = "data"
# What a headless run prints when the game offers movies.
OFFERS_MOVIES = "native check: the game offers movies"
FRAMES = "60"
RUN_TIMEOUT = 900


def main_menu(native, game_dir, workdir, name):
    """Starts open-annihilation headless on `game_dir`; returns the main menu it drew, as PPM bytes."""
    snapshot = workdir / f"{name}.ppm"
    result = native_check.play(native, game_dir, workdir, name, "--headless-check", "--frames", FRAMES,
                               "--snapshot", snapshot, timeout=RUN_TIMEOUT)
    require(OFFERS_MOVIES in native_check.printed(result).splitlines(), native_check.printed(result),
            f"the {name} folder does not offer the game's movies")
    if not snapshot.is_file():
        raise Failure(f"open-annihilation drew no main menu for the {name} folder")
    return snapshot.read_bytes()


def main():
    args = native_check.arguments(__doc__)
    native = args.native
    game_dir = args.game_dir
    with tempfile.TemporaryDirectory(prefix="native-menu-without-movies-", dir=args.scratch_root) as scratch:
        workdir = Path(scratch)
        without_movies = workdir / "without-movies"
        without_movies.mkdir()
        try:
            for entry in game_dir.iterdir():
                if entry.name.lower() != MOVIE_FOLDER:
                    (without_movies / entry.name).symlink_to(entry, target_is_directory=entry.is_dir())
        except OSError as error:
            print(f"skipped the menu check without movies: cannot link to the installation's files ({error})")
            return SKIP
        installed = main_menu(native, game_dir, workdir, "installation")
        linked = main_menu(native, without_movies, workdir, "without-movies")
        if installed != linked:
            raise Failure("the main menu differs without the Data folder")
    print("the menu check without movies passed")
    return 0


if __name__ == "__main__":
    native_check.run(main, "menu without movies")
