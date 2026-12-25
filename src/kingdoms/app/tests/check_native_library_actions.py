#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Exercise the two games' Library buttons on SDL's dummy display.

Use each game's user folder and a registry served on this machine. Check the
stored brain, the forms for a registry and a mirror and the question before
unloading a mod. On Linux a stand-in for the file manager records the folders
Kingdoms asks to show. Total Annihilation keeps those requests in memory on
the dummy driver.
"""

from concurrent.futures import ThreadPoolExecutor
from contextlib import closing
import os
from pathlib import Path
import sys
import tempfile
import time

from check_native_fark import ENTER, ESCAPE, TAB, Failure, Player, automation, connect, expect, hits, listed
from check_native_library import MOD, seed
from native_pack_registry import NAME, REGISTRY, PackRegistry
from native_registry import descriptor_text, disabled_registries

LIBRARY = "oa.library."
BRAIN = "tak-brain"
FOLDERS = (("Brains", BRAIN), ("Keys", "tak-keys"), ("Mutators", "tak-range"), ("Mods", "tak-ridge"))
INPUTS = ("mouse", "keyboard", "gamepad")


def activate(player, action, device):
    """Click the button or Tab to it and press Enter or the gamepad's A."""
    name = LIBRARY + action
    client = player.client
    if device == "mouse":
        hits.click_named(client, name)
        return
    visited = []
    while (focus := player.screen()["focused"]) != name:
        if focus in visited:
            raise Failure(f"Tab did not reach {name} through {visited}")
        visited.append(focus)
        player.key(TAB)
    if device == "keyboard":
        player.key(ENTER)
    else:
        for kind in ("pad_down", "pad_up"):
            client.ask("input", events=[{"kind": kind, "button": "a"}])


def scroll(client):
    """Bring the last card of a compact tab into view."""
    client.ask("input", events=[{"kind": "wheel", "dx": 0, "dy": -1, "x": 400, "y": 220}] * 12)


def check_packages(player, kingdoms, prefix, user, device, folders):
    """Check the choice of computer player and each package folder."""
    client = player.client
    for kind, package in FOLDERS:
        hits.click_named(client, LIBRARY + "tab." + kind.lower())
        hits.click_named(client, LIBRARY + "row." + package)
        if kind == "Brains":
            expect("Brain Lab offered", LIBRARY + "action.open-in-brain-lab" in listed(client),
                   not kingdoms)
            activate(player, "action.use-by-default", device)
            stored = player.game.preferences.read_text(encoding="utf-8")
            expect("default brain saved", f'"{prefix}brain.default" "{BRAIN}"' in stored, True)
            expect("default marked", "Default" in listed(client)[LIBRARY + "status"]["text"], True)
        if folders:
            if LIBRARY + "action.open-folder" not in listed(client):
                hits.click_named(client, LIBRARY + "action")
            activate(player, "action.open-folder", device)
            opened = player.game.preferences.parent / "opened"
            deadline = time.monotonic() + hits.SETTLE
            while not opened.exists() or not opened.stat().st_size:
                if time.monotonic() > deadline:
                    raise Failure(f"no request to open {package}")
                time.sleep(0.05)
            expect("folder shown", Path(opened.read_text(encoding="utf-8").strip()), user / kind / package)
            opened.unlink()
        if LIBRARY + "back" in listed(client):
            player.key(ESCAPE)


def check_forms(player, device, base, registries):
    """Add the registry and a mirror of its signed catalogue through their respective forms."""
    client = player.client
    hits.click_named(client, LIBRARY + "tab.registries")
    for action, field in (("add-registry", "key-field"), (f"registry.{REGISTRY}.add-mirror", "name")):
        if field == "name":
            scroll(client)
        activate(player, action, device)
        controls = listed(client)
        for part in ("url", "check", "cancel", field):
            expect(f"{action} shows {part}", "oa.add-registry." + part in controls, True)
        address = base + ("/mirror.json" if field == "name" else "/registry.yaml")
        client.ask("input", events=[{"kind": "text", "text": address}])
        hits.click_named(client, "oa.add-registry.check")
        hits.click_named(client, "oa.add-registry.add")
        expect("saved address", address in registries.read_text(encoding="utf-8"), True)


def check_unload(player, device):
    """Cancel must leave the same mod playing."""
    client = player.client
    hits.click_named(client, LIBRARY + "tab.active")
    scroll(client)
    activate(player, "active.unload", device)
    expect("Unload asks first", "oa.prompt.switch" in listed(client), True)
    hits.click_named(client, "oa.prompt.cancel")
    expect("Cancel keeps the mod", listed(client)[LIBRARY + "active.mod"]["text"], "Tak Ridge 1.0")


def run(native, registry, kingdoms, size, device, check_folders):
    """Start with a mod chosen by the player, so the game can switch it off."""
    name = "kingdoms" if kingdoms else "totala"
    prefix = "open-annihilation.kingdoms." if kingdoms else "open-annihilation."
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        mod = seed(home, False)
        user = mod.parents[1]
        registries = user / "Registries.yaml"
        disabled_registries(registries)
        if not kingdoms:
            profile = MOD.replace("kingdoms", "totala").replace("tak-30bb", "ta-3.1c")
            (mod / "oamod.yaml").write_text(profile, encoding="utf-8")
        game = automation.Game(
            native, os.environ["OA_KINGDOMS_GAME_DIR" if kingdoms else "OA_GAME_DIR"], home,
            ["--game", name, "--user-folder", str(user), "--resolution", size],
            stored=f'"{prefix}mod-directory" "{mod.as_posix()}"\n')
        try:
            with closing(connect(game)) as client:
                player = Player(client, game)
                player.reach("mainmenu1" if kingdoms else "main_menu", [])
                hits.click_named(client, "oa.button")
                check_packages(player, kingdoms, prefix, user, device, kingdoms and check_folders)
                check_forms(player, device, registry.state.base, registries)
                check_unload(player, device)
                client.ask("quit")
                game.wait_end()
        except Failure as error:
            game.take_output()
            raise Failure(f"{error}\n" + "\n".join(game.lines[-12:])) from error
        finally:
            game.stop()
        print(f"{name} {size} {device}: Library actions passed")


def main(native, tool, *options):
    """Serve a signed registry and its mirror, and run both games at both window sizes."""
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        folders = "--folders" in options
        if folders:
            # Each game runs in its own temporary directory.
            opener = work / "xdg-open"
            opener.write_text('#!/bin/sh\nprintf "%s\\n" "$1" > opened\n', encoding="utf-8")
            opener.chmod(0o700)
            os.environ["PATH"] = str(work) + os.pathsep + os.environ["PATH"]
        with closing(PackRegistry(tool, work)) as registry, ThreadPoolExecutor(max_workers=4) as pool:
            descriptor = descriptor_text(REGISTRY, NAME, REGISTRY, registry.state.base, registry.public)
            (registry.served / "registry.yaml").write_text(descriptor, encoding="utf-8")
            for suffix in (".json", ".json.sig"):
                catalogue = registry.served / "v1" / ("catalogue" + suffix)
                (registry.served / ("mirror" + suffix)).write_bytes(catalogue.read_bytes())
            runs = {
                (name, size, device): pool.submit(run, native, registry, name == "kingdoms", size,
                                                 device, folders)
                for name in ("kingdoms", "totala")
                for size in ("640x480", "1920x1080")
                for device in INPUTS
            }
            errors = [f"{key}: {job.exception()}" for key, job in runs.items() if job.exception()]
            if errors:
                sys.exit("\n".join(errors))


if __name__ == "__main__":
    main(*sys.argv[1:])
