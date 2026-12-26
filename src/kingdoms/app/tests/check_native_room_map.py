#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A guest without the room's map plays it with a mod and a mutator made for that mod.

Both games play the same mod and have the mutator installed, whose works-with
names only the mod. The host turns the mutator on and chooses a map package the
guest does not have. Before the guest asks for the map it loads the mutated
unit types, so both must apply the mutator to the played mod there too: the
guest keeps the host's package, and both enter the battle with the mutator's
weapon range.
"""

import argparse
import os
from pathlib import Path
import re
import shutil
import sys

from check_native_lan_captures import ANSWER_MESSAGE, CHOOSE_PACKAGE, PACKAGE, PLAYING, battle, linked_game
from check_native_library import MOD
from check_native_room_agree import MANIFEST, RANGE, SCRIPT
from kingdoms_lan import fail, text_of

MOD_ID = "tak-ridge"
MUTATOR_ID = "keep-range"
TAKEN = f"Kingdoms host loadout: {MOD_ID}, 1 mutators, taken"
# A game whose match cannot start goes from loading back to the list of games.
REFUSED = re.compile(r"^Kingdoms loading .*^Multiplayer screen selectgame$", re.M | re.S)


def seed(home):
    """Writes the mod and a mutator for that mod alone; returns the mod's folder."""
    user = home / "user"
    mod = user / "Mods" / MOD_ID
    mutator = user / "Mutators" / MUTATOR_ID
    mod.mkdir(parents=True)
    mutator.mkdir(parents=True)
    (mod / "oamod.yaml").write_text(MOD, encoding="utf-8")
    manifest = MANIFEST.replace('works-with: ["*"]', f'works-with: ["{MOD_ID}"]')
    (mutator / "oamut.yaml").write_text(manifest, encoding="utf-8")
    (mutator / "mutator.lua").write_text(SCRIPT, encoding="utf-8")
    return ["--user-folder", str(user), "--mod-dir", str(mod)]


def playing(path):
    """Whether the game has entered the battle."""
    return PLAYING.search(text_of(path))


def over(*paths):
    """Whether both games play, or one could not start."""
    return all(map(playing, paths)) or any(REFUSED.search(text_of(path)) for path in paths)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    homes = args.scratch / "host-home", args.scratch / "join-home"
    arguments = [seed(home) for home in homes]
    arguments[0] += ["--mutator", MUTATOR_ID]
    games = linked_game(args.scratch / "host-game", PACKAGE), linked_game(args.scratch / "join-game")
    problem, paths = battle(
        command, args.scratch, 0, over, CHOOSE_PACKAGE, ANSWER_MESSAGE, games, arguments=arguments,
    )
    if problem or not all(map(playing, paths)):
        fail(problem or "a game could not start the match", paths)
    if TAKEN not in text_of(paths[1]):
        fail("the guest did not take the host's mod and mutator", paths)
    if not all(RANGE in text_of(path) for path in paths):
        fail("a battle did not play the mutator", paths)
    kept = [path for path in homes[1].rglob("*") if path.name.lower().endswith(".kmp")]
    package = Path(os.environ["OA_KINGDOMS_GAME_DIR"]) / "Maps" / PACKAGE
    if len(kept) != 1 or kept[0].read_bytes() != package.read_bytes():
        fail(f"the guest did not keep the host's package: {kept}", paths)
    print(f"Kingdoms room map: the guest downloaded it and both play {MOD_ID} with {MUTATOR_ID}")


if __name__ == "__main__":
    main()
