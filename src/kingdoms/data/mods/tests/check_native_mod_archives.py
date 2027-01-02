#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A headless Kingdoms match plays an archive placed beside its profile.

Two archives, one per kind. The unit archive replaces one unit's maxdamage
with 17001. The picture archive holds a picture and no unit file, so the
unit's health stays the installation's and the sim hash stays 4.0BB's.
The stored mod-folder preference selects the folder. A profile the loader
cannot read stops the start. The unit profile with its archive removed
stops the start and names that archive. The archives carry no signature and
the mods no key file: a chosen mod's archives are not checked. The same
archive beside the installation's own files is left out.
"""

import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "tools"))
import native_offline

HEALTH_LINE = re.compile(r"definition ARAKING #14, max health (\d+)")
SIM_HASH = re.compile(r"sim hash ([0-9a-f]{64})")
TICKS = re.compile(r"Ticks run: (\d+) of")
ARCHIVES = re.compile(r"Archives mounted: (\d+)")
DAMAGE = re.compile(rb"(?im)^(\s*maxdamage\s*=)[^;\r\n]*;")
STAMP = 0xFFFFFFFF
TICK_COUNT = 10
BROKEN = "the indentation nests nothing or breaks a level"
MISSING = "installation archive 'unit data.hpi' is missing"

BASE = """\
oamod: 1
id: base-game
name: "Kingdoms"
version: "4.0BB"
requires: {base: tak-30bb, catalogue: 1}
author: {name: Open Annihilation}
packaging: {revision: 1, date: 2026-10-04, packager: Open Annihilation}
"""

PICTURE = """\
oamod: 1
id: picture-only
name: Pictures
version: "1"
description: Pictures only. No simulation data, so the sim hash stays 4.0BB.
requires: {base: tak-30bb, catalogue: 1}
supportedGames: [kingdoms]
author: {name: Test}
packaging: {revision: 1, date: 2026-10-10, packager: Open Annihilation}
"""

UNIT = """\
oamod: 1
id: unit-data
name: Unit data
version: "1"
description: One unit file inside an archive.
requires: {base: tak-30bb, catalogue: 1}
supportedGames: [kingdoms]
author: {name: Test}
packaging: {revision: 1, date: 2026-10-10, packager: Open Annihilation}
layout:
  installation-archives: ["unit data.hpi"]
"""


def put32(buffer, at, value):
    """Writes a little-endian 32-bit value."""
    buffer[at : at + 4] = int(value).to_bytes(4, "little")


def write_v2(path_in_archive, payload, stamp):
    """One stored HPI version 2 archive: a directory, one file, the trailer."""
    parts = [part for part in path_in_archive.split("/") if part]
    if len(parts) != 2:
        sys.exit(f"the test archive needs one directory: {path_in_archive}")
    names = bytearray()

    def add_name(text):
        at = len(names)
        names.extend(text.encode("ascii"))
        names.append(0)
        return at

    root_name = add_name("")
    directory_name = add_name(parts[0])
    file_name = add_name(parts[1])
    directory = bytearray(20 + 20 + 24)
    put32(directory, 0, root_name)
    put32(directory, 4, 20)
    put32(directory, 8, 1)
    put32(directory, 12, 0)
    put32(directory, 16, 0)
    put32(directory, 20, directory_name)
    put32(directory, 24, 0)
    put32(directory, 28, 0)
    put32(directory, 32, 40)
    put32(directory, 36, 1)
    data_at = 32
    put32(directory, 40, file_name)
    put32(directory, 44, data_at)
    put32(directory, 48, len(payload))
    put32(directory, 52, 0)
    put32(directory, 56, stamp)
    put32(directory, 60, 0)
    directory_offset = 32 + len(payload)
    name_offset = directory_offset + len(directory)
    header = bytearray(32)
    put32(header, 0, 0x49504148)
    put32(header, 4, 0x00020000)
    put32(header, 8, directory_offset)
    put32(header, 12, len(directory))
    put32(header, 16, name_offset)
    put32(header, 20, len(names))
    put32(header, 24, 32)
    put32(header, 28, 0)
    trailer = b"Copyright 0000 " + bytes([67, 97, 118, 101, 100, 111, 103]) + b" Entertainment"
    if len(trailer) != 36:
        sys.exit("the trailer is not 36 bytes")
    return bytes(header) + payload + bytes(directory) + bytes(names) + trailer


def archives(game_dir):
    """Root archives, HPI names first, then UFO, skipping the demo."""
    names = [path.name for path in game_dir.iterdir() if path.is_file()]

    def kind(name):
        lower = name.lower()
        if lower == "demo.hpi":
            return None
        if lower.endswith(".hpi"):
            return 0
        if lower.endswith(".ufo"):
            return 1
        return None

    chosen = [name for name in names if kind(name) is not None]
    chosen.sort(key=lambda name: (kind(name), name.lower()))
    return [str(game_dir / name) for name in chosen]


def extract(tool, game_dir, output):
    """Writes units/ARAKING.fbi from the installation into output."""
    root = output.parent / "empty-root"
    root.mkdir()
    result = subprocess.run(
        [tool, "asset-extract", str(root), "units/ARAKING.fbi", str(output), *archives(game_dir)],
        capture_output=True,
        text=True,
        timeout=120,
        check=False,
    )
    if result.returncode != 0 or not output.is_file() or output.stat().st_size == 0:
        sys.exit(f"ARAKING.fbi was not extracted\n{result.stdout}\n{result.stderr}")


def quote(text):
    """Quotes one preferences value."""
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def write_preferences(path, folder):
    """Stores the mod folder the Kingdoms start already reads."""
    path.write_text(
        "open-annihilation-preferences 1\n"
        + quote("open-annihilation.kingdoms.mod-directory")
        + " "
        + quote(str(folder))
        + "\n",
        encoding="utf-8",
    )


def play(game, folder, preferences, user, mod_dir, install=None):
    """Runs one headless skirmish. mod_dir is set only for a refused profile."""
    command = [
        game,
        "--game",
        "kingdoms",
        "--terrain",
        "Abnar's Terrace",
        "--match-ticks",
        str(TICK_COUNT),
        "--seed",
        "7",
        "--headless-check",
        "--skip-intro",
        "--mute",
        "--user-folder",
        str(user),
        "--preferences-file",
        str(preferences),
    ]
    if mod_dir is not None:
        command.extend(["--mod-dir", str(mod_dir)])
    env = os.environ.copy()
    env["SDL_VIDEO_DRIVER"] = "dummy"
    env["SDL_AUDIO_DRIVER"] = "dummy"
    env["SDL_RENDER_DRIVER"] = "software"
    if install is not None:
        command.extend(["--game-dir", str(install)])
    return subprocess.run(
        command,
        env=env,
        capture_output=True,
        text=True,
        timeout=600,
        check=False,
    )


def require_play(result, label, modded=True):
    """The match ran, and the report names a health and a mount count, and with a mod its sim hash."""
    if result.returncode != 0:
        sys.exit(f"{label} status {result.returncode}\n{result.stdout}\n{result.stderr}")
    health = HEALTH_LINE.search(result.stdout)
    digest = SIM_HASH.search(result.stdout)
    ticks = TICKS.search(result.stdout)
    mounted = ARCHIVES.search(result.stdout)
    if not health or bool(digest) != modded or not ticks or not mounted:
        sys.exit(f"{label} report is missing a line, or names a mod it should not\n{result.stdout}\n{result.stderr}")
    if int(ticks.group(1)) != TICK_COUNT:
        sys.exit(f"{label} ran {ticks.group(1)} ticks\n{result.stdout}")
    return int(health.group(1)), digest.group(1) if digest else None, int(mounted.group(1))


def main():
    """Plays both archives from the stored folder and refuses a broken profile."""
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_mod_archives.py OA-TOOL GAME")
    tool = sys.argv[1]
    game = sys.argv[2]
    game_dir = os.environ.get("OA_KINGDOMS_GAME_DIR")
    if not game_dir:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    install = Path(game_dir)
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-mod-archives-") as folder:
        root = Path(folder)
        stock = root / "ARAKING.fbi"
        extract(tool, install, stock)
        changed, count = DAMAGE.subn(rb"\g<1>17001;", stock.read_bytes(), count=1)
        if count != 1:
            sys.exit(f"ARAKING.fbi has {count} maxdamage lines, not one")
        base = root / "base"
        picture = root / "picture"
        unit = root / "unit"
        for mod in (base, picture, unit):
            mod.mkdir()
        (base / "oamod.yaml").write_text(BASE, encoding="utf-8")
        (picture / "oamod.yaml").write_text(PICTURE, encoding="utf-8")
        (picture / "picture only.hpi").write_bytes(write_v2("unitpics/swatch.pcx", b"picture", STAMP))
        (unit / "oamod.yaml").write_text(UNIT, encoding="utf-8")
        (unit / "unit data.hpi").write_bytes(write_v2("units/ARAKING.fbi", changed, STAMP))
        preferences = root / "preferences.conf"
        user = root / "user"

        write_preferences(preferences, base.resolve())
        base_health, base_hash, base_archives = require_play(
            play(game, root, preferences, user, None), "4.0BB"
        )
        write_preferences(preferences, picture.resolve())
        picture_health, picture_hash, picture_archives = require_play(
            play(game, root, preferences, user, None), "picture"
        )
        write_preferences(preferences, unit.resolve())
        unit_health, unit_hash, unit_archives = require_play(
            play(game, root, preferences, user, None), "unit"
        )
        if picture_health != base_health:
            sys.exit(f"picture health {picture_health}, 4.0BB health {base_health}")
        if picture_hash != base_hash:
            sys.exit(f"picture sim hash {picture_hash}, 4.0BB sim hash {base_hash}")
        if picture_archives != base_archives + 1:
            sys.exit(f"picture mounted {picture_archives}, 4.0BB mounted {base_archives}")
        if unit_health != 17001:
            sys.exit(f"unit health {unit_health}")
        if unit_hash == base_hash:
            sys.exit("unit sim hash matches 4.0BB")
        if unit_archives != base_archives + 1:
            sys.exit(f"unit mounted {unit_archives}, 4.0BB mounted {base_archives}")

        if any((install / name).name.lower() == "kingdoms.key" for name in os.listdir(install)):
            beside = root / "install"
            beside.mkdir()
            for path in install.iterdir():
                native_offline.bring_in(path, beside / path.name)
            (beside / "zz unit data.hpi").write_bytes(
                write_v2("units/ARAKING.fbi", changed, STAMP)
            )
            write_preferences(preferences, "")
            plain_health, _, plain_archives = require_play(
                play(game, root, preferences, user, None, beside),
                "unsigned archive, no mod",
                modded=False,
            )
            if (plain_health, plain_archives) != (base_health, base_archives):
                sys.exit(f"no mod: health {plain_health}, {plain_archives} archives mounted")

        (unit / "unit data.hpi").unlink()
        write_preferences(preferences, unit.resolve())
        missing = play(game, root, preferences, user, None)
        missing_text = missing.stdout + missing.stderr
        if missing.returncode == 0 or MISSING not in missing_text:
            sys.exit(
                f"missing archive status {missing.returncode}\n{missing.stdout}\n{missing.stderr}"
            )

        broken = root / "broken"
        broken.mkdir()
        (broken / "oamod.yaml").write_text("oamod: 1\n  id: broken\n", encoding="utf-8")
        refused = play(game, root, preferences, user, broken)
        if refused.returncode == 0 or BROKEN not in refused.stderr:
            sys.exit(
                f"broken profile status {refused.returncode}\n{refused.stdout}\n{refused.stderr}"
            )
        print("kingdoms mod archives", "17001", unit_hash[:8], picture_hash[:8])


if __name__ == "__main__":
    main()
