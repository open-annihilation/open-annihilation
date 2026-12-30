# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Reads an installation's side data for the checks of the sides a mod adds."""
import re

import native_check
from native_offline import Failure, RUNNER


def extract(oa_tool, game_dir, archives, entry, output):
    """Writes an installation file, read in the game's mount order, to `output`, and returns its bytes."""
    result = native_check.finished([*RUNNER, oa_tool, "asset-extract", game_dir, entry, output, *archives],
                                   cwd=output.parent, timeout=300)
    if result.returncode != 0:
        raise Failure(f"cannot read {entry}: {native_check.printed(result)}")
    return output.read_bytes()


def mount_order(game_dir):
    """Returns the installation's archives, the first to mount first."""
    files = sorted((path for path in game_dir.iterdir() if path.is_file()),
                   key=lambda path: path.name.lower())
    return [path for ending in ("rev31.gp3", ".ccx", ".ufo", ".hpi") for path in files
            if ending in (path.name.lower(), path.suffix.lower())]


def section(text, name):
    """Returns the start and end of the top-level section `name` of a TDF text."""
    header = re.search(rf"\[\s*{name}\s*\]", text, flags=re.I)
    if header is None:
        raise Failure(f"SIDEDATA has no [{name}]")
    depth = 0
    for index in range(text.index("{", header.end()), len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return header.start(), index + 1
    raise Failure(f"SIDEDATA's [{name}] is not closed")
