#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Open the Kingdoms menu's Library and require its Mods tab and a package of every kind.

The game runs with the arguments after --, in a HOME of its own that is
emptied first. Documents is that HOME's Documents folder: XDG_CONFIG_HOME and
XDG_DATA_HOME are unset so a user-dirs file cannot point Documents elsewhere.
One Kingdoms mod, one Kingdoms map pack, a brain, a key layout and a mutator
made for Kingdoms, a mutator made for Total Annihilation and the player's own
key changes are written there before the game starts. The check fails unless
the game exits 0 and its standard output:

- names the Mods tab, the mod and the map pack;
- counts the brain, the key layout and both mutators, and no layout of the
  player's own changes;
- names the mod the brain is also made for;
- marks the mutator for Total Annihilation, and only that, not compatible.

With --played the game plays the mod, and a brain made for that mod alone is
installed too. That brain fits then, as does the brain made for both; what is
made for the game without a mod is marked not compatible. Switch off asks
nothing, because --mod-dir chose the mod for the whole run.

The check also opens Graphics with a pack installed for each game and removes
only the Kingdoms pack after confirmation.

It sets OA_NOTE_LIBRARY so the game prints those lines. A shipped run leaves
that unset and prints none.
"""
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

from check_native_overlay import BOOKS, Shown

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

MUTATOR = """oamut: 1
id: {id}
name: "Long Range"
version: "1.0"
author:
  name: "Keep"
tags: ["gameplay"]
works-with: ["{game}"]
layers: ["units"]
"""

MUTATOR_SCRIPT = "function mutate(ctx)\n  return {}\nend\n"

BRAIN = """oabrain: 1
id: {id}
name: "Steady"
version: "1.0"
author:
  name: "Ridge Maker"
description: "A made-up brain."
tags: ["classic"]
works-with: [{games}]
levels:
  - id: steady
    name: "Steady"
    difficulty: easy
entry: "brain.lua"
"""

KEYS = """oakeys: 1
id: {id}
name: "Keys"
version: "1.0"
author: {{name: "Open Annihilation"}}
description: "Keys for one game."
tags: [selection]
works-with: ["tak-30bb"]
base: oa-default
bindings:
  select.tag-kbot: [J]
"""

# The count includes the built-in brain and layout. Only packages have keys here.
LINES = (
    "Library brains 2 tak-brain",
    "Library keys 2 tak-keys",
    "Library mutators 2 ta-range tak-range",
    "Library works-with Tak Ridge",
    "Library not-compatible ta-range",
)

# The same lines while the mod is played.
PLAYED_LINES = (
    "Library brains 3 ridge-brain tak-brain",
    "Library keys 2 tak-keys",
    "Library mutators 2 ta-range tak-range",
    "Library works-with Tak Ridge",
)
# The rows marked not compatible then, in any order.
PLAYED_REFUSED = {"ta-range", "tak-range", "tak-keys"}
REFUSED = "Library not-compatible"

GRAPHICS = """oagfx: 1
id: {game}-ridge
name: "{game} Ridge Art"
version: "1.0"
author: {{name: Open Annihilation}}
licence: Original work.
supportedGames: [{game}]
"""


def seed(home, played):
    """Writes the mod, the map pack, the brains, the key layouts and the mutators.

    Returns the mod's folder.
    """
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
    packages = {
        "Mutators/tak-range/oamut.yaml": MUTATOR.format(id="tak-range", game="tak-30bb"),
        "Mutators/tak-range/mutator.lua": MUTATOR_SCRIPT,
        "Mutators/ta-range/oamut.yaml": MUTATOR.format(id="ta-range", game="ta-3.1c"),
        "Mutators/ta-range/mutator.lua": MUTATOR_SCRIPT,
        "Brains/tak-brain/oabrain.yaml": BRAIN.format(
            id="tak-brain", games='"tak-30bb", "tak-ridge"'
        ),
        "Brains/tak-brain/brain.lua": "return {}\n",
        "Keys/tak-keys/oakeys.yaml": KEYS.format(id="tak-keys"),
        # The player's own changes, in a folder whose name does not say so: the
        # installed-package reader lists it, and only its id tells it apart.
        "Keys/tak-keys-kept/oakeys.yaml": KEYS.format(id="own-tak-keys"),
    }
    if played:
        packages["Brains/ridge-brain/oabrain.yaml"] = BRAIN.format(
            id="ridge-brain", games='"tak-ridge"'
        )
        packages["Brains/ridge-brain/brain.lua"] = "return {}\n"
    for game in ("totala", "kingdoms"):
        packages[f"Graphics/{game}-ridge/oagfx.yaml"] = GRAPHICS.format(game=game)
    for name, text in packages.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return mod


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
    played = "--played" in options
    mod = seed(home, played)
    if played:
        command += ["--mod-dir", str(mod)]
    events = home / "library-click.json"
    picture = home / "library.ppm"
    root = home / "Documents" / "Open Annihilation"
    command += ["--input-events", str(events), "--resolution", "1280x960",
                "--snapshot", str(picture), "--user-folder", str(root)]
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
    steps = [BOOKS]

    def show():
        """Replay the presses from the menu and read the controls in the window."""
        events.write_text(json.dumps({"steps": [
            {"frame": frame, "events": press} for frame, press in enumerate(steps, 2)
        ]}), encoding="utf-8")
        run = subprocess.run(command, capture_output=True, env=environment, timeout=160,
                             text=True, errors="replace", check=False)
        if run.returncode:
            sys.exit(f"Library exited {run.returncode}\n{run.stdout}{run.stderr}")
        return Shown("Library", run.stdout, picture.read_bytes())

    opened = show()
    out = opened.report
    if played:
        # --mod-dir would bring the mod back, so Switch off must not ask.
        for control in ("library.tab.mods", "library.row.tak-ridge", "library.action.switch-off"):
            steps.append(opened.press(control))
            opened = show()
        if "library.action.switch-off" not in opened.controls or "prompt.switch" in opened.controls:
            opened.fail("Switch off must do nothing while --mod-dir chose the mod")
        del steps[1:]
    steps.append(opened.press("library.tab.graphics"))
    missing = []
    for needle in ("library.tab.mods", "Library mods tak-ridge", "Library maps tak-ridge-maps"):
        if needle not in out:
            missing.append(needle)
    printed = out.splitlines()
    missing += [line for line in (PLAYED_LINES if played else LINES) if line not in printed]
    if played:
        refused = [line for line in printed if line.startswith(REFUSED)]
        if not refused:
            missing.append(REFUSED)
        missing += [
            f"{line} (not {sorted(PLAYED_REFUSED)})"
            for line in refused
            if set(line[len(REFUSED) :].split()) != PLAYED_REFUSED
        ]
    if missing:
        print("native-kingdoms-library failed:", ", ".join(missing), file=sys.stderr)
        print(out, file=sys.stderr)
        return 1
    graphics = show()
    if ("library.row.kingdoms-ridge" not in graphics.controls
            or "library.row.totala-ridge" in graphics.controls):
        graphics.fail("Graphics must show only the Kingdoms pack")
    steps.append(graphics.press("library.action.uninstall"))
    question = show()
    packs = root / "Graphics"
    if not (packs / "kingdoms-ridge").is_dir() or "Graphics/kingdoms-ridge" not in question.report:
        question.fail("Uninstall must ask before removing the pack")
    steps.append(question.press("prompt.uninstall"))
    removed = show()
    if (packs / "kingdoms-ridge").exists() or not (packs / "totala-ridge").is_dir():
        removed.fail("Uninstall must remove only the Kingdoms pack")
    if "Dialog value library.tab.graphics Graphics (0)" not in removed.report:
        removed.fail("Graphics must be empty after removal")
    if not played:
        preferences = home / "mods.conf"
        preferences.write_text(
            "open-annihilation-preferences 1\n"
            f'"open-annihilation.kingdoms.mod-directory" {json.dumps(mod.as_posix())}\n',
            encoding="utf-8")
        command += ["--preferences-file", str(preferences), "--base-game"]
        steps[:] = [BOOKS, opened.press("library.tab.mods")]
        plain = show()
        for control in ("library.row.tak-ridge", "library.action.play-now"):
            steps.append(plain.press(control))
            plain = show()
        resolved = "mod profile tak-ridge 1.0 resolved"
        if resolved in plain.report or "library.action.play-now" not in plain.controls:
            plain.fail("--base-game must keep the plain game in play")
        if "prompt.switch" in plain.controls:
            plain.fail("Play now must do nothing under --base-game")
        command.pop()
        steps[:] = [BOOKS]
        resumed = show()
        if resolved not in resumed.report:
            resumed.fail("The next start must play the saved mod")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except subprocess.TimeoutExpired as error:
        print(f"the game did not exit: {error}", file=sys.stderr)
        sys.exit(1)
