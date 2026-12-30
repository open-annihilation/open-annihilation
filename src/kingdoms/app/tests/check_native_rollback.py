#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Rollback without a profile, and from a game chosen in the Library."""

import argparse
import json
import os
from pathlib import Path
import shlex
import shutil
import signal
import tempfile
from types import SimpleNamespace

import check_native_fark as fark
from check_native_update_install import automation, close_by_click, expect, wait_for

PREVIOUS = "oa.settings.update-previous.roll-back"
SAVED = '"open-annihilation.last-game" "totala"\n'
KEPT = "0.0.1"


def fixture(root, totala=None):
    """Keep an older version whose player last played Total Annihilation."""
    updates = root / "data/updates"
    updates.mkdir(parents=True)
    install = root / "install"
    kept = install / "versions" / KEPT
    kept.mkdir(parents=True)
    current = install / "versions/0.0.2"
    current.mkdir()
    (install / "current").symlink_to("versions/0.0.2")
    copy = updates / "preferences.conf"
    folder = f'"open-annihilation.game-directory" "{totala}"\n' if totala else ""
    copy.write_text(automation.PREFERENCES + SAVED + folder, encoding="utf-8")
    state = dict(installed_version="0.0.2", installed_release=2, kept_version=KEPT,
                 kept_path=str(kept), kept_route="linux-versions", preferences_copy=str(copy),
                 confirmed=True, failed_starts=0)
    (updates / "state.json").write_text(json.dumps(state), encoding="utf-8")
    return install, current, kept


def open_updates(player):
    player.press("oa.settings-button")
    player.press("oa.settings.nav.updates")


def no_profile(native, root):
    """The data folder alone must never allow a restore over the installation."""
    install, current, _ = fixture(root)
    marker = current / "game"
    marker.write_bytes(b"installed")
    game = automation.Game(native, os.environ["OA_KINGDOMS_GAME_DIR"], root,
                           ["--game", "kingdoms", "--resolution", "1280x960", "--update-install-folder", str(install),
                            "--update-feed", "http://127.0.0.1:1/feed",
                            "--user-folder", str(root / "player")], profile=False)
    try:
        client = fark.connect(game)
        player = fark.Player(client, game)
        player.reach("mainmenu1", [])
        open_updates(player)
        names = [c["name"] for c in client.ask("controls")["controls"] if c["visible"]]
        expect("the Updates page", "oa.settings.update-check" in names, True)
        expect("rollback without preferences", PREVIOUS in names, False)
        client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
        game.wait_end()
        for name in ("roll-back.json", "plan.json"):
            expect(name, (root / "data/updates" / name).exists(), False)
        expect("the current installation", (install / "current/game").read_bytes(), b"installed")
    finally:
        game.stop()


def from_library(native, root, totala):
    """The helper's own child must reach Kingdoms and still offer TA."""
    install, current, kept = fixture(root, totala)
    launcher = Path(__file__).resolve().parents[4] / "packaging/linux/open-annihilation-launcher.sh"
    shutil.copy2(launcher, install / native.name)
    (install / native.name).chmod(0o755)
    try:
        os.link(native, current / native.name)
    except OSError:
        shutil.copy2(native, current / native.name)
    for name in ("oa-update", "fonts", "languages", "registries", "brains"):
        (current / name).symlink_to(native.parent / name)
    # The kept executable starts the real game with an endpoint of its own.
    # All game and player choices come from the helper.
    endpoint = root / "restored.json"
    program = kept / native.name
    program.write_text(f'#!/bin/sh\nexec {shlex.quote(str(native))} "$@" --fark --fark-file '
                       f'{shlex.quote(str(endpoint))}\n', encoding="utf-8")
    program.chmod(0o755)
    game = automation.Game(current / native.name, totala, root,
                           ["--resolution", "1280x960", "--update-feed", "http://127.0.0.1:1/feed",
                            "--user-folder", str(root / "player")], stored=SAVED)
    try:
        client = fark.connect(game)
        player = fark.Player(client, game)
        fark.switch(player)
        open_updates(player)
        player.press(PREVIOUS)
        button = automation.find_control(client, "oa.update-previous.roll-back")
        close_by_click(client, game, button["rect"])
        wait_for("the restored game's endpoint", endpoint.is_file)
        info = json.loads(endpoint.read_text(encoding="utf-8"))
        try:
            child = fark.connect(SimpleNamespace(endpoint=lambda: info))
            restored = fark.Player(child, None)
            shown = restored.until("the restarted menu", lambda screen: screen["screen"] in ("mainmenu1", "main_menu"))
            expect("the game after rollback", shown["screen"], "mainmenu1")
            wait_for("the rollback notice", lambda: any(c["name"] == "oa.roll-back.ok"
                                                       for c in child.ask("controls")["controls"]))
            expect("the kept version", (install / "current").resolve(), kept)
            restored.press("oa.roll-back.ok")
            restored.press("oa.button")
            restored.press("oa.library.games.totala.play")
            restored.press("oa.game-switch.play")
            restored.reach("main_menu")
        finally:
            os.kill(info["pid"], signal.SIGKILL)
    except Exception:
        game.take_output()
        print("\n".join(game.lines[-25:]))
        raise
    finally:
        game.stop()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("native", type=Path)
    parser.add_argument("--totala-dir")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="oa-rollback-") as folder:
        root = Path(folder).resolve()
        if args.totala_dir:
            from_library(args.native.resolve(), root, args.totala_dir)
            print("Library rollback returned to Kingdoms and switched back to Total Annihilation")
        else:
            no_profile(args.native.resolve(), root)
            print("Without a profile no plan was written and the installation stayed intact")


if __name__ == "__main__":
    main()
