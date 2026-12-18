#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Open the Kingdoms menu's Library and require its Mods tab, one mod and one map pack.

The game runs with the arguments after --, in a HOME of its own that is
emptied first. Documents is that HOME's Documents folder: XDG_CONFIG_HOME and
XDG_DATA_HOME are unset so a user-dirs file cannot point Documents elsewhere.
One Kingdoms mod and one Kingdoms map pack are written there before the game
starts. The check fails unless the game exits 0 and its standard output names
the Mods tab, the mod and the map pack. It sets OA_NOTE_LIBRARY so the
game prints those lines. A shipped run leaves that unset and prints none.
"""
import os
import shutil
import subprocess
import sys
from pathlib import Path

MOD = """oamod: 1
id: tak-ridge
name: Tak Ridge
version: "1.0"
description: A Kingdoms mod the library installs.
requires: {base: tak-30bb, catalogue: 1}
supportedGames: ["kingdoms"]
author: {name: unknown}
packaging: {revision: 1, date: 2026-10-04, packager: Open Annihilation}
"""

MAP = """oamap: 1
id: "tak-ridge-maps"
name: "Tak Ridge Maps"
version: "1.0"
author: {name: "unknown"}
packaging: {revision: 1, date: "2026-10-04", packager: "Open Annihilation"}
requires:
  base: "tak-30bb"
supportedGames: ["kingdoms"]
maps:
  - stem: "ridge"
    name: "Ridge"
    players: 2
    size: "4x4"
    files:
      - "maps/ridge.ota"
      - "maps/ridge.tnt"
"""

CLICK = (
    '{"steps":['
    '{"frame":5,"events":[{"kind":"button_down","x":564,"y":82,"button":"left"}]},'
    '{"frame":6,"events":[{"kind":"button_up","x":564,"y":82,"button":"left"}]}'
    "]}\n"
)


def seed(home):
    """Writes one Kingdoms mod and one Kingdoms map pack under Documents."""
    root = home / "Documents" / "Open Annihilation"
    mod = root / "Mods" / "tak-ridge"
    pack = root / "Maps" / "tak-ridge-maps"
    mod.mkdir(parents=True)
    pack.mkdir(parents=True)
    (mod / "oamod.yaml").write_text(MOD, encoding="utf-8")
    (pack / "oamap.yaml").write_text(MAP, encoding="utf-8")
    (pack / "maps").mkdir()
    (pack / "maps" / "ridge.ota").write_bytes(b"")
    (pack / "maps" / "ridge.tnt").write_bytes(b"")


def main(argv=None):
    args = list(sys.argv[1:] if argv is None else argv)
    if "--" not in args:
        print("the game and its arguments follow --", file=sys.stderr)
        return 2
    split = args.index("--")
    options = args[:split]
    command = args[split + 1 :]
    if not command or "--home" not in options:
        print("pass --home and the game after --", file=sys.stderr)
        return 2
    home = Path(options[options.index("--home") + 1])
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    seed(home)
    events = home / "library-click.json"
    events.write_text(CLICK, encoding="utf-8")
    command += ["--input-events", str(events)]
    environment = dict(os.environ, HOME=str(home))
    environment.pop("XDG_CONFIG_HOME", None)
    environment.pop("XDG_DATA_HOME", None)
    for index, word in enumerate(options):
        if word == "--set" and index + 1 < len(options):
            name, _, value = options[index + 1].partition("=")
            environment[name] = value
        if word == "--unset" and index + 1 < len(options):
            environment.pop(options[index + 1], None)
    environment["OA_NOTE_LIBRARY"] = "1"
    run = subprocess.run(command, capture_output=True, env=environment, timeout=160, check=False)
    out = run.stdout.decode("utf-8", "replace")
    err = run.stderr.decode("utf-8", "replace")
    missing = []
    if run.returncode != 0:
        missing.append(f"exit status {run.returncode}")
    for needle in ("library.tab.mods", "Library mods tak-ridge", "Library maps tak-ridge-maps"):
        if needle not in out:
            missing.append(needle)
    if missing:
        print("native-kingdoms-library failed:", ", ".join(missing), file=sys.stderr)
        print(out, file=sys.stderr)
        print(err, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.TimeoutExpired as error:
        print(f"the game did not exit: {error}", file=sys.stderr)
        sys.exit(1)
