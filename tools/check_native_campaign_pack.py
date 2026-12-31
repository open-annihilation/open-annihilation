#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that an installed campaign plays from its first mission to its closing words.

The check makes a campaign of two missions, both the map of the game's first
Arm mission under names of its own, packs it with oa-tool and puts it in the
Maps folder of a scratch player folder. A headless run with --give-orders
must list it under its title, win the first mission, go on through the end
screen into the second, win that one too and end the campaign, showing its
closing words. A game saved in its second mission must load back into the
same world. With the pack gone, the save must not load, and the game's own
Arm campaign must still start.
"""
from pathlib import Path
import re
import shutil
import tempfile

import native_check
from native_offline import RUNNER


PACK = "hollow-gate"
CAMPAIGN = f"campaign@{PACK}"
TITLE = "The Hollow Gate"
STEMS = ("Hollow1", "Hollow2")
HEADER = f"""oamap: 1
id: {PACK}
name: {TITLE}
version: "1.0"
supportedGames: [totala]
author: {{name: Core Prime}}
packaging: {{revision: 1, date: 2026-12-31, packager: Core Prime}}
requires: {{base: ta-3.1c}}
campaign:
  title: {TITLE}
  closing: "The gate is shut.\\nNobody comes through it now."
  missions:
    - {{stem: {STEMS[0]}, title: The Way In, side: ARM, difficulty: easy}}
    - {{stem: {STEMS[1]}, title: The Way Out, side: ARM}}
"""
ARCHIVES = (".hpi", ".ccx", ".ufo", ".gp3")
# Enough for both missions, each won by reaching a point.
TICKS = 6000
SAVE_TICK = 60
OUTCOME = re.compile(r"^campaign outcome: (\w+) at tick (\d+)$", re.M)
ADVANCE = re.compile(r"^campaign advance: run tick \d+: mission (\d+) \((\S+)\), (.+)$", re.M)
FAILED = re.compile(r"(\d+) failed ticks, (\d+) distinct errors", re.M)
DIGEST = re.compile(r"^saveload: tick \d+ units \d+ digest [0-9a-f]{16}$", re.M)
CLOSED = f"campaign {PACK}: finished"


def make_pack(args, workdir):
    """Packs the made-up campaign and unpacks it as an installed one. Returns the player folder."""
    folder = workdir / "source"
    (folder / "maps").mkdir(parents=True)
    archives = [entry for entry in sorted(args.game_dir.iterdir())
                if entry.suffix.lower() in ARCHIVES]
    for suffix in ("ota", "tnt"):
        entry = workdir / f"mission.{suffix}"
        result = native_check.finished(
            [*RUNNER, args.tool, "asset-extract", args.game_dir, f"maps/ac01.{suffix}", entry,
             *archives], cwd=workdir, timeout=120)
        if result.returncode != 0:
            native_check.fail(result, "cannot read the game's first Arm mission")
        for stem in STEMS:
            shutil.copyfile(entry, folder / "maps" / f"{stem}.{suffix}")
    (folder / "oamap.yaml").write_text(HEADER, encoding="utf-8")
    package = workdir / f"{PACK}.oamap"
    result = native_check.finished(
        [*RUNNER, args.tool, "pack", folder, "--out", package, "--game-dir", args.game_dir],
        cwd=workdir, timeout=300)
    if result.returncode != 0:
        native_check.fail(result, "the campaign was not packed")
    user = workdir / "user"
    installed = user / "Maps" / PACK
    installed.mkdir(parents=True)
    shutil.unpack_archive(package, installed, "zip")
    return user


def main():
    args = native_check.arguments(__doc__, tool={"type": Path, "required": True})
    with tempfile.TemporaryDirectory(prefix="native-campaign-pack-",
                                     dir=args.scratch_root) as temporary:
        workdir = Path(temporary)
        user = make_pack(args, workdir)

        def play(name, *arguments, **options):
            result = native_check.play(args.native, args.game_dir, workdir, name,
                                       "--headless-check", *arguments, user_folder=user, **options)
            return native_check.printed(result)

        mission = ("--campaign", CAMPAIGN, "--mission")
        output = play("campaign", *mission, "0", "--match-ticks", str(TICKS), "--give-orders",
                      "--snapshot", workdir / "campaign.ppm")
        require = native_check.require
        outcomes = [won for won, _ in OUTCOME.findall(output)]
        require(outcomes == ["victory", "victory"], output, f"the missions ended as {outcomes}")
        advances = ADVANCE.findall(output)
        require([number for number, _, _ in advances] == ["1"], output,
                f"the campaign went on {len(advances)} times")
        require(f"{STEMS[1]}@{PACK}".lower() in advances[0][1].lower(), output,
                f"the second mission is {advances[0][1]}")
        failed = FAILED.search(output)
        require(failed is not None and failed.groups() == ("0", "0"), output, "ticks failed")
        require(CLOSED in output, output, "the campaign's closing words were not shown")

        save = workdir / "campaign.sav"
        saved = play("save", *mission, "1", "--save-after", str(SAVE_TICK),
                     "--match-ticks", str(SAVE_TICK), "--save-file", save)
        written = DIGEST.search(saved)
        require(written is not None and save.is_file(), saved, "the second mission was not saved")
        loaded = play("load", "--load", save, "--match-ticks", "0")
        read = DIGEST.search(loaded)
        require(read is not None and read.group() == written.group(), loaded,
                "the saved mission did not load back into the same world")

        shutil.rmtree(user / "Maps" / PACK)
        gone = play("gone", "--load", save, "--match-ticks", "0", status=None)
        require(DIGEST.search(gone) is None, gone, "a save loaded without its campaign")
        play("story", "--campaign", "Arm Campaign", "--mission", "0", "--match-ticks", "30")
    print("native campaign pack: both missions won, the closing words shown, a save loaded back, "
          "and the main story plays without the pack")


if __name__ == "__main__":
    native_check.run(main, "native campaign pack")
