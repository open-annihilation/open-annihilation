#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Two Kingdoms engines on one machine agree on what they play before a match.

Each case runs a host and a guest through the connection screen and the
battle room, as two players would. The two use addresses of their own where
the system allows it, so another game on the machine cannot enter the room:

- matching installations start and compare the same digest of their loaded
  unit and weapon data;
- a guest whose mod folder changes one unit value is refused with the
  sentence that names the difference, and neither match runs;
- a guest whose mod folder changes one script, one model, one feature
  definition or one menu file is refused with the sentence that names
  that kind, and neither match runs;
- the host's mutator reaches a guest that has the package installed but was
  not told to play it, and the guest's match plays it;
- a guest without that package is refused in the battle room, naming it.
"""

import json
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import kingdoms_lan
import native_offline

HEALTH = re.compile(rb"(?im)^(\s*maxdamage\s*=)[^;\r\n]*;")
TICKS = "30"

SCRIPT = """function mutate(ctx)
  return {
    units = function(units, ctx)
      ctx.kingdoms:weapon("ARAKING", 1).range = 40
      ctx.kingdoms:menu("ARAKING", "ARAWALL", 4)
    end
  }
end
"""

MANIFEST = """oamut: 1
id: keep-range
name: "Keep Range"
version: "1.0"
author:
  name: "Keep"
tags: ["gameplay"]
works-with: ["*"]
layers: ["units", "menus"]
"""

DIGEST = re.compile(r"^Kingdoms agreed unit data ([0-9a-f]{64})$", re.MULTILINE)
DIFFER = "The other player's unit and weapon data differ from this machine's"
SCRIPT_DIFFER = "The other player's scripts differ from this machine's"
MODEL_DIFFER = "The other player's models differ from this machine's"
FEATURE_DIFFER = "The other player's feature definitions differ from this machine's"
MENU_DIFFER = "The other player's menus differ from this machine's"
MISSING = "This machine does not have the host's mutator keep-range."
RANGE = "Mutators: ARAKING weapon 1 range 40"


def archives(game_dir):
    """Root archives, HPI names first, then UFO, skipping the demo."""
    def kind(name):
        lower = name.lower()
        if lower == "demo.hpi":
            return None
        if lower.endswith(".hpi"):
            return 0
        if lower.endswith(".ufo"):
            return 1
        return None
    names = [path.name for path in game_dir.iterdir() if path.is_file() and kind(path.name) is not None]
    names.sort(key=lambda name: (kind(name), name.lower()))
    return [str(game_dir / name) for name in names]


def changed_unit_mod(tool, game_dir, root):
    """A mod folder whose ARAKING has a different maxdamage."""
    empty = root / "empty-root"
    empty.mkdir()
    stock = root / "ARAKING.fbi"
    result = subprocess.run(
        [tool, "asset-extract", str(empty), "units/ARAKING.fbi", str(stock), *archives(game_dir)],
        capture_output=True, text=True, timeout=120, check=False,
    )
    if result.returncode != 0 or not stock.is_file():
        sys.exit(f"ARAKING.fbi was not extracted\n{result.stdout}\n{result.stderr}")
    changed, count = HEALTH.subn(rb"\g<1>17001;", stock.read_bytes(), count=1)
    if count != 1:
        sys.exit(f"ARAKING.fbi has {count} maxdamage lines, not one")
    units = root / "mod" / "units"
    units.mkdir(parents=True)
    (units / "ARAKING.fbi").write_bytes(changed)
    return root / "mod"


def changed_file_mod(tool, game_dir, root, entry):
    """A mod folder with no profile whose one named file has an added byte.

    The added byte leaves what the game reads from the file unchanged, so
    only a room that compares the file itself can tell the machines apart.
    """
    empty = root / "empty-root"
    empty.mkdir(parents=True, exist_ok=True)
    stock = root / "stock-file"
    result = subprocess.run(
        [tool, "asset-extract", str(empty), entry, str(stock), *archives(game_dir)],
        capture_output=True, text=True, timeout=120, check=False,
    )
    if result.returncode != 0 or not stock.is_file():
        sys.exit(f"{entry} was not extracted\n{result.stdout}\n{result.stderr}")
    target = root / "mod" / Path(entry)
    target.parent.mkdir(parents=True)
    target.write_bytes(stock.read_bytes() + b"\n")
    return root / "mod"


def install_mutator(user):
    package = user / "Mutators" / "keep-range"
    package.mkdir(parents=True)
    (package / "oamut.yaml").write_text(MANIFEST, encoding="utf-8")
    (package / "mutator.lua").write_text(SCRIPT, encoding="utf-8")


def inputs(folder, role):
    """Play an Opponent, then Host Game and Play, or Update, Join and the lamp."""
    buttons = [(518, 300)]
    if role == "host":
        buttons += [(495, 435), (560, 430)]
    else:
        buttons += [(212, 389), (558, 430), (76, 72)]  # Update, Join, the lamp
    steps = []
    for frame, (x, y) in enumerate(buttons, 2):
        events = [dict(kind=kind, x=x, y=y) for kind in ("pointer_move", "button_down", "button_up")]
        steps.append(dict(frame=frame, events=events))
    script = folder / f"{role}.json"
    script.write_text(json.dumps({"steps": steps}))
    return ["--frames", str(len(buttons) + 2), "--input-events", str(script)]


def launch(game, folder, role, extra):
    home = folder / role
    host_address, guest_address = kingdoms_lan.addresses()
    (home / "user").mkdir(parents=True, exist_ok=True)
    prefs = home / "prefs"
    prefs.write_text(
        'open-annihilation-preferences 1\n"open-annihilation.update-check" "never"\n'
        '"open-annihilation.content-updates" "never"\n'
    )
    env = dict(
        os.environ, HOME=str(home), XDG_DATA_HOME=str(home / "data"),
        XDG_CONFIG_HOME=str(home / "config"), SDL_VIDEO_DRIVER="dummy",
        SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software",
        OA_KINGDOMS_BIND_ADDRESS=host_address if role == "host" else guest_address,
        OA_KINGDOMS_JOIN_ADDRESS=host_address,
    )
    command = [
        game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check",
        "--preferences-file", str(prefs), "--user-folder", str(home / "user"),
        "--seed", "7", "--match-ticks", TICKS, *inputs(folder, role), *extra,
    ]
    log = folder / f"{role}.log"
    handle = log.open("wb")
    return subprocess.Popen(command, cwd=home, env=env, stdout=handle, stderr=subprocess.STDOUT), log


def play(game, folder, host_extra=(), join_extra=(), prepare=None):
    """Run one host and one guest to their end; returns both logs."""
    folder.mkdir(parents=True)
    for role in ("host", "join"):
        (folder / role / "user").mkdir(parents=True)
    if prepare:
        prepare(folder)
    host, host_log = launch(game, folder, "host", list(host_extra))
    try:
        deadline = time.monotonic() + 120
        while "Kingdoms host listening" not in host_log.read_text(errors="replace"):
            if host.poll() is not None or time.monotonic() >= deadline:
                sys.exit(f"{folder.name}: the host did not listen\n{host_log.read_text(errors='replace')}")
            time.sleep(0.05)
        join, join_log = launch(game, folder, "join", list(join_extra))
        try:
            join.wait(timeout=300)
            host.wait(timeout=120)
        finally:
            if join.poll() is None:
                join.kill()
    finally:
        if host.poll() is None:
            host.kill()
    return host_log.read_text(errors="replace"), join_log.read_text(errors="replace")


def require(condition, label, logs):
    if not condition:
        sys.exit(f"{label}\n--- host ---\n{logs[0]}\n--- join ---\n{logs[1]}")


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_room_agree.py OA-TOOL GAME")
    tool, game = sys.argv[1], sys.argv[2]
    game_dir = os.environ.get("OA_KINGDOMS_GAME_DIR")
    if not game_dir:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-room-agree-") as scratch:
        root = Path(scratch)
        ran = f"Ticks run: {TICKS} of {TICKS}."

        logs = play(game, root / "match")
        for text in logs:
            require("Kingdoms peer runs Open Annihilation" in text, "match: no peer mark", logs)
            require(ran in text, "match: a match did not run", logs)
        digests = [DIGEST.findall(text) for text in logs]
        require(len(digests[0]) == 1 and digests[0] == digests[1], "match: digests differ", logs)
        print("kingdoms room match", digests[0][0])

        mod = changed_unit_mod(tool, Path(game_dir), root)
        logs = play(game, root / "differ", join_extra=["--mod-dir", str(mod)])
        require(any(DIFFER in text for text in logs), "differ: no refusal", logs)
        require(all(ran not in text for text in logs), "differ: a match ran", logs)
        print("kingdoms room refused", "unit values")

        for label, entry, sentence in (
            ("script", "scripts/ARAKING.cob", SCRIPT_DIFFER),
            ("model", "objects3d/araking.3do", MODEL_DIFFER),
            ("feature", "features/zhon/zonruin.tdf", FEATURE_DIFFER),
            ("menu", "guis/GameSettings.gui", MENU_DIFFER),
        ):
            folder = root / label
            changed = changed_file_mod(tool, Path(game_dir), folder, entry)
            logs = play(game, folder / "room", join_extra=["--mod-dir", str(changed)])
            require(any(sentence in text for text in logs), f"{label}: no refusal", logs)
            require(all(ran not in text for text in logs), f"{label}: a match ran", logs)
            print("kingdoms room refused", label)

        def both(folder):
            install_mutator(folder / "host" / "user")
            install_mutator(folder / "join" / "user")

        logs = play(game, root / "mutator", host_extra=["--mutator", "keep-range"], prepare=both)
        require("Kingdoms host loadout: no mod, 1 mutators, taken" in logs[1], "mutator: not taken", logs)
        for text in logs:
            require(RANGE in text, "mutator: a match did not play it", logs)
            require(ran in text, "mutator: a match did not run", logs)
        digests = [DIGEST.findall(text) for text in logs]
        require(len(digests[0]) == 1 and digests[0] == digests[1], "mutator: digests differ", logs)
        print("kingdoms room mutator", "keep-range")

        logs = play(
            game, root / "missing", host_extra=["--mutator", "keep-range"],
            prepare=lambda folder: install_mutator(folder / "host" / "user"),
        )
        require(MISSING in logs[1], "missing: the guest did not name the mutator", logs)
        require(all(ran not in text for text in logs), "missing: a match ran", logs)
        print("kingdoms room refused", "missing mutator")


if __name__ == "__main__":
    main()
