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
from contextlib import closing, contextmanager
import json
import os
from pathlib import Path
import sys
import tempfile
import time

from check_native_fark import (
    CTRL, DOWN, ENTER, ESCAPE, RIGHT, TAB, Failure, Player, automation, connect, expect, hits, listed, pictured,
)
from check_native_library import BRAIN as BRAIN_MANIFEST, MOD, MUTATOR, seed
from check_native_pickers import SCRIPT
from native_pack_registry import NAME, PACKS, REGISTRY, PackRegistry
from native_registry import descriptor_text, disabled_registries, sha256_file, sign
from resolution_proofs import write_png

LIBRARY = "oa.library."
BRAIN = "tak-brain"
FOLDERS = (("Brains", BRAIN), ("Keys", "tak-keys"), ("Mutators", "tak-range"), ("Mods", "tak-ridge"))
INPUTS = ("mouse", "keyboard", "gamepad")


def stroke(player, device, button):
    """Send one controller press and release, or its keyboard counterpart."""
    if device == "keyboard":
        player.key({"a": ENTER, "b": ESCAPE, "down": DOWN, "right": RIGHT}[button])
    else:
        player.client.ask("input", events=[
            {"kind": kind, "button": button} for kind in ("pad_down", "pad_up")])


def focus(player, name, device, directions=()):
    """Tab to a control or follow a path with the D-pad, checking the landing before A."""
    visited = []
    while (current := player.screen()["focused"]) != name:
        if device == "keyboard" and current not in visited:
            player.key(TAB)
        elif device == "gamepad" and len(visited) < len(directions):
            stroke(player, device, directions[len(visited)])
        else:
            raise Failure(f"{device} did not reach {name} through {visited + [current]}")
        visited.append(current)


def activate(player, action, device, directions=()):
    """Press a Library, form or prompt button with the stated device."""
    name = action if action.startswith("oa.") else LIBRARY + action
    if device == "mouse":
        hits.click_named(player.client, name)
    else:
        focus(player, name, device, directions)
        stroke(player, device, "a")


def open_library(player, device):
    """Reach the Library from the main menu."""
    activate(player, "oa.button", device, ("lb", "lb"))


def select_tab(player, tab, device):
    """Use the section shortcuts or the controller's shoulders."""
    name = LIBRARY + "tab." + tab
    if device == "mouse":
        hits.click_named(player.client, name)
        return
    visited = set()
    while not listed(player.client)[name].get("checked"):
        current = player.screen()["focused"]
        if current in visited:
            raise Failure(f"{device} did not reach {tab} through {visited}")
        visited.add(current)
        if device == "keyboard":
            player.key(CTRL, TAB)
        else:
            stroke(player, device, "rb")


def select_row(player, device, package=None):
    """Open details for a package or the only replay in the list."""
    if device == "mouse":
        if package:
            hits.click_named(player.client, LIBRARY + "row." + package)
        elif LIBRARY + "details" in listed(player.client):
            hits.click_named(player.client, LIBRARY + "details")
        return
    # The Replays tab has one more row above its list, On this computer and On Core Prime.
    rows = ("down", "down") if package else ("down", "down", "down")
    focus(player, LIBRARY + "list", device, ("right", *rows))
    if package:
        name = LIBRARY + "row." + package
        if not listed(player.client)[name]["checked"]:
            stroke(player, device, "down")
        expect("package selected", listed(player.client)[name]["checked"], True)
    stroke(player, device, "a")


def back(player, device):
    """Leave details on a compact layout."""
    if LIBRARY + "back" in listed(player.client):
        if device == "mouse":
            hits.click_named(player.client, LIBRARY + "back")
        else:
            stroke(player, device, "b")


def scroll(client):
    """Bring the last card of a compact tab into view."""
    client.ask("input", events=[{"kind": "wheel", "dx": 0, "dy": -1, "x": 400, "y": 220}] * 12)


def open_folder(player, device):
    """Follow the rows of actions. On a small screen, More may hold Open folder."""
    controls = listed(player.client)
    name = LIBRARY + "action.open-folder"
    if name not in controls:
        activate(player, "action", device, ("down", "right"))
        if device != "mouse":
            # More marks its first entry and keeps the focus on the menu button.
            items = [key for key in listed(player.client) if key not in controls
                     and key.startswith(LIBRARY + "action.")]
            for _ in range(items.index(name)):
                stroke(player, device, "down")
            stroke(player, device, "a")
            return
    if device == "gamepad":
        for _ in range(5):
            current = player.screen()["focused"]
            if current == name:
                break
            below = controls[current]["rect"][1] < controls[name]["rect"][1]
            stroke(player, device, "down" if below else "right")
    activate(player, name, device)


def check_packages(player, kingdoms, user, device, folders):
    """Check every requested path, including the in-memory opener used by TA."""
    client = player.client
    for kind, package in FOLDERS:
        if kingdoms and not folders:
            break
        select_tab(player, kind.lower(), device)
        select_row(player, device, package)
        open_folder(player, device)
        if kingdoms:
            opened = player.game.preferences.parent / "opened"
            deadline = time.monotonic() + hits.SETTLE
            while not opened.exists() or not opened.stat().st_size:
                if time.monotonic() > deadline:
                    raise Failure(f"no request to open {package}")
                time.sleep(0.05)
            expect("folder shown", Path(opened.read_text(encoding="utf-8").strip()), user / kind / package)
            opened.unlink()
        back(player, device)

    select_tab(player, "brains", device)
    select_row(player, device, BRAIN)
    expect("Brain Lab offered", LIBRARY + "action.open-in-brain-lab" in listed(client),
           not kingdoms)
    activate(player, "action.use-by-default", device)
    expect("default marked", "Default" in listed(client)[LIBRARY + "status"]["text"], True)
    back(player, device)


def check_mod(player):
    """Check the installed copies against the mod, including a script refusal."""
    def wait_for(name, expected):
        deadline = time.monotonic() + 30
        while (text := listed(player.client).get(name, {}).get("text")) != expected:
            if time.monotonic() > deadline:
                raise Failure(f"{name} says {text!r}, wanted {expected!r}")
            time.sleep(0.05)
        print(f"{name} {text}")

    for tab, package, result in (("brains", BRAIN, "Needs another monarch"),
                                 ("mutators", "tak-range", "changes 1 unit")):
        select_tab(player, tab, "mouse")
        select_row(player, "mouse", package)
        activate(player, "action.check-with-mod", "mouse")
        wait_for(LIBRARY + "fact.checked", "With Tak Ridge: " + result)
    player.key(ESCAPE)
    player.press("PlayComputer")
    player.reach("battlemenusingle")
    hits.click_named(player.client, "oa.mutators")
    hits.click_named(player.client, "oa.mutators.row.tak-range.switch")
    wait_for("oa.mutators.verdict", "Checked with Tak Ridge ✓")
    hits.click_named(player.client, "oa.mutators.row.plain.switch")
    wait_for("oa.mutators.verdict", "No effect with Tak Ridge: Plain")
    hits.click_named(player.client, "oa.mutators.cancel")
    player.key(ESCAPE)
    player.reach("mainmenu1")
    open_library(player, "mouse")


def check_forms(player, device, base, registries):
    """Add the registry and a mirror of its signed catalogue through their respective forms."""
    client = player.client
    select_tab(player, "registries", device)
    for action, field in (("add-registry", "key-field"), (f"registry.{REGISTRY}.add-mirror", "name")):
        if field == "name" and device == "mouse":
            scroll(client)
        directions = ("right", "up", "up")
        if field == "name" and device == "gamepad":
            # From the tabs enter the cards. In the wide layout Remove and
            # Add mirror are side by side, in the narrow one the card is below.
            stroke(player, device, "right")
            stroke(player, device, "right")
            directions = (("right",) if player.screen()["focused"].endswith(".remove")
                          else ("down", "down"))
        activate(player, action, device, directions)
        controls = listed(client)
        for part in ("url", "check", "cancel", field):
            expect(f"{action} shows {part}", "oa.add-registry." + part in controls, True)
        address = base + ("/mirror.json" if field == "name" else "/registry.yaml")
        # The platform delivers text separately from button and key presses.
        client.ask("input", events=[{"kind": "text", "text": address}])
        activate(player, "oa.add-registry.check", device, ("down", "down", "down", "right"))
        # While the address is being checked, only Cancel can take focus.
        # Mouse clicks already wait for the button before aiming at it.
        add = "oa.add-registry.add"
        if device != "mouse":
            hits.wait_for(client, f"{add} never became available",
                          lambda rows: (hits.named(rows, add) or {}).get("enabled"))
        activate(player, add, device, ("right", "right"))
        expect("saved address", address in registries.read_text(encoding="utf-8"), True)


def check_unload(player, device, kingdoms, prefix):
    """Cancel leaves the mod playing. Confirming removes the player's choice."""
    client = player.client
    select_tab(player, "active", device)
    if device == "mouse":
        scroll(client)
    directions = ("right", "down", "down") if kingdoms else ("right", "right", "down")
    activate(player, "active.unload", device, directions)
    expect("Unload asks first", "oa.prompt.switch" in listed(client), True)
    activate(player, "oa.prompt.cancel", device)
    expect("Cancel keeps the mod", listed(client)[LIBRARY + "active.mod"]["text"], "Tak Ridge 1.0")
    setting = f'"{prefix}mod-directory"'
    expect("mod still chosen", setting in player.game.preferences.read_text(encoding="utf-8"), True)
    if device != "mouse":
        # The question hides the ring. The first direction brings it back on the tab.
        stroke(player, device, "right")
    activate(player, "active.unload", device, directions)
    activate(player, "oa.prompt.switch", device, ("right",))
    expect("mod cleared", setting in player.game.preferences.read_text(encoding="utf-8"), False)


def run(native, registry, kingdoms, size, device, check_folders):
    """Start with a mod chosen by the player, so the game can switch it off."""
    name = "kingdoms" if kingdoms else "totala"
    prefix = "open-annihilation.kingdoms." if kingdoms else "open-annihilation."
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        mod = seed(home, False)
        user = mod.parents[1]
        brain = BRAIN_MANIFEST.format(id=BRAIN, games='"tak-30bb", "ta-3.1c", "tak-ridge"')
        (user / "Brains" / BRAIN / "oabrain.yaml").write_text(brain, encoding="utf-8")
        checks = kingdoms and size == "1920x1080" and device == "mouse"
        if checks:
            (user / "Brains" / BRAIN / "brain.lua").write_text("""
return { fits = function()
  if game.base ~= "kingdoms" or game.mod.id ~= "tak-ridge" or game.mod.version ~= "1.0"
     or string.upper(game.mod.sides[1].commander) ~= "ARAKING" then return "Wrong game" end
  return "Needs another monarch"
end }
""", encoding="utf-8")
            package = user / "Mutators" / "tak-range"
            (package / "oamut.yaml").write_text(MUTATOR.format(id="tak-range", game="tak-ridge"),
                                               encoding="utf-8")
            (package / "mutator.lua").write_text(SCRIPT.format(range=40), encoding="utf-8")
            plain = user / "Mutators" / "plain"
            plain.mkdir()
            manifest = MUTATOR.format(id="plain", game="tak-ridge").replace("Long Range", "Plain")
            (plain / "oamut.yaml").write_text(manifest, encoding="utf-8")
            (plain / "mutator.lua").write_text("function mutate(ctx) return {} end", encoding="utf-8")
        registries = user / "Registries.yaml"
        disabled_registries(registries)
        if not kingdoms:
            profile = MOD.replace("kingdoms", "totala").replace("tak-30bb", "ta-3.1c")
            (mod / "oamod.yaml").write_text(profile, encoding="utf-8")
        # A game that closed halfway through an update left the mod under the
        # installer's own name. The start settles it before it looks for the mod.
        halfway = mod.with_name(f".oamod-old-{mod.name}")
        mod.rename(halfway)
        game = automation.Game(
            native, os.environ["OA_KINGDOMS_GAME_DIR" if kingdoms else "OA_GAME_DIR"], home,
            ["--game", name, "--user-folder", str(user), "--resolution", size],
            stored=f'"{prefix}mod-directory" "{mod.as_posix()}"\n')
        try:
            with closing(connect(game)) as client:
                player = Player(client, game)
                player.reach("mainmenu1" if kingdoms else "main_menu", [])
                expect("a mod left halfway put back", (mod.is_dir(), halfway.exists()), (True, False))
                open_library(player, device)
                if checks:
                    check_mod(player)
                check_packages(player, kingdoms, user, device, check_folders)
                check_forms(player, device, registry.state.base, registries)
                check_unload(player, device, kingdoms, prefix)
                client.ask("quit")
                game.wait_end()
                stored = game.preferences.read_text(encoding="utf-8")
                expect("default brain saved", f'"open-annihilation.brain.default" "{BRAIN}"' in stored, True)
                if not kingdoms:
                    marker = "open-annihilation: would show folder "
                    requests = [Path(line.split(marker)[1]) for line in game.lines if marker in line]
                    expect("TA folders shown", requests, [user / kind / key for kind, key in FOLDERS])
        except Failure as error:
            game.take_output()
            raise Failure(f"{error}\n" + "\n".join(game.lines[-12:])) from error
        finally:
            game.stop()
        folders = "four folders" if not kingdoms or check_folders else "folders untested"
        print(f"{name} {size} {device}: {folders}, default brain, registry and mirror, "
              "cancel and confirm unload passed")


@contextmanager
def player_session(native, run, user, size, name, arguments=(), variables=None):
    """Start either game at its main menu and close it after the checks."""
    kingdoms = name == "kingdoms"
    game = automation.Game(
        native, os.environ["OA_KINGDOMS_GAME_DIR" if kingdoms else "OA_GAME_DIR"], run,
        ["--game", name, "--user-folder", str(user), "--resolution", size, *arguments],
        variables=variables)
    try:
        with closing(connect(game)) as client:
            player = Player(client, game)
            player.reach("mainmenu1" if kingdoms else "main_menu", [])
            yield player
            client.ask("quit")
            game.wait_end()
    finally:
        game.stop()
        game.process.stdout.close()


@contextmanager
def library_session(native, home, user, size, name="kingdoms"):
    """Open the same player's Library in a fresh process, keeping only data and packages."""
    data = home / ("data" if name == "kingdoms" else "ta-data")
    with tempfile.TemporaryDirectory(dir=home) as run:
        with player_session(native, Path(run), user, size, name, ["--data-dir", str(data)]) as player:
            open_library(player, "mouse")
            yield player


def check_badge(player, tab, package, colour):
    """Find the fixture's solid square on the row and separately on its details."""
    select_tab(player, tab, "mouse")
    client = player.client
    row = LIBRARY + "row." + package
    player.until(row, lambda _: row in listed(client))
    rect = listed(client)[row]["window_rect"]

    def appears(on_row):
        image, pixels = pictured(client)
        x, y, w, h = rect
        left, top, _, _ = image["window_rect"]
        stride = image["width"] * 3
        # Look for eight lines of whole RGB pixels. A byte offset can
        # otherwise mistake magenta for cyan.
        streak = colour * 8
        if on_row:
            first, end = y - top, y + h - top
            start, stop = (x - left) * 3, (x + w - left) * 3
        else:
            first, end = 0, image["height"]
            start = 0 if LIBRARY + "back" in listed(client) else (x + w - left) * 3
            stop = stride
        count = 0
        for line in range(first, end):
            offset = pixels.find(streak, line * stride + start, line * stride + stop)
            count = count + 1 if offset >= 0 and offset % 3 == 0 else 0
            if count == 8:
                return True
        return False

    player.until(package + " row picture", lambda _: appears(True), seconds=8)
    select_row(player, "mouse", package)
    if LIBRARY + "details" in listed(client):
        activate(player, "details", "mouse")
    player.until(package + " details picture", lambda _: appears(False), seconds=8)
    back(player, "mouse")


def check_pictures(native, registry, size):
    """Use a badge only the mirror lists, then read it offline and forget each address."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        mod = seed(home, False)
        user = mod.parents[1]
        addresses = user / "Registries.yaml"
        disabled_registries(addresses)
        local = bytes((255, 0, 255))
        remote = bytes((0, 255, 64))
        write_png(mod / "oamod.png", 16, 16, local * 256)
        with library_session(native, home, user, size) as player:
            check_forms(player, "mouse", registry.state.base, addresses)
            check_badge(player, "mods", "tak-ridge", local)
            # The primary has no pictures. Only the mirror serves the new list,
            # and its relative badge lives beside that list.
            catalogue = registry.served / "v1" / "catalogue.json"
            updated = json.loads(catalogue.read_text(encoding="utf-8"))
            updated["sequence"] += 1
            image = registry.served / "badge.png"
            write_png(image, 16, 16, remote * 256)
            picture = sha256_file(image) + ".png"
            image.replace(registry.served / picture)
            for package in updated["packages"]:
                package["badge"] = picture
            mirror = registry.served / "mirror.json"
            mirror.write_text(json.dumps(updated), encoding="utf-8")
            sign(registry.tool, registry.work, mirror)
            original = catalogue.read_bytes()
            catalogue.unlink()
            activate(player, "refresh", "mouse")
            check_badge(player, "graphics", REGISTRY + "." + PACKS["kingdoms"][0], remote)
            expect("cached badge", (home / "data/content/pictures" / picture).read_bytes(),
                   (registry.served / picture).read_bytes())
        with library_session(native, home, user, size, "totala") as player:
            select_tab(player, "registries", "mouse")
            expect("shared registry", LIBRARY + f"registry.{REGISTRY}.remove" in listed(player.client), True)
            # Same player, empty cache and no primary. TA needs the saved mirror.
            activate(player, "refresh", "mouse")
            select_tab(player, "graphics", "mouse")
            row = LIBRARY + "row." + REGISTRY + "." + PACKS["totala"][0]
            player.until("TA pack from the mirror", lambda _: row in listed(player.client))
            cached = home / "ta-data/content/pictures" / picture
            player.until("TA badge from the mirror", lambda _: cached.is_file(), seconds=8)
        with registry.state.lock:
            registry.state.stopped = True
        with library_session(native, home, user, size) as player:
            check_badge(player, "graphics", REGISTRY + "." + PACKS["kingdoms"][0], remote)
            select_tab(player, "registries", "mouse")
            scroll(player.client)
            activate(player, f"registry.{REGISTRY}.mirror.0.remove", "mouse")
            kept = addresses.read_text(encoding="utf-8")
            expect("removed only the mirror", "mirror.json" not in kept and "registry.yaml" in kept, True)
            activate(player, f"registry.{REGISTRY}.remove", "mouse")
            expect("removed registry", REGISTRY in addresses.read_text(encoding="utf-8"), False)
        print(f"Kingdoms {size}: local, mirror and offline pictures on rows and details, "
              "shared registry and separate removals passed")
        catalogue.write_bytes(original)
        mirror.write_bytes(original)
        mirror.with_suffix(".json.sig").write_bytes(catalogue.with_suffix(".json.sig").read_bytes())
        with registry.state.lock:
            registry.state.stopped = False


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
            for size in ("640x480", "1920x1080"):
                check_pictures(native, registry, size)


if __name__ == "__main__":
    main(*sys.argv[1:])
