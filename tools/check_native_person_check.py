#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Show the check that the player is a person over every menu a download starts from.

A registry on this machine lists a mutator and a map and asks for the check
before each download (native_registry.py). Nobody answers a real one: the
registry is the check's own and says itself that its check was passed.

Total Annihilation runs on the dummy display and is pressed through the
automation endpoint. A mutator is turned on in the skirmish setup, the
campaign setup and a battle room, a map is asked for in the map browser, and a
mutator in the Library. Each time the window opens over that menu with the
registry's code, and once the registry has its answer the window closes and
the download goes on, with nothing pressed. The Library's demo, which has a
download of its own, does the same with a registry inside the game, and says why
when that registry does not offer it. In the campaign the check comes
while Get mutators waits for the download, and opens over it. In the skirmish
it runs out first, and Try again asks for another.

A run nobody watches installs what the Library fetched and leaves a picker's
package for a run somebody watches, so only the Library's part waits for the
install.

Every part has a game, a player and a registry of its own, and all run at once.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import sys
import tempfile
import time

import check_native_automation as automation
import native_pack_registry as packs
from check_native_automation_settings import listed, wait_control, wait_gone

CODE, NEXT_CODE = "HXQ7-4KP2", "MNP3-8QR1"
MUTATOR, MUTATOR_NAME = "ridge-range", "Ridge Range"
MAP, MAP_NAME = "ridge-isle", "Ridge Isle"
MANIFEST = f"""oamut: 1
id: {MUTATOR}
name: "{MUTATOR_NAME}"
version: "1.0"
author:
  name: "The Open Annihilation Authors"
tags: ["gameplay"]
works-with: ["*"]
layers: ["units"]
"""
SCRIPT = "function mutate(ctx)\n  return {}\nend\n"
SHOWN_CODE = "oa.challenge.code"
OPEN, CANCEL, TRY_AGAIN = "oa.challenge.open", "oa.challenge.cancel", "oa.challenge.try-again"
DEMO = "oa.library.games.kingdoms-demo"
SWITCH = f"oa.mutators.row.{MUTATOR}.switch.on"


def require(held, what):
    """Raises unless something held."""
    if not held:
        raise automation.AutomationFailure(what)


def until(held, what):
    """Waits for something to hold."""
    deadline = time.monotonic() + automation.TIMEOUT
    while not held():
        require(time.monotonic() < deadline, what)
        time.sleep(0.05)


class Part:
    """One game at one menu, and what its registry saw."""

    def __init__(self, client, registry, user):
        self.client = client
        self.state = registry.state
        self.user = user

    def screen(self):
        """The game's screen."""
        return self.client.request("screen").get("screen")

    def press(self, name, screen=None):
        """Waits for a control and clicks it, on the screen shown unless one is named."""
        wait_control(self.client, name, lambda control: control.get("enabled", True))
        automation.click_control(self.client, name, screen or self.screen())

    def tap(self, name, count=1):
        """Sends the taps together so the second finger lands within the double-tap interval."""
        x, y, width, height = wait_control(self.client, name)["rect"]
        tap = [dict(kind=kind, x=x + width // 2, y=y + height // 2)
               for kind in ("finger_down", "finger_up")]
        answer = self.client.request("input", expect_screen=self.screen(), events=tap * count)
        require(answer.get("ok"), f"tapping {name} was answered {answer}")

    def type(self, letters):
        """Types lower-case letters into the field that was clicked, a key and its text at a time."""
        events = []
        for letter in letters:
            key = {"key": letter.upper(), "scancode": ord(letter) - ord("a") + 4, "keycode": ord(letter)}
            events += [{"kind": "key_down", **key}, {"kind": "text", "text": letter},
                       {"kind": "key_up", **key}]
        answer = self.client.request("input", expect_screen=self.screen(), events=events)
        require(answer.get("ok"), f"typing was answered {answer}")

    def walk(self, *steps):
        """Presses each control and waits for the screen it opens."""
        for control, screen in steps:
            self.press(control)
            automation.wait_screen(self.client, screen)

    def dialog(self):
        """The dialog on top, or None."""
        dialogs = self.client.request("screen").get("dialogs")
        return dialogs[0] if dialogs else None

    def fetches_list(self):
        """Has the Library fetch the registry's list, which the pickers read too."""
        self.press("oa.button")
        self.press("oa.library.refresh")
        self.press("oa.library.tab.mutators")
        wait_control(self.client, f"oa.library.row.{packs.REGISTRY}.{MUTATOR}")
        self.press("oa.library.close")
        wait_gone(self.client, "oa.library.close")

    def shows_check(self, screen, code=CODE):
        """The window opens with the code, on the screen the download started from."""
        wait_control(self.client, SHOWN_CODE, lambda control: control.get("text") == code)
        shown = self.client.request("screen")
        require(shown.get("screen") == screen and shown.get("dialogs")[0] == "oa.challenge",
                f"the check is not on top of {screen}: {shown}")
        require(not self.state.fetched, "the package was fetched before the check was passed")
        names = [control["name"] for control in listed(self.client)]
        require(CANCEL in names, "the check has no Cancel")

    def goes_on(self, under=None):
        """The registry has its answer: the window closes and the package comes, with no press.

        The dialog it stood over is on top again.
        """
        self.state.answer_check()
        wait_gone(self.client, SHOWN_CODE)
        require(under is None or self.dialog() == under, f"the check did not stand over {under}")
        until(lambda: self.state.fetched, "the download did not go on")

    def installs_mutator(self):
        """The mutator reaches the player's folder."""
        until((self.user / "Mutators" / MUTATOR / "oamut.yaml").is_file,
              "the mutator was not installed")


def skirmish(part):
    """The mutator picker of the skirmish setup, with a check that runs out first."""
    part.walk(("SINGLE", "single_player"), ("Skirmish", "skirmish"))
    part.press("oa.mutators")
    part.press(SWITCH)
    part.shows_check("skirmish")
    part.state.answer_check("expired")
    wait_control(part.client, TRY_AGAIN)
    part.state.ask_for_check(NEXT_CODE)
    part.press(TRY_AGAIN)
    part.shows_check("skirmish", code=NEXT_CODE)
    part.goes_on("oa.mutator-picker")


def campaign(part):
    """The campaign setup, with Use these pressed before the registry asks."""
    part.state.ask_for_check(CODE, after=3.0)
    part.walk(("SINGLE", "single_player"), ("NewCamp", "any_mission"))
    part.press("oa.mutators")
    part.press(SWITCH)
    part.press("oa.mutators.use")
    part.shows_check("any_mission")
    part.goes_on("oa.prompt")


def battle_room(part):
    """The mutator picker of a battle room this player hosts."""
    part.walk(("MULTI", "mp_providers"), ("SELECT", "mp_tcp"), ("OK", "mp_game_list"))
    # "Updating..." stands over the list until its first search is over.
    automation.wait_dialogs(part.client, [])
    part.walk(("STARTNEW", "mp_new_game"))
    for field, words in (("GAMENAME", "ridge"), ("NICKNAME", "keep")):
        part.press(field)
        part.type(words)
        # The name's field starts with the computer's own user.
        wait_control(part.client, field, lambda control, typed=words: control["text"].endswith(typed))
    part.walk(("OK", "mp_battleroom"))
    part.press("oa.mutators")
    part.press(SWITCH)
    part.shows_check("mp_battleroom")
    part.goes_on("oa.mutator-picker")


def map_browser(part):
    """The map browser over the skirmish's list of maps."""
    part.walk(("SINGLE", "single_player"), ("Skirmish", "skirmish"), ("SelectMap", "map_selection"))
    part.press("oa.more-maps")
    part.press("oa.maps-filter-downloads")
    part.press(f"oa.maps-card-{MAP}-{MAP}")
    part.press("oa.maps-select")
    part.shows_check("map_selection")
    part.goes_on("oa.map-browser")


def library(part):
    """The Library, whose check Cancel closes with the download."""
    part.press("oa.button")
    part.press("oa.library.tab.mutators")
    part.press(f"oa.library.row.{packs.REGISTRY}.{MUTATOR}")
    part.press("oa.library.action.get")
    part.shows_check("main_menu")
    part.press(CANCEL)
    wait_gone(part.client, SHOWN_CODE)
    part.press("oa.library.action.get")
    part.shows_check("main_menu")
    part.goes_on("oa.library")
    part.installs_mutator()


def demo(part):
    """A demo from the Library's Games, with three clicks on Install.

    The registry lists it after a while, and answers after two looks (demo_registry.hpp)."""
    part.press("oa.button")
    part.press("oa.library.tab.games")
    x, y, width, height = wait_control(part.client, f"{DEMO}.install")["rect"]
    part.press(f"{DEMO}.install")
    # Each further press lands where Install was, even once Cancel is there.
    for count in (2, 3):
        again = [dict(event, clicks=count) for event in automation.click_events(x + width // 2, y + height // 2)[1:]]
        answer = part.client.request("input", expect_screen=part.screen(), events=again)
        require(answer.get("ok"), f"press {count} on Install was answered {answer}")
        wait_control(part.client, f"{DEMO}.cancel")
    wait_control(part.client, SHOWN_CODE, lambda control: control.get("text") == CODE)
    require(part.dialog() == "oa.challenge", "the check is not on top of the Library")
    wait_gone(part.client, SHOWN_CODE)
    require(part.dialog() == "oa.library", "the check did not stand over the Library")
    wait_control(part.client, f"{DEMO}.play")


def demo_not_offered(part):
    """A demo the registry does not list, with a double tap on Install and a later tap on Cancel."""
    part.press("oa.button")
    part.press("oa.library.tab.games")
    part.tap(f"{DEMO}.install", count=2)
    require(any(control["name"] == f"{DEMO}.cancel" for control in listed(part.client)),
            "a double tap cancelled the demo")
    part.tap(f"{DEMO}.cancel")
    wait_control(part.client, f"{DEMO}.install")
    wait_control(part.client, f"{DEMO}.state",
                 lambda control: control.get("text") == "The demo is unavailable.")


PARTS = {part.__name__: part
         for part in (skirmish, campaign, battle_room, map_browser, library, demo, demo_not_offered)}
# A build with tests holds the demos' registry (OA_LIBRARY_DEMO_FIXTURE).
DEMO_REGISTRY = {"demo": "check-slowly", "demo_not_offered": "not-offered"}


def packages(folder):
    """Writes the mutator the registry packs, and the entry of a map no pack holds."""
    mutator = folder / MUTATOR
    mutator.mkdir()
    (mutator / "oamut.yaml").write_text(MANIFEST, encoding="utf-8")
    (mutator / "mutator.lua").write_text(SCRIPT, encoding="utf-8")
    listed_for = {"supportedGames": ["totala"]}
    return [(mutator, "oamut", MUTATOR_NAME, {**listed_for, "works_with": ["*"], "layers": ["units"]})]


def map_entry(registry_work):
    """The catalogue's entry of a map. Its file is served, and is no pack: only its download counts."""
    file = registry_work / f"{MAP}.oamap"
    file.write_bytes(b"no pack\n")
    maps = [{"map": f"{MAP}@{MAP}", "name": MAP_NAME, "players": 2, "size": "4x4"}]
    entry = packs.native_registry.package("oamap", MAP, MAP_NAME, 1, file, "1.0", maps=maps)
    entry["supportedGames"] = ["totala"]
    return entry, file


def check(name, arguments, folder):
    """Runs one part; raises AutomationFailure when it differs."""
    user, work, source = (folder / part for part in ("user", "registry", "source"))
    for made in (user, work, source):
        made.mkdir(parents=True)
    entry, file = map_entry(source)
    registry = packs.PackRegistry(arguments.tool, work, packages(source), [entry])
    (registry.served / "v1" / "p" / f"{entry['sha256']}.oamap").write_bytes(file.read_bytes())
    registry.state.files[entry["sha256"]] = "oamap"
    registry.state.ask_for_check(CODE)
    registry.add_to(user)
    # The battle room is hosted on any free port: other checks host beside this one.
    game = automation.Game(arguments.native, arguments.game_dir, folder,
                           ["--user-folder", str(user), "--resolution", arguments.resolution,
                            "--dplay-port", "0"],
                           variables={"OA_LIBRARY_DEMO_FIXTURE": DEMO_REGISTRY.get(name, "check")})
    client = None
    try:
        endpoint = game.endpoint()
        client = automation.Client(endpoint["address"])
        hello = client.request("hello", versions=[1], client=name, token=endpoint["token"])
        require(hello.get("ok"), f"hello was answered {hello}")
        automation.wait_screen(client, "main_menu")
        part = Part(client, registry, user)
        part.fetches_list()
        PARTS[name](part)
        client.request("quit")
        game.wait_end()
        print(f"{name}: passed")
    except (automation.AutomationFailure, OSError, ValueError) as failure:
        game.stop()
        game.take_output()
        lines = "\n".join(f"{name}: {line}" for line in game.lines)
        raise automation.AutomationFailure(f"{lines}\n{name}: {failure}") from failure
    finally:
        if client:
            client.close()
        registry.close()


def main():
    """Runs the parts at once, each in a folder of its own."""
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", required=True)
    parser.add_argument("--tool", required=True, help="oa-tool, which packs and signs")
    parser.add_argument("--game-dir", required=True)
    parser.add_argument("--resolution", default="1280x960")
    parser.add_argument("parts", nargs="*", help="the parts to run; all of them without one")
    arguments = parser.parse_args()
    names = arguments.parts or list(PARTS)
    failed = False
    with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(len(names)) as pool:
        for run in [pool.submit(check, name, arguments, Path(folder) / name) for name in names]:
            try:
                run.result()
            except automation.AutomationFailure as failure:
                print(f"person check: {failure}", file=sys.stderr)
                failed = True
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
