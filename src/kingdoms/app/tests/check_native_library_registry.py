#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Find, install, update and remove a registry's packages in Kingdoms' Library.

A registry on this machine lists one graphics pack for Kingdoms and one for
Total Annihilation (tools/native_pack_registry.py). Every run has a window on
the dummy display and is driven by input events alone, pressed where the game
says its controls are.

The refresh icon fetches the list. Graphics then shows Kingdoms' pack, and no
run ever names the other. GET downloads and installs it. Settings turns it
off, the registry lists a second release, and UPDATE installs that: Settings
shows the new version, still off. ROLL BACK restores the first release after
confirmation. UPDATE ALL installs the third. UNINSTALL asks and removes the
folder, and the pack is offered again.

The registry also lists a mutator and a brain. GET installs both, a battle
room offers them, and the match plays them. No run names a user folder, so
Kingdoms' saves are in another folder than its packages. In one run the mutator,
which has an archive of its own, is played, closed with its battle and updated.

GET installs a mod too, and Settings offers it beside one the player placed in
Kingdoms' own Mods folder. The registry updates both the mod and the brain.
Only the mod offers ROLL BACK. In one run the mod is then played, switched off,
updated, played again, switched off and rolled back. Each switch reloads the
game and returns to the same installed mod in the Library. The Maps tab offers
the Kingdoms map pack.

A registry that asks for the check that the player is a person has it shown
over the Library, for a package and for the Total Annihilation demo in Games.
Cancel gives the package up. Once the registry has its answer the window goes
and the download goes on, with nothing pressed. A double tap or three clicks on the
demo's Install count as one press, and Cancel stops it. With --packaged the game
has no built-in demo registry and reports that demo downloads are off.

Of three language packs, one that names no game, one for Total Annihilation and
one for Kingdoms, the Library and Settings offer the first and the last. GET
installs the first, the player chooses it in Settings, and the main menu shows
its words. Choosing it in Settings before it is installed gets it too.

The player's language and key layout, which the player does not have yet, come
from the registry too. Each shows in the run that got it, with no restart.

An unsigned registry on this machine offers its pack only while Enable
Developer Mode is on in Kingdoms' own Settings.

The Library's header shows this build's version, and Core Prime's card the
logo the game ships, not its letters.

The nine parts, the graphics pack, the battle room, the mod, the check, the
languages in the Library and in Settings, the chosen packages, the unsigned registry and the card, run at once, each with a player
and a registry of its own.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import sys
import tempfile
import time

from check_native_display import BOOKS, GRAPHICS, Player, environment
import check_native_fark as fark
from check_native_library import KEYS
from check_native_open_files import CAPTION, LANGUAGE, NOWHERE, PLAY_THE_MACHINE as MACHINE_AT
from check_native_overlay import CHOICE, GEAR, LANGUAGE as LANGUAGE_SECTION, OK
from check_native_pickers import (
    BRAIN_BUTTON, MATCH, MUTATORS, MUTATORS_BUTTON, PLAY, PLAY_THE_MACHINE, install)
from check_native_settings import KEY, ROW, TO_THE_END

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_pack_registry as packs

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "data" / "mods" / "tests"))
from check_native_mod_archives import write_v2

PACK, NAME = packs.PACKS["kingdoms"]
OTHER = packs.PACKS["totala"]
REFRESH = "library.refresh"
TAB = "library.tab.graphics"
LISTED = f"library.row.{packs.REGISTRY}.{PACK}"
GET = "library.action.get"
UPDATE = "library.action.update"
ROLL_BACK = "library.action.roll-back"
UNINSTALL = "library.action.uninstall"
MUTATOR, BRAIN = "keep-range", "ridge-walker"
MUTATOR_TITLE, MUTATOR_RANGE = MUTATORS[MUTATOR]
# The archive of files the mutator adds, which stays open while a battle plays it.
ARCHIVE = "keep.ufo"
MOD, MOD_NAME = "keep-rules", "Keep Rules"
OWN_MOD, OWN_NAME = "own-rules", "Own Rules"
MOD_ROW = "settings.mods.profile"
OWN_ROW, GOT_ROW = f"{MOD_ROW}.{OWN_MOD}", f"{MOD_ROW}.{MOD}"
# The wheel over Settings' list of sections, turned past its end.
LAST_SECTIONS = [{"kind": "pointer_move", "x": 150, "y": 240}] + [{"kind": "wheel", "dx": 0, "dy": -1}] * 40
# The wheel over the Library's rows, turned past their end.
LAST_ROWS = [{"kind": "pointer_move", "x": 392, "y": 260}] + [{"kind": "wheel", "dx": 0, "dy": -1}] * 20
# The wheel over Settings' open list of languages, turned past its end.
LAST_LANGUAGES = [{"kind": "pointer_move", "x": 378, "y": 270}] + [{"kind": "wheel", "dx": 0, "dy": -1}] * 20
DEVELOPER = "settings.nav.developer"
DEVELOPER_ROW = "settings.developer-mode"
DEVELOPER_KEY = '"open-annihilation.kingdoms.developer-mode"'
OTHERS_KEY = '"open-annihilation.developer-mode"'
MAPS, MAPS_NAME = "ridge-isles", "Ridge Isles"
TONGUE, LAYOUT, LAYOUT_NAME = "qps-ploc", "keep-keys", "Keep Keys"
CONTROLS = "settings.nav.controls"
# A tile with letters has its face, its ink and what lies between them.
MOST_TILE_COLOURS = 100
NO_MAPS = "Dialog line Map packs cannot be played in Kingdoms yet."
CODE = "HXQ7-4KP2"
SHOWN_CODE = f"Dialog value challenge.code {CODE}"
CANCEL_CHECK, TRY_AGAIN = "challenge.cancel", "challenge.try-again"
DEMO = "library.games.totala-demo"
# Frames enough for the few seconds the game takes to look for a registry's answer.
WAITING = [None] * 2500
PROFILE = """oamod: 1
id: {id}
name: {name}
version: "1.0"
description: A mod that changes nothing.
requires: {{base: tak-30bb, catalogue: 1}}
supportedGames: [kingdoms]
author: {{name: The Open Annihilation Authors}}
packaging: {{revision: 1, date: 2026-11-01, packager: Open Annihilation}}
"""


class Shelf:
    """One player, whose Library and Settings one part of the check works."""

    def __init__(self, game, folder, keep, packaged=False):
        self.packaged = packaged
        self.player = Player(game, folder, keep, "library registry")
        # The player's folder is beside the preferences, as with no folder
        # named; Kingdoms keeps its saves in another one.
        self.user = self.player.home / "Open Annihilation"
        self.user.mkdir()
        self.chosen = ("--game", "kingdoms")

    @property
    def data(self):
        """The data folder every launch of this player names, with the catalogue and unfinished downloads.

        Windows uses the account's folder even with a private HOME, and macOS
        has a place of its own for it.
        """
        folder = self.player.home / "offline-data" / "open-annihilation"
        folder.mkdir(parents=True, exist_ok=True)
        return folder

    def walk(self, what, opening, *controls):
        """Presses controls one after another from the main menu, and returns what showed last.

        Each run begins at the main menu again, so only the last press may
        change what the player has.
        """
        steps = [opening, None]
        shown = self.play(what, steps)
        for control in controls:
            if control is WAITING:
                steps += control
            else:
                steps += [shown.press(control) if isinstance(control, str) else control, None]
            shown = self.play(what, steps)
        shown.steps = steps
        return shown

    def play(self, what, steps):
        """Plays the steps and leaves two frames for what the last one began."""
        shown = self.player.play(what, [*steps, None, None], "--data-dir", self.data, game=self.chosen)
        for word in OTHER:
            if word in shown.report:
                shown.fail(f"the other game's pack is named: {word}")
        shown.last = shown.report.rsplit("Dialog oa_", 1)[-1]
        return shown

    def library(self, what, *controls):
        """Opens the Library at Graphics with the registry's list fresh, and presses controls."""
        return self.walk(what, BOOKS, REFRESH, TAB, *controls)

    def settings(self, what, *controls):
        """Opens Settings at the graphics packs, and presses controls."""
        return self.walk(what, GEAR, GRAPHICS, TO_THE_END, *controls)


def require(shown, held, what):
    """Ends the check with a run's report unless something held."""
    if not held:
        shown.fail(what)


def offers(shown, control):
    """Tells whether the last picture of the dialog has a control."""
    return f"Dialog control {control} " in f"Dialog oa_{shown.last}"


def room_packages(folder):
    """Writes the mutator and the brain of the battle rooms' check for the registry to pack."""
    install(folder, brain=True)
    mutator = folder / "Mutators" / MUTATOR
    for name, old, new in (("oamut.yaml", 'layers: ["units"]', 'layers: ["files", "units"]'),
                           ("mutator.lua", "return {", 'return {\n    files = { add = { "files" } },')):
        text = (mutator / name).read_text(encoding="utf-8")
        (mutator / name).write_text(text.replace(old, new), encoding="utf-8")
    (mutator / "files").mkdir()
    (mutator / "files" / ARCHIVE).write_bytes(write_v2("units/keep.txt", b"Keep", 0xFFFFFFFF))
    levels = [{"id": "patrol", "name": "Patrol", "difficulty": "easy"},
              {"id": "second", "name": "Second", "difficulty": "hard"}]
    listed = {"supportedGames": ["kingdoms"], "works_with": ["*"]}
    write_mod(folder / "Mods", MOD, MOD_NAME)
    language, layout = folder / "Languages" / TONGUE, folder / "Keys" / LAYOUT
    for made in (language, layout):
        made.mkdir(parents=True)
    # Neither the pack nor its entry names a game, so both are for every game.
    every = LANGUAGE.format(version="1.0").replace('supportedGames: ["kingdoms"]\n', "")
    (language / "language.yaml").write_text(every, encoding="utf-8")
    (language / "text.tdf").write_text(CAPTION.format(caption="Pack caption"), encoding="utf-8")
    (layout / "oakeys.yaml").write_text(
        KEYS.format(id=LAYOUT).replace('name: "Keys"', f'name: "{LAYOUT_NAME}"'), encoding="utf-8")
    return (
        (language, "oalang", "Pseudo", {}),
        (layout, "oakeys", LAYOUT_NAME, {"works_with": ["*"], "supportedGames": ["kingdoms"], "base": "oa-default"}),
        (folder / "Mods" / MOD, "oamod", MOD_NAME, {"supportedGames": ["kingdoms"], "revision": 1,
                                                 "requires": {"base": "tak-30bb"}}),
        (mutator, "oamut", MUTATOR_TITLE, {**listed, "layers": ["files", "units"]}),
        (folder / "Brains" / BRAIN, "oabrain", "Ridge Walker", {**listed, "levels": levels}),
    )


def map_entry():
    """The catalogue's entry for a map pack. Nothing asks for its file, so there is none."""
    digest = "ab" * 32
    return {"kind": "oamap", "id": MAPS, "name": MAPS_NAME, "version": "1.0", "release": 1, "size": 1,
            "sha256": digest, "file": f"/v1/p/{digest}.oamap", "supportedGames": ["kingdoms"],
            "maps": [{"map": f"isle@{MAPS}", "name": "Isle", "players": 2, "size": "4x4"}]}


def write_mod(folder, mod, name):
    """Writes a mod's folder, as the Library or the player leaves it."""
    (folder / mod).mkdir(parents=True)
    (folder / mod / "oamod.yaml").write_text(PROFILE.format(id=mod, name=name), encoding="utf-8")


def publish_update(registry, package):
    """List a second release with the same id, signed by the same registry."""
    source = next(item for item in registry.others if item[0].name == package)
    folder, kind, name, facts = source
    manifest = folder / f"{kind}.yaml"
    text = manifest.read_text(encoding="utf-8")
    manifest.write_text(text.replace('version: "1.0"', 'version: "2.0"'), encoding="utf-8")
    registry.others = [item for item in registry.others if item != source]
    entry = registry.serve_package(folder, kind, package, name, 2, "2.0", facts)
    registry.entries.append(entry)
    registry.publish(2)
    return entry


class OneRun:
    """The game running once with a shelf's player, whose Library is worked as a player would."""

    def __init__(self, shelf, *options, addresses=None):
        work = shelf.player.home / "one-run"
        work.mkdir()
        homes = {name: value for name, value in environment(shelf.player.home).items()
                 if name in ("HOME", "CFFIXED_USER_HOME", "XDG_DATA_HOME", "XDG_CONFIG_HOME")}
        if addresses:
            homes.update(OA_KINGDOMS_JOIN_ADDRESS=addresses[0], OA_KINGDOMS_BIND_ADDRESS=addresses[1])
        self.user = shelf.user
        self.game = fark.automation.Game(
            shelf.player.game, os.environ["OA_KINGDOMS_GAME_DIR"], work,
            ["--game", "kingdoms", "--resolution", "1280x960", "--preferences-file", str(shelf.player.preferences),
             *options],
            profile=False, variables=homes)
        self.client = None

    def __enter__(self):
        return self

    def __exit__(self, kind, failure, _):
        self.game.take_output()
        if self.client is not None:
            self.client.close()
        self.game.stop()
        if isinstance(failure, Exception):
            lines = "\n".join(self.game.lines[-40:])
            raise fark.Failure(f"library registry, one run: {failure}\n{lines}") from failure

    def connect(self):
        """Waits for the main menu."""
        self.client = fark.connect(self.game)
        self.player = fark.Player(self.client, self.game)
        self.player.reach("mainmenu1", [])

    def ready(self, control):
        name = f"oa.{control}"

        def enabled(_):
            found = fark.listed(self.client).get(name)
            return found and found["visible"] and found["enabled"]

        self.player.until(name, enabled)

    def press(self, *controls):
        for control in controls:
            self.ready(control)
            self.player.press(f"oa.{control}")

    def installs(self, manifest, version):
        """Waits until a package's manifest names a version."""
        deadline = time.monotonic() + fark.TIMEOUT
        while f'version: "{version}"' not in manifest.read_text(encoding="utf-8"):
            if time.monotonic() > deadline:
                shown = [control["text"] for control in fark.listed(self.client).values() if control.get("text")]
                raise fark.Failure(f"{version} was not installed: {shown}")
            time.sleep(0.05)

    def update_mutator(self, opening):
        """Update the player's mutator and return to the screen under the Library.

        ``room`` opens Settings and then the Library, which is how a player
        does it from a battle room. Any other name is a control on the screen
        the run is already on, such as the books button.
        """
        if opening == "room":
            open_library_over_the_room(self.player)
            self.press(REFRESH, "library.tab.mutators", f"library.row.{packs.REGISTRY}.{MUTATOR}", UPDATE)
        else:
            self.press(opening, REFRESH, "library.tab.mutators", f"library.row.{packs.REGISTRY}.{MUTATOR}", UPDATE)
        self.installs(self.user / "Mutators" / MUTATOR / "oamut.yaml", "2.0")
        self.ready(UNINSTALL)
        self.press("library.close")

    def open_files(self, folder):
        """The files of a folder that the game holds open, on a system that lists them."""
        found = set()
        processes = [Path(f"/proc/{self.game.process.pid}")]
        # Wine can launch the game outside the wrapper's process tree. Its
        # server holds the same archives, all in this player's private folder.
        if sys.platform == "linux" and not (processes[0] / "exe").samefile(self.game.process.args[0]):
            for name in Path("/proc").glob("[0-9]*/comm"):
                try:
                    if name.read_bytes().startswith(b"wineserver"):
                        processes.append(name.parent)
                except OSError:
                    continue
        for process in processes:
            for opened in (process / "fd").glob("*"):
                try:
                    held = opened.resolve()
                except OSError:
                    continue
                if held.is_relative_to(folder.resolve()):
                    found.add(held.name)
        return sorted(found)

    def quit(self):
        self.client.send_raw(fark.automation.encode({"id": self.client.next_id + 1, "op": "quit"}))
        self.game.wait_end()


def play_and_change(shelf, manifest):
    """Plays the mod, switches it off, updates it, plays it, switches it off and rolls it back.

    One run does it all, as a player would, and names the version of each mod it loads.
    """
    chosen = '"open-annihilation.kingdoms.mod-directory"'
    with shelf.player.preferences.open("a", encoding="utf-8") as stored:
        stored.write(f"{chosen} {json.dumps(manifest.parent.as_posix())}\n")
    row = f"library.row.{packs.REGISTRY}.{MOD}"
    with OneRun(shelf) as run:
        def on_mod(action, *versions):
            """Wait for the new action, then check the same page without navigating to it."""
            run.ready(action)
            run.player.reach("mainmenu1", ["oa.library"])
            controls = fark.listed(run.client)
            for name in ("library.tab.mods", "library.filter.installed", row):
                fark.expect(name, controls[f"oa.{name}"]["checked"], True)
            run.game.take_output()
            found = re.findall(rf"mod profile {MOD} (\S+) resolved", "\n".join(run.game.lines))
            fark.expect("the versions loaded", found, list(versions))

        run.connect()
        run.press("button", REFRESH, "library.tab.mods", "library.filter.installed", row)
        on_mod("library.action.switch-off", "1.0")
        run.press("library.action.switch-off", "prompt.switch")
        on_mod(UPDATE, "1.0")
        fark.expect("the stored mod", shelf.player.stored(chosen), None)
        run.press(UPDATE, "prompt.update")
        run.installs(manifest, "2.0")
        run.press("library.action.play-now")
        on_mod("library.action.switch-off", "1.0", "2.0")
        run.press("library.action.switch-off", "prompt.switch")
        on_mod(ROLL_BACK, "1.0", "2.0")
        run.press(ROLL_BACK, "prompt.roll-back")
        run.installs(manifest, "1.0")
        on_mod(UPDATE, "1.0", "2.0")
        run.quit()


def reveal_control(player, name, prefix):
    """Scroll a visible neighbour until `name` is in view, then press it."""

    def shown(wanted):
        control = fark.listed(player.client).get(wanted)
        return bool(control and control.get("visible") and control.get("enabled"))

    deadline = time.monotonic() + 20
    while not shown(name):
        if time.monotonic() > deadline:
            raise fark.Failure(f"{name} did not come into view")
        controls = fark.listed(player.client)
        anchor = next(
            (
                control
                for key, control in controls.items()
                if key.startswith(prefix) and key != name and control.get("visible")
            ),
            None,
        )
        if anchor is None:
            raise fark.Failure(f"nothing to scroll for {name}")
        x, y, width, height = anchor["rect"]
        player.client.ask(
            "input",
            events=[
                {"kind": "pointer_move", "x": x + width // 2, "y": y + height // 2},
                {"kind": "wheel", "dx": 0, "dy": -3},
            ],
        )
        time.sleep(0.05)
    player.press(name)


def open_library_over_the_room(player):
    """Open the Library the way a player does from a room: Settings, Games, Open."""
    player.key(224, 54)
    player.until(
        "Settings",
        lambda _: any(name.startswith("oa.settings.nav.") for name in fark.listed(player.client)),
        seconds=20,
    )
    reveal_control(player, "oa.settings.nav.games", "oa.settings.nav.")
    reveal_control(player, "oa.settings.games.library.open", "oa.settings.")


def play_and_update(shelf):
    """Plays a battle with the mutator, leaves it, and updates the mutator in the same run.

    Windows moves no folder while a file in it is open, so the game must have closed
    the mutator's archive when the battle ended.
    """
    folder = shelf.user / "Mutators" / MUTATOR
    with OneRun(shelf) as run:
        run.connect()
        run.player.press("PlayComputer")
        room = "battlemenusingle", ["oa.setup-buttons"]
        run.player.reach(*room)
        # The picker starts with the mutator the last battle played.
        run.press("mutators", "mutators.use")
        run.player.reach(*room)
        run.player.press("Play")
        run.player.reach("battle")
        run.player.until("a first tick", lambda shown: shown["tick"] > 0)
        if sys.platform == "linux":
            fark.expect("the mutator's open files in its battle", run.open_files(folder), [ARCHIVE])
        run.player.key(fark.CTRL, fark.A)
        run.player.key(fark.CTRL, fark.D)
        run.player.reach("defeat")
        run.player.press("Proceed")
        run.player.reach("battlemenusingle")
        run.player.press("Previous")
        run.player.reach("mainmenu1", [])
        fark.expect("the mutator's open files after its battle", run.open_files(folder), [])
        run.update_mutator("button")
        # The room still has the mutator chosen, and the next battle records the release it plays.
        run.player.reach("mainmenu1", [])
        run.player.press("PlayComputer")
        run.player.reach(*room)
        run.player.press("Play")
        run.player.reach("battle")
        run.game.take_output()
        played = [json.loads(found[1])["mutators"][0]["version"]
                  for found in MATCH.findall("\n".join(run.game.lines))]
        fark.expect("the versions the battles name", played, ["1.0", "2.0"])
        run.quit()


def check_mods(shelf, registry):
    """Gets the mod and finds it in Settings, beside the player's own; then reads the Maps tab."""
    write_mod(shelf.user / "Kingdoms" / "Mods", OWN_MOD, OWN_NAME)
    before = shelf.walk("mods before", GEAR, LAST_SECTIONS, "settings.nav.mods", MOD_ROW)
    require(before, offers(before, OWN_ROW) and not offers(before, GOT_ROW),
            "Settings does not offer the player's own mod alone")
    got = shelf.walk("got the mod", BOOKS, REFRESH, "library.tab.mods",
                     f"library.row.{packs.REGISTRY}.{MOD}", GET)
    require(got, (shelf.user / "Mods" / MOD).is_dir(), f"GET did not install {MOD}")
    after = shelf.walk("mods after", GEAR, LAST_SECTIONS, "settings.nav.mods", MOD_ROW)
    require(after, offers(after, OWN_ROW) and offers(after, GOT_ROW),
            "Settings does not offer both mods")
    publish_update(registry, MOD)
    steps = BOOKS, REFRESH, "library.tab.mods", f"library.row.{packs.REGISTRY}.{MOD}"
    changed = shelf.walk("updated mod", *steps, UPDATE, "prompt.update")
    manifest = shelf.user / "Mods" / MOD / "oamod.yaml"
    require(changed, 'version: "2.0"' in manifest.read_text(encoding="utf-8"),
            "the registry could not update its own mod")
    restored = shelf.walk("restored mod", *steps, ROLL_BACK, "prompt.roll-back")
    require(restored, 'version: "1.0"' in manifest.read_text(encoding="utf-8")
            and offers(restored, UPDATE), "the mod or its update did not return")
    play_and_change(shelf, manifest)
    maps = shelf.walk("maps", BOOKS, REFRESH, "library.tab.maps")
    require(maps, NO_MAPS not in maps.last and MAPS in maps.last, "the Maps tab omitted the pack")


def check_room(shelf, registry):
    """Gets the mutator and the brain, then chooses and plays both in a battle room."""
    for kind, package in (("mutators", MUTATOR), ("brains", BRAIN)):
        got = shelf.walk(f"got {package}", BOOKS, REFRESH, f"library.tab.{kind}",
                         f"library.row.{packs.REGISTRY}.{package}", GET)
        require(got, (shelf.user / kind.capitalize() / package).is_dir(),
                f"GET did not install {package}")
    played = shelf.walk(
        "played", PLAY_THE_MACHINE, MUTATORS_BUTTON, f"mutators.row.{MUTATOR}.switch.on",
        "mutators.use", BRAIN_BUTTON, f"brain-menu.row.{BRAIN}", PLAY)
    require(played, f"brain match: seat 2 {BRAIN} 1.0 level patrol" in played.report,
            "the match does not play the brain")
    found = MATCH.findall(played.report)
    require(played, len(found) == 1 and int(found[0][0]) == MUTATOR_RANGE and MUTATOR in found[0][1],
            f"the match played {found}, not {MUTATOR}")
    publish_update(registry, MUTATOR)
    play_and_update(shelf)

    publish_update(registry, BRAIN)
    changed = shelf.walk("updated brain", BOOKS, REFRESH, "library.tab.brains",
                         f"library.row.{packs.REGISTRY}.{BRAIN}", UPDATE)
    manifest = shelf.user / "Brains" / BRAIN / "oabrain.yaml"
    require(changed, 'version: "2.0"' in manifest.read_text(encoding="utf-8")
            and not offers(changed, ROLL_BACK), "the brain did not update without Roll back")


def colours(shown, x, y, width, height):
    """The colours of a rectangle of the window's pixels, each with how often it is there."""
    found = {}
    for row in range(y, y + height):
        start = 3 * (row * shown.size[0] + x)
        line = shown.pixels[start:start + 3 * width]
        for at in range(0, len(line), 3):
            found[line[at:at + 3]] = found.get(line[at:at + 3], 0) + 1
    return found


def check_card(shelf, _):
    """Reads the header's version and Core Prime's picture from the Registries tab's pixels."""
    shown = shelf.walk("registries", BOOKS, REFRESH, "library.tab.registries")
    x, y, width, height = shown.place(REFRESH)
    # The version ends a gap left of the refresh icon, as wide as three icons.
    header = colours(shown, x - 3 * width, y, 2 * width, height)
    face = max(header, key=header.get)
    require(shown, any(max(abs(a - b) for a, b in zip(ink, face)) > 48 for ink in header),
            "the header shows no version")
    # The picture is left of the card's words, somewhere over the address.
    left, bottom, _, line = shown.place("library.registry.coreprime.address")
    picture = colours(shown, left - 3 * line, bottom - 8 * line, 3 * line - 8, 8 * line)
    require(shown, len(picture) > MOST_TILE_COLOURS,
            f"Core Prime's picture has {len(picture)} colours, as its letters have")


def check_person(shelf, registry):
    """Shows the registry's check over the Library, gives it up, and has it passed."""
    row = f"library.row.{packs.REGISTRY}.{MUTATOR}"
    steps = (BOOKS, REFRESH, "library.tab.mutators", row, GET)
    folder = shelf.user / "Mutators" / MUTATOR
    registry.state.ask_for_check(CODE)
    asked = shelf.walk("asked", *steps)
    require(asked, SHOWN_CODE in asked.last and offers(asked, CANCEL_CHECK),
            "the check does not show over the Library")
    # The download is kept, so the next run asks as soon as the Library opens.
    given_up = shelf.walk("given up", BOOKS, CANCEL_CHECK, *steps[1:-1])
    require(given_up, not offers(given_up, CANCEL_CHECK) and offers(given_up, GET),
            "Cancel did not give the download up")
    require(given_up, not registry.state.fetched and not folder.exists(),
            "the package came without the check")
    registry.state.ask_for_check(CODE, looks=2)
    passed = shelf.walk("passed", *steps, WAITING)
    require(passed, SHOWN_CODE in passed.report and not offers(passed, CANCEL_CHECK),
            "the check did not close by itself")
    require(passed, folder.is_dir(), "the download did not go on")

    # The demo's registry is inside a game built with its tests, and answers by
    # itself. Games is locked for a run whose command line names the game.
    shelf.player = Player(shelf.player.game, shelf.player.home / "demo", shelf.player.keep, "library demo",
                          '"open-annihilation.last-game" "kingdoms"')
    shelf.chosen = ()
    games = [BOOKS, None, shelf.play("opened", [BOOKS]).press("library.tab.games"), None]
    install = shelf.play("demo offered", games).press(f"{DEMO}.install")
    # Keep the point fixed even when Cancel takes the place of Install.
    twice = install + [dict(event, clicks=2) for event in install[1:]]
    three = twice + [dict(event, clicks=3) for event in install[1:]]
    os.environ["OA_LIBRARY_DEMO_FIXTURE"] = "not-offered"
    tap = [dict(install[0], kind=kind) for kind in ("finger_down", "finger_up")]
    tapping = [*games, tap * 2, None]
    started = shelf.play("demo double tap", tapping)
    clicked = shelf.play("demo triple click", [*games, three])
    if shelf.packaged:
        for run in (started, clicked):
            require(run, "Demo downloads are off." in run.last and offers(run, f"{DEMO}.install"),
                    "an unattended packaged game tried to fetch the demo")
        return
    cancelled = [gesture for gesture, run in (("double tap", started), ("triple click", clicked))
                 if not offers(run, f"{DEMO}.cancel")]
    require(started, not cancelled, f"demo cancelled by {', '.join(cancelled)}")
    cancel = started.press(f"{DEMO}.cancel")
    later = [dict(cancel[0], kind=kind) for kind in ("finger_down", "finger_up")]
    stopped = shelf.play("demo tap on Cancel", [*tapping, later])
    require(stopped, offers(stopped, f"{DEMO}.install") and not offers(stopped, f"{DEMO}.cancel"),
            "a tap on Cancel did not stop the demo")
    stopped = shelf.play("demo stopped", [*games, three, None, clicked.press(f"{DEMO}.cancel")])
    require(stopped, offers(stopped, f"{DEMO}.install") and not offers(stopped, f"{DEMO}.cancel"),
            "Cancel did not stop the demo")
    os.environ["OA_LIBRARY_DEMO_FIXTURE"] = "check"
    shown = shelf.play("demo", [*games, twice, *WAITING])
    require(shown, SHOWN_CODE in shown.report, "the demo's check does not show")
    require(shown, not offers(shown, CANCEL_CHECK) and offers(shown, f"{DEMO}.play"),
            "the demo did not go on")

    # The first check runs out over the main menu, after the Library has
    # closed, and Try again brings the demo without the Library.
    os.environ["OA_LIBRARY_DEMO_FIXTURE"] = "check-expires"
    shelf.player = Player(shelf.player.game, shelf.player.home / "again", shelf.player.keep, "library demo again",
                          '"open-annihilation.last-game" "kingdoms"')
    opened = [BOOKS, None]
    opened += [shelf.play("opened", opened).press("library.tab.games"), None]
    games = shelf.play("games", opened)
    # The Library closes two frames after the press, before the registry asks.
    steps = [*opened, games.press(f"{DEMO}.install"), None, games.press("library.close"), *WAITING]
    shown = shelf.play("ran out", steps)
    require(shown, offers(shown, TRY_AGAIN) and not offers(shown, "library.close"),
            "the check that ran out does not show over the main menu")
    shown = shelf.play("again", [*steps, shown.press(TRY_AGAIN), *WAITING, *opened])
    require(shown, offers(shown, f"{DEMO}.play"), "Try again did not bring the demo")


def check_packs(shelf, registry):
    """Takes one player through the graphics pack's life."""
    found = shelf.library("found")
    require(found, offers(found, LISTED), f"{NAME} is not listed under Graphics")
    require(found, "Dialog value library.tab.graphics Graphics (1)" in found.last,
            "Graphics does not count one pack")

    got = shelf.library("got", LISTED, GET)
    require(got, packs.installed_version(shelf.user, "kingdoms") == "1.1",
            "GET did not install release 1")
    require(got, offers(got, UNINSTALL) and not offers(got, GET),
            "the pack is not shown as installed")

    on = shelf.settings("on")
    require(on, on.values.get(ROW) == "On", "a new pack does not start On")
    off = shelf.settings("turned off", ROW + ".off", OK)
    require(off, shelf.player.stored(KEY.format(PACK)) == "0", "Off is not stored")

    registry.publish(2)
    updated = shelf.library("updated", LISTED, UPDATE)
    require(updated, packs.installed_version(shelf.user, "kingdoms") == "1.2",
            "UPDATE did not install release 2")
    require(updated, offers(updated, UNINSTALL) and not offers(updated, UPDATE),
            "the update is still offered")
    still = shelf.settings("still off")
    require(still, still.values.get(ROW) == "Off" and "Dialog line Version 1.2" in still.last,
            "the updated pack is not shown Off at its new version")

    cancelled = shelf.library("cancelled roll back", LISTED, ROLL_BACK, "prompt.cancel")
    require(cancelled, packs.installed_version(shelf.user, "kingdoms") == "1.2",
            "Cancel changed the pack")
    restored = shelf.library("rolled back", LISTED, ROLL_BACK, "prompt.roll-back")
    require(restored, packs.installed_version(shelf.user, "kingdoms") == "1.1"
            and offers(restored, UPDATE), "the pack or its update did not return")

    registry.publish(3)
    bulk = shelf.walk("update all", BOOKS, REFRESH, "library.tab.updates", "library.action.update-all")
    require(bulk, packs.installed_version(shelf.user, "kingdoms") == "1.3",
            "UPDATE ALL did not install release 3")

    removed = shelf.library("removed", LISTED, UNINSTALL, "prompt.uninstall")
    require(removed, not (shelf.user / "Graphics" / PACK).exists(), "the pack is still installed")
    require(removed, offers(removed, GET), "the removed pack is not offered again")


def check_languages(shelf, _):
    """Finds the packs for Kingdoms in the Library and in Settings, gets one and chooses it."""
    (other, _), (own, _) = packs.LANGUAGES["totala"], packs.LANGUAGES["kingdoms"]
    rows = f"library.row.{packs.REGISTRY}."
    steps = BOOKS, REFRESH, "library.tab.languages", LAST_ROWS
    listed = shelf.walk("languages", *steps)
    require(listed, [offers(listed, rows + tag) for tag in (TONGUE, own, other)] == [True, True, False],
            "the Library does not offer the languages for Kingdoms alone")
    menu = shelf.walk("Settings' languages", GEAR, LANGUAGE_SECTION, CHOICE, LAST_LANGUAGES)
    require(menu, [offers(menu, f"{CHOICE}.{tag}") for tag in (TONGUE, own, other)] == [True, True, False],
            "Settings does not offer the languages for Kingdoms alone")
    got = shelf.walk("got a language", *steps, rows + TONGUE, GET)
    require(got, (shelf.user / "Languages" / TONGUE).is_dir(), f"GET did not install {TONGUE}")
    chosen = shelf.walk("chose the language", GEAR, LANGUAGE_SECTION, CHOICE, LAST_LANGUAGES,
                        f"{CHOICE}.{TONGUE}", OK)
    require(chosen, shelf.player.stored('"open-annihilation.language"') == TONGUE,
            "Settings did not store the language")
    require_in_tongue(shelf)


def check_language_settings(shelf, _):
    """Chooses a language in Settings that is not installed, which downloads its pack."""
    shelf.walk("read the catalogue", BOOKS, REFRESH)
    listed = shelf.walk("Settings' last languages", GEAR, LANGUAGE_SECTION, CHOICE, LAST_LANGUAGES)
    # In one run: the pack moves up the list as soon as it is installed.
    chosen = shelf.play("got a language in Settings",
                        [*listed.steps, listed.press(f"{CHOICE}.{TONGUE}"), None, listed.press(OK)])
    require(chosen, (shelf.user / "Languages" / TONGUE).is_dir(), f"Settings did not install {TONGUE}")
    require(chosen, shelf.player.stored('"open-annihilation.language"') == TONGUE,
            "Settings did not store the language it got")
    require_in_tongue(shelf)


def require_in_tongue(shelf):
    """The main menu shows the words of the pack."""
    menu = shelf.play("main menu in the language",
                      [[{"kind": "pointer_move", "x": x, "y": y}] for x, y in (NOWHERE, MACHINE_AT)])
    require(menu, "Help line: Pack caption" in menu.report, "the main menu is not in the language")


def check_chosen(shelf, _):
    """Gets the language and the key layout the player chose, and sees each in the same run."""
    with shelf.player.preferences.open("a", encoding="utf-8") as stored:
        stored.write(f'"open-annihilation.language" "{TONGUE}"\n"open-annihilation.keys.layout" "{LAYOUT}"\n')
    gear = shelf.walk("Settings", GEAR)
    hover = [{"kind": "pointer_move", "x": x, "y": y} for x, y in (NOWHERE, MACHINE_AT)]
    # Settings keeps the layout's name once it has shown it, so it is seen before the download too.
    controls = [GEAR, gear.press(CONTROLS)]
    for tab, package, before, after, told in (
            ("languages", TONGUE, [], [hover[:1], hover[1:]], "Help line: Pack caption"),
            ("keys", LAYOUT, [*controls, gear.press("settings.cancel")], controls, f"Dialog line {LAYOUT_NAME}")):
        opening = [*before, BOOKS, REFRESH, f"library.tab.{tab}", LAST_ROWS,
                   f"library.row.{packs.REGISTRY}.{package}"]
        steps = [None]
        for control in opening:
            steps += [shown.press(control) if isinstance(control, str) else control, None]
            shown = shelf.play(f"{package} offered", steps)
        leaving = [shown.press("library.close-x"), None]
        for events in after:
            leaving += [events, None]
        without = shelf.play(f"{package} not got", [*steps, *leaving])
        require(without, told not in without.last, f"{package} shows before GET")
        got = shelf.play(f"got {package}", [*steps, shown.press(GET), None, None, *leaving])
        require(got, (shelf.user / tab.capitalize() / package).is_dir(), f"GET did not install {package}")
        require(got, told in got.last, f"{package} does not show in the run that got it")


def check_unsigned(shelf, _):
    """Turns Developer Mode on and off in Settings, and holds the Library to it each time."""
    def library(what, offered):
        shown = shelf.library(what)
        count = f"Dialog value {TAB} Graphics (1)" in shown.last
        require(shown, (offers(shown, LISTED), count) == (offered, offered),
                f"with Developer Mode {'on' if offered else 'off'} the unsigned registry's pack "
                f"is {'not ' if offered else ''}offered")

    library("before Developer Mode", False)
    for word, stored in (("on", "1"), ("off", "0")):
        chosen = shelf.walk(f"Developer Mode {word}", GEAR, LAST_SECTIONS, DEVELOPER,
                            f"{DEVELOPER_ROW}.{word}", OK)
        kept = shelf.player.stored(DEVELOPER_KEY), shelf.player.stored(OTHERS_KEY)
        require(chosen, kept == (stored, None), f"OK stored {kept} for Developer Mode {word}")
        library(f"with Developer Mode {word}", word == "on")


def check(part, game, tool, keep, packaged):
    """Runs one part with a player and a registry of its own."""
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder) / "registry"
        work.mkdir()
        (Path(folder) / "player").mkdir()
        shelf = Shelf(game, Path(folder) / "player", keep, packaged)
        registry = packs.PackRegistry(tool, work, room_packages(Path(folder) / "source"),
                                      [map_entry(), *packs.language_entries()],
                                      signed=part is not check_unsigned)
        try:
            registry.add_to(shelf.user)
            part(shelf, registry)
        finally:
            registry.close()


def main():
    """Runs the check in a folder of its own."""
    reader = argparse.ArgumentParser(description=__doc__)
    reader.add_argument("--keep", type=Path, help="a folder for the windows' pictures")
    reader.add_argument("--packaged", action="store_true", help="expect no built-in demo registry")
    reader.add_argument("--tool", required=True, help="oa-tool, which packs and signs")
    reader.add_argument("game", help="the game")
    options = reader.parse_args()
    if options.keep:
        options.keep.mkdir(parents=True, exist_ok=True)
    os.environ["OA_LIBRARY_DEMO_FIXTURE"] = "check"
    with ThreadPoolExecutor(max_workers=9) as pool:
        parts = [pool.submit(check, part, options.game, options.tool, options.keep, options.packaged)
                 for part in (check_packs, check_room, check_mods, check_person,
                              check_languages, check_language_settings, check_chosen, check_unsigned, check_card)]
    failures = [part.exception() for part in parts if part.exception()]
    if failures:
        sys.exit("\n".join(str(failure) for failure in failures))
    print("Kingdoms updated the graphics pack, mod and brain, rolled back the pack and mod, "
          "returned to the same installed mod in the Library after each switch, "
          "and offered no roll back on the brain. A battle played the mutator and brain, "
          "Settings offered the mod, the check showed over the Library, the Library and Settings "
          "offered the languages for Kingdoms and the main menu took one, a language and a "
          "key layout showed as they arrived, and an unsigned "
          "registry needed Developer Mode.")


if __name__ == "__main__":
    main()
