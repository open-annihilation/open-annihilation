#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check Enter, Escape and every letter on each of Total Annihilation's menus.

The game runs through its main loop on the dummy SDL drivers, started with
--fark, as check_native_automation.py starts it. Each menu is opened with the
mouse from the main menu, and then one key is pressed on it as it opened:

- the first Enter presses the menu's own button, such as Start on the
  skirmish setup, Select Map's list and New on the list of games;
- Escape goes back to the menu before it;
- Space presses the control with the lit edge, or on a list the button the list
  stands for;
- each letter 3.1c underlines there presses its button, and leads where the
  button leads or changes the control named;
- the other letters change nothing;
- once Tab has shown the ring, Enter presses the control it is on, and again
  when it is pressed twice, and the pointer's next move gives Enter back to the
  menu.

SCREENS states what 3.1c does with each key. Where the game has a control of
its own, or one connection for the original's four, its line says so.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import string
import sys
import tempfile
import time
import native_offline  # noqa: F401  wraps the launch

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_native_automation as automation  # noqa: E402
from check_native_room_keys import free_port  # noqa: E402

AutomationFailure = automation.AutomationFailure
# SDL's scancodes and key codes of the keys the check presses, on a US layout.
KEYS = {
    "Enter": (40, 13),
    "Escape": (41, 27),
    "Tab": (43, 9),
    "Space": (44, 32),
    "Down": (81, 1073741905),
    "Up": (82, 1073741906),
    **{letter: (4 + index, ord(letter)) for index, letter in enumerate(string.ascii_lowercase)},
}
# Seconds a key is given to start its effect, and a battle to load its map after that.
EFFECT_WAIT = 5
LOAD_WAIT = 60
# Seconds in which a key that does nothing would have shown an effect.
QUIET_WAIT = 0.4
# A point of each menu with no control under it.
NOWHERE = (2, 2)
# The games that run at once.
GAMES = 4

SINGLE = [("SINGLE", "single_player")]
OPTIONS = [*SINGLE, ("Options", "options")]
SKIRMISH = [*SINGLE, ("Skirmish", "skirmish")]
CAMPAIGN = [*SINGLE, ("NewCamp", "any_mission")]
PROVIDERS = [("MULTI", "mp_providers")]
GAME_LIST = [*PROVIDERS, ("SELECT", "mp_tcp/tcp"), ("OK", "mp_game_list")]
# A step whose second part starts with TYPED types the rest into the box pressed.
TYPED = "typed:"
NEW_GAME = [*GAME_LIST, ("STARTNEW", "mp_new_game"), ("GAMENAME", TYPED + "duel"),
            ("NICKNAME", TYPED + "host")]
ROOM = [*NEW_GAME, ("OK", "mp_battleroom")]

# Every menu: the presses that open it, and what each key does there. A place is
# a screen, "screen/dialog" for a dialog over it, or "=NAME" when the menu
# stays and the control of that name reads otherwise.
# The campaign and save checks hold the finished games, unlocked missions
# and saved games needed for Results, Any Mission and populated Load/Save.
SCREENS = {
    "main menu": (
        [],
        # native-frontend-controls presses I (Intro) and E (Exit) in the game.
        {"Enter": "single_player", "Escape": "main_menu", "Space": "single_player",
         "s": "single_player", "m": "mp_providers",
         "i": None, "e": None}),
    "Single Player": (
        SINGLE,
        {"Enter": "any_mission", "Escape": "main_menu", "Space": "any_mission",
         "n": "any_mission", "l": "load_game/msgbox", "s": "skirmish", "p": "main_menu", "o": "options"}),
    "Load Game with no saves": (
        [*SINGLE, ("LoadGame", "load_game/msgbox")],
        {"Enter": "single_player", "Escape": "single_player", "o": "single_player"}),
    "New Campaign": (
        CAMPAIGN,
        # A and C choose a side (native-frontend-controls).
        {"Enter": "briefing", "Escape": "single_player", "Space": "briefing", "s": "briefing",
         "p": "single_player", "a": "any_mission", "c": "=Campaign"}),
    "a mission's briefing": (
        [*CAMPAIGN, ("Start", "briefing")],
        # N turns the narration on and off (native-briefing-narration).
        {"Enter": "match", "Escape": "any_mission", "s": "match", "p": "any_mission",
         "n": "briefing"}),
    "Skirmish": (
        SKIRMISH,
        # The first letter free of each player row's caption: Player, Computer, Open.
        {"Enter": "match", "Escape": "single_player", "s": "match", "p": "single_player",
         "e": "map_selection/selmap", "l": "=StartLocation", "c": "=CommanderDeath", "m": "=Mapping",
         "i": "=LineOfSight", "d": "=Difficulty", "a": "=Player0", "o": "=Player1",
         "n": "=Player2"}),
    "Select Map over Skirmish": (
        [*SKIRMISH, ("SelectMap", "map_selection/selmap")],
        {"Enter": "skirmish", "Escape": "skirmish", "Space": "skirmish", "c": "skirmish",
         "s": "skirmish"}),
    "Options": (
        OPTIONS,
        # R and U put settings back that nothing has changed.
        {"Enter": "single_player", "Escape": "single_player", "o": "single_player",
         "c": "single_player", "s": "sound", "m": "music", "i": "speeds", "v": "visuals",
         "r": "options", "u": "options"}),
    "Options, Sound": (
        [*OPTIONS, ("SOUND", "sound")],
        {"Enter": "options", "Escape": "single_player", "o": "single_player",
         "c": "single_player", "m": "music", "i": "speeds", "v": "visuals",
         "s": "sound", "n": "sound", "r": "sound", "u": "sound"}),
    "Options, Music": (
        [*OPTIONS, ("MUSIC", "music")],
        {"Enter": "options", "Escape": "single_player", "o": "single_player",
         "c": "single_player", "s": "sound", "i": "speeds", "v": "visuals",
         "m": "music", "r": "music", "u": "music"}),
    "Options, Interface": (
        [*OPTIONS, ("SPEEDS", "speeds")],
        {"Enter": "options", "Escape": "single_player", "o": "single_player",
         "c": "single_player", "s": "sound", "m": "music", "v": "visuals",
         "i": "speeds", "r": "speeds", "u": "speeds"}),
    "Options, Visuals": (
        [*OPTIONS, ("VISUALS", "visuals")],
        {"Enter": "options", "Escape": "single_player", "o": "single_player",
         "c": "single_player", "s": "sound", "m": "music", "i": "speeds",
         "v": "visuals", "r": "visuals", "u": "visuals"}),
    "Select Connection": (
        PROVIDERS,
        # 3.1c opens its first row, a serial cable. The one row here is TCP/IP.
        {"Enter": "mp_tcp/tcp", "Escape": "main_menu", "Space": "mp_tcp/tcp", "s": "mp_tcp/tcp",
         "p": "main_menu", "o": "options"}),
    "TCP/IP address": (
        GAME_LIST[:-1],
        {"Enter": "mp_game_list", "Escape": "mp_providers"}),
    "Select Game": (
        GAME_LIST,
        # With no game listed J and W do nothing. U asks for the list again.
        {"Enter": "mp_new_game", "Escape": "mp_providers", "n": "mp_new_game",
         "p": "mp_providers", "u": "mp_game_list"}),
    "Create New Game": (
        # As it opens, with the light on Next and no name yet, which a box asks for.
        GAME_LIST + [("STARTNEW", "mp_new_game")],
        {"Enter": "mp_new_game/msgbox", "Escape": "mp_game_list", "Space": "mp_new_game/msgbox",
         "n": "mp_new_game/msgbox", "p": "mp_game_list"}),
    "Create New Game, named": (
        NEW_GAME,
        # Pressed with the keyboard in no box, as each key's sender here arranges.
        {"Enter": "mp_battleroom", "Escape": "mp_game_list", "n": "mp_battleroom",
         "p": "mp_game_list"}),
    "Battle room": (
        ROOM,
        {"Enter": "mp_battleroom", "Escape": "mp_game_list"}),
    "Select Map over the battle room": (
        [*ROOM, ("MAP", "mp_battleroom/selmap")],
        {"Enter": "mp_battleroom", "Escape": "mp_battleroom", "c": "mp_battleroom",
         "s": "mp_battleroom"}),
    "Unit Restrictions": (
        [*ROOM, ("RESTRICTIONS", "mp_battleroom/restrict2")],
        # With no list saved L opens a message box. R resets and stays.
        {"Enter": "mp_battleroom", "Escape": "mp_battleroom", "o": "mp_battleroom",
         "c": "mp_battleroom", "l": "mp_battleroom/msgbox", "s": "mp_battleroom/savelist",
         "r": "mp_battleroom/restrict2"}),
    "Load List with no lists": (
        [*ROOM, ("RESTRICTIONS", "mp_battleroom/restrict2"), ("Load", "mp_battleroom/msgbox")],
        {"Enter": "mp_battleroom/restrict2", "Escape": "mp_battleroom/restrict2",
         "o": "mp_battleroom/restrict2"}),
    "Save List": (
        [*ROOM, ("RESTRICTIONS", "mp_battleroom/restrict2"), ("Save", "mp_battleroom/savelist")],
        # The name is empty, so Enter and O close the window and save nothing.
        {"Enter": "mp_battleroom/restrict2", "Escape": "mp_battleroom/restrict2",
         "o": "mp_battleroom/restrict2", "c": "mp_battleroom/restrict2"}),
}


def key_events(name):
    """A key pressed and let go, with the letter it types between, as a keyboard sends them."""
    scancode, keycode = KEYS[name]
    event = {"key": name, "scancode": scancode, "keycode": keycode}
    typed = [{"kind": "text", "text": name}] if len(name) == 1 else []
    return [{"kind": "key_down", **event}, *typed, {"kind": "key_up", **event}]


class Menus:
    """A running game and the menus it shows."""

    def __init__(self, native, game_dir, workdir):
        workdir.mkdir(parents=True, exist_ok=True)
        self.game = automation.Game(native, game_dir, workdir, ["--dplay-port", str(free_port())])
        try:
            endpoint = self.game.endpoint()
            self.client = automation.Client(endpoint["address"])
            hello = self.client.request("hello", versions=[1], client="check", token=endpoint["token"])
            if not hello.get("ok"):
                raise AutomationFailure(f"hello was answered {hello}")
            automation.wait_screen(self.client, "main_menu")
        except Exception:
            self.game.stop()
            raise

    def stop(self):
        self.client.close()
        self.game.stop()

    def send(self, events):
        answer = self.client.request("input", events=events)
        if not answer.get("ok"):
            raise AutomationFailure(f"input was answered {answer}")

    def place(self):
        """The menu shown, with the dialog over it; the game's own buttons are no dialog."""
        answer = self.client.request("screen")
        dialogs = [name for name in answer.get("dialogs") or [] if not name.startswith("oa.")]
        return "/".join([str(answer.get("screen")), *dialogs[:1]])

    def controls(self):
        """What each control of the menu reads, by its name."""
        answer = self.client.request("controls")
        return {control.get("name"): (control.get("text"), control.get("enabled"),
                                      control.get("value"), tuple(control.get("items") or ()),
                                      control.get("selected"))
                for control in answer.get("controls", [])}

    def wait_place(self, wanted):
        """Waits for a place and returns the one the game is then at."""
        place = self.place()
        deadline = time.monotonic() + EFFECT_WAIT
        loading = False
        while place != wanted and time.monotonic() < deadline:
            if wanted == "match" and place == "loading" and not loading:
                deadline = time.monotonic() + LOAD_WAIT
                loading = True
            time.sleep(0.05)
            place = self.place()
        return place

    def open(self, steps):
        """Opens a menu from the main menu with the mouse."""
        for _ in range(12):
            if self.place() == "main_menu":
                break
            before = self.place()
            self.send(key_events("Escape"))
            deadline = time.monotonic() + 2
            while self.place() == before and time.monotonic() < deadline:
                time.sleep(0.05)
        if self.place() != "main_menu":
            raise AutomationFailure(f"Escape left {self.place()}, not the main menu")
        for name, wanted in steps:
            x, y, width, height = automation.find_control(self.client, name)["rect"]
            self.send(automation.click_events(x + width // 2, y + height // 2))
            if wanted.startswith(TYPED):
                for letter in wanted[len(TYPED):]:
                    self.send(key_events(letter))
                continue
            place = self.wait_place(wanted)
            if place != wanted:
                raise AutomationFailure(f"a click on {name} led to {place}, not {wanted}")
        # The pointer rests beside the controls, and a press there leaves a
        # name's box, so the keys are the menu's.
        if steps:
            self.send(automation.click_events(*NOWHERE))
            time.sleep(0.1)


def try_key(menus, title, steps, key, wanted):
    """Presses one key on a freshly opened menu; returns what is wrong, or None."""
    menus.open(steps)
    before, was = menus.controls(), menus.place()
    if title == "Battle room" and key == "Enter":
        menus.send(key_events("p"))
        if menus.controls()["MESSAGE"][0] != "p":
            return "Battle room: P did not reach the chat line"
    menus.send(key_events(key))
    if wanted.startswith("="):
        name = wanted[1:]
        deadline = time.monotonic() + EFFECT_WAIT
        now = menus.controls()
        while now.get(name) == before.get(name) and time.monotonic() < deadline:
            time.sleep(0.05)
            now = menus.controls()
        if menus.place() != was or name not in before or now.get(name) == before[name]:
            return f"{title}: {key} left {name} as it was and led to {menus.place()}"
        return None
    if wanted == was:
        time.sleep(QUIET_WAIT)
        place = menus.place()
    else:
        place = menus.wait_place(wanted)
    if place != wanted:
        return f"{title}: {key} led to {place}, not {wanted}"
    if title == "Battle room" and key == "Enter" and menus.controls()["MESSAGE"][0]:
        return "Battle room: Enter left the chat line unsent"
    return None


def try_silent(menus, title, steps, letters):
    """Checks letters that stay on this menu, including those that type."""
    menus.open(steps)
    before, was = menus.controls(), menus.place()
    # With the online entry present, B asks about services. Cancel explicitly
    # so every other letter still reaches the menu.
    if title == "main menu" and "EnterBYBtn" in before:
        letters = letters.replace("b", "")
        menus.send(key_events("b"))
        automation.wait_dialogs(menus.client, ["oa.expansion-services"])
        menus.send(key_events("n"))
        screen = menus.client.request("screen")
        if screen.get("focused") != "oa.expansion-services.turn-on":
            return "Main menu: N changed the services question"
        menus.send(key_events("Tab"))
        if menus.client.request("screen").get("focused") != "oa.expansion-services.cancel":
            return "Main menu: Tab did not reach Cancel"
        menus.send(key_events("Enter"))
        automation.wait_dialogs(menus.client, [])
    for letter in letters:
        menus.send(key_events(letter))
    time.sleep(QUIET_WAIT)
    box = {"TCP/IP address": "ADDRESS", "Battle room": "MESSAGE"}.get(title)
    if box:
        if menus.place() == was and menus.controls()[box][0] == before[box][0] + letters:
            return None
        return f"{title}: the letters did not reach {box}"
    if menus.place() == was and menus.controls() == before:
        return None
    return f"{title}: one of the letters {letters} led to {menus.place()} or changed a control"


def tab_to(menus, name):
    """Leaves the current stop at least once before looking for name."""
    for _ in range(10):
        menus.send(key_events("Tab"))
        time.sleep(0.1)
        screen = menus.client.request("screen")
        if screen.get("focused") == name and screen.get("focus_shown"):
            return
    raise AutomationFailure(f"Tab did not put the ring on {name}")


def check_picker(menus, title, steps, key, stop):
    """Compare the parent menu's map with the one previewed before leaving."""
    button, picker = steps[-1]
    parent = steps[-2][1]
    menus.open(steps[:-1])
    label = "MapName" if parent == "skirmish" else "MAPNAME"
    old = menus.controls()[label][0]
    x, y, width, height = automation.find_control(menus.client, button)["rect"]
    menus.send(automation.click_events(x + width // 2, y + height // 2))
    if menus.wait_place(picker) != picker:
        return f"{title}: {button} did not open the picker"
    items, selected = menus.controls()["MAPNAMES"][3:]
    direction = "Down" if selected < len(items) // 2 else "Up"
    for _ in range(len(items)):
        menus.send(key_events(direction))
        time.sleep(0.1)
        now = menus.controls()["MAPNAMES"][4]
        if now == selected or not 0 <= now < len(items):
            return f"{title}: {direction} did not move the selection"
        selected = now
        if items[now] != old:
            break
    else:
        return f"{title}: no different map to preview"
    if stop:
        tab_to(menus, stop)
    menus.send(key_events(key))
    where = menus.wait_place(parent)
    if where != parent:
        return f"{title}: {key} on {stop or 'opening focus'} led to {where}, not {parent}"
    wanted = old if key == "Escape" or stop == "PREVMENU" else items[selected]
    kept = menus.controls()[label][0]
    if kept != wanted:
        return f"{title}: {key} on {stop or 'opening focus'} kept {kept}, expected {wanted}"
    return None


def check_multiplayer_ring(menus):
    """Two Returns on Update refresh the list. A move restores New."""
    menus.open(GAME_LIST)
    tab_to(menus, "UPDATE")
    for press in ("Enter", "a second Enter"):
        menus.send(key_events("Enter"))
        time.sleep(QUIET_WAIT)
        screen = menus.client.request("screen")
        if (menus.place() != "mp_game_list" or screen.get("focus_shown")
                or screen.get("focused") != "UPDATE"):
            return f"Select Game: {press} on Update left {menus.place()} focused on {screen.get('focused')}"
    menus.send(automation.click_events(NOWHERE[0] + 1, NOWHERE[1])[:1])
    menus.send(key_events("Enter"))
    if menus.wait_place("mp_new_game") != "mp_new_game":
        return f"Select Game: pointer motion then Enter led to {menus.place()}, not Create New Game"
    return None


def check_ring(menus):
    """Enter with the ring, and after the pointer has moved."""
    problems = []
    menus.open(SKIRMISH)
    before = menus.controls()["StartLocation"]
    menus.send(key_events("Tab"))
    time.sleep(0.2)
    screen = menus.client.request("screen")
    if screen.get("focused") != "StartLocation" or not screen.get("focus_shown"):
        return [f"Skirmish: Tab put the ring on {screen.get('focused')}, not StartLocation"]
    for press in ("Enter", "a second Enter"):
        menus.send(key_events("Enter"))
        time.sleep(QUIET_WAIT)
        if menus.place() != "skirmish":
            return [f"Skirmish: {press} on Location led to {menus.place()}"]
        now = menus.controls()["StartLocation"]
        if now == before:
            problems.append(f"Skirmish: {press} on Location changed nothing")
        before = now
    menus.send(automation.click_events(NOWHERE[0] + 1, NOWHERE[1] + 1)[:1])
    menus.send(key_events("Enter"))
    place = menus.wait_place("match")
    if place != "match":
        problems.append(f"Skirmish: Enter after a move of the pointer led to {place}, not match")
    return problems


def tries():
    """Every press the check makes, the longest first so that the games end together."""
    jobs = [(False, (check_multiplayer_ring,))]
    for title, (steps, keys) in SCREENS.items():
        for key, wanted in keys.items():
            if title.startswith("Select Map") and key in ("Enter", "Escape"):
                stops = ("", "MAPNAMES", "PREVMENU") if key == "Enter" else ("",)
                for stop in stops:
                    jobs.append((False, (check_picker, title, steps, key, stop)))
            elif wanted is not None:
                jobs.append((wanted == "match", (try_key, title, steps, key, wanted)))
        silent = "".join(letter for letter in string.ascii_lowercase if letter not in keys)
        jobs.append((False, (try_silent, title, steps, silent)))
    return [job for _, job in sorted(jobs, key=lambda job: not job[0])]


def report(problem):
    """Prints a problem as soon as it is found, so a run that is cut short names it."""
    print(f"menu keys check: {problem}", flush=True)
    return problem


def run_share(native, game_dir, workdir, share, ring):
    """Makes some of the presses in one game, starting another after each battle."""
    problems, menus, round_number = [], None, 0
    try:
        for function, *arguments in [*share, *([(check_ring,)] if ring else [])]:
            if menus is None:
                round_number += 1
                menus = Menus(native, game_dir, workdir / str(round_number))
            try:
                found = function(menus, *arguments)
                if found:
                    for problem in found if isinstance(found, list) else [found]:
                        problems.append(report(problem))
                # A typed address is remembered when the game goes back.
                if "TCP/IP address" in arguments or menus.place().split("/")[0] in ("match", "loading"):
                    menus.stop()
                    menus = None
            except (AutomationFailure, OSError, ValueError, KeyError, TypeError) as failure:
                what = " ".join(str(part) for part in arguments if isinstance(part, str))
                problems.append(report(f"{what}: {type(failure).__name__}: {failure}"))
                menus.stop()
                menus = None
    finally:
        if menus is not None:
            menus.stop()
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--scratch-root", type=Path, required=True)
    arguments = parser.parse_args()
    jobs = tries()
    with tempfile.TemporaryDirectory(prefix="menu-keys-", dir=arguments.scratch_root) as scratch:
        with ThreadPoolExecutor(GAMES) as pool:
            shares = [pool.submit(run_share, arguments.native.resolve(), arguments.game_dir,
                                  Path(scratch) / f"game-{index}", jobs[index::GAMES], index == 0)
                      for index in range(GAMES)]
            problems = [problem for share in shares for problem in share.result()]
    if problems:
        print(f"menu keys check: {len(problems)} of {len(jobs) + 1} tries differ")
        return 1
    print(f"menu keys check: Enter, Escape and every letter do what they should on "
          f"{len(SCREENS)} menus, in {len(jobs) + 1} tries")
    return 0


if __name__ == "__main__":
    sys.exit(main())
