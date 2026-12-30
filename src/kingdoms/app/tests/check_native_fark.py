#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive Kingdoms through the automation endpoint (--fark), in one live session.

  defeat   Play the Machine from the main menu: the battle's tick moves on with
           no input, the state's digest is the one the log gives for that tick,
           the battle's own menu is a dialog, and a monarch told to
           destroy itself ends it on the Defeat screen. Proceed goes to the
           battle room and Previous to the main menu, where Exit ends the run.
  victory  The first mission of the Book of Darien: its film, the player's name,
           the book, the aims and the battle, first lost on purpose and played
           again as Proceed offers, then won with a player's clicks. The Victory
           screen's Main Menu button goes back to the main menu.
  scaled   In a window wider than the menu's picture, a frame is the picture without
           its bars, and a region in the game's space covers what shows there.
  own      Open Annihilation's own controls, at 640x480 and 1920x1080: the main menu's
           two buttons say which has the focus, by keys, gamepad and pointer; a
           button of Settings is listed where it is drawn, in view or not; and the
           preferences answered are the stored ones once Settings has changed them.
           Left-handed shoulders reverse the section order, leaving the keys alone.
  switch   Total Annihilation goes to Kingdoms from its Library and the same
           client goes on. Empty in Settings clears the player's downloads in each game.

Each opens a window on SDL's dummy drivers. The endpoint is refused where no
window is, which `defeat` checks first.
"""

import argparse
import os
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[4]
sys.path.insert(0, str(ROOT / "tools"))
import check_native_automation as automation  # noqa: E402
import check_native_automation_hit_areas as hits  # noqa: E402

Failure = automation.AutomationFailure
SCALE = max(1.0, float(os.environ.get("OA_TEST_TIMEOUT_SCALE", "1")))
TIMEOUT = 45.0 * SCALE
CTRL, SHIFT, ESCAPE, ENTER, TAB, F1, FASTER = 224, 225, 41, 40, 43, 58, 46
A, D, K, L, M, W = 4, 7, 14, 15, 16, 26
RIGHT, LEFT, DOWN, UP = 79, 80, 81, 82
TICKS_A_SECOND = 30
REPORTED = 100  # the log's line of the match's state comes every so many ticks

# The first mission, in its opening view: the soldiers stand in two boxes, and
# the messenger between them. He wins it by reaching a cell of the map, once the
# soldiers have gone ahead to the crossing. They seldom fail him; the mission
# is then played again. A cell is 16 map pixels, and the ground there is drawn
# 40 up.
SOLDIERS = [((96, 120), (360, 190)), ((96, 240), (300, 330))]
MESSENGER, MESSENGER_NAME = (192, 216), "Emen the Messenger"
CROSSING, GOAL = (80, 121), (118, 84)
HEAD_START = 600
TRIES = 4
CELL, LIFT = 16, 40
AIM = (256, 200)


class Client(automation.Client):
    """A client that keeps the events that come among the answers."""

    def __init__(self, address):
        super().__init__(address)
        self.events = []

    def read_frame(self):
        while (frame := super().read_frame()) is not None and "event" in frame[0]:
            self.events.append(frame[0])
        return frame

    def ask(self, op, **fields):
        answer = self.request(op, **fields)
        if not answer.get("ok"):
            raise Failure(f"{op} was refused: {answer}")
        return answer

    def heard(self, kind):
        """The events of a kind so far, without their numbers and times."""
        skipped = ("event", "seq", "frame", "tick")
        return [{key: value for key, value in event.items() if key not in skipped}
                for event in self.events if event["event"] == kind]


class Player:
    """What a person does with the pointer and the keys, and what the game shows."""

    def __init__(self, client, game):
        self.client = client
        self.game = game

    def screen(self):
        return self.client.ask("screen")

    def until(self, what, met, seconds=TIMEOUT):
        """Waits until the screen answer meets a condition, and returns it."""
        deadline = time.monotonic() + seconds
        while not met(shown := self.screen()):
            if time.monotonic() > deadline:
                raise Failure(f"no {what} within {seconds:.0f} s: {shown}")
            time.sleep(0.05)
        return shown

    def reach(self, name, dialogs=None):
        return self.until(f"{name} {dialogs or ''}", lambda shown: shown["screen"] == name and (
            dialogs is None or shown["dialogs"] == dialogs))

    def click(self, x, y):
        self.client.ask("input", events=automation.click_events(x, y))

    def press(self, name):
        control = automation.find_control(self.client, name)
        if not control["visible"] or not control["enabled"]:
            raise Failure(f"{name} takes no press: {control}")
        x, y, width, height = control["rect"]
        self.click(x + width // 2, y + height // 2)

    def drag(self, start, end):
        at, to = ({"x": x, "y": y} for x, y in (start, end))
        self.client.ask("input", events=[
            {"kind": "pointer_move", **at}, {"kind": "button_down", **at},
            {"kind": "pointer_move", **to}, {"kind": "button_up", **to}])

    def key(self, *scancodes):
        """Presses keys together: the last one while the others are held."""
        self.client.ask("input", events=[{"kind": "key_down", "scancode": code} for code in scancodes]
                        + [{"kind": "key_up", "scancode": code} for code in reversed(scancodes)])

    def tap(self, button):
        """Press and release one gamepad button."""
        for kind in ("pad_down", "pad_up"):
            self.client.ask("input", events=[{"kind": kind, "button": button}])

    def skip_film(self, after):
        """Leaves a screen, and ends the film that follows it when one plays."""
        if self.until("next screen", lambda shown: shown["screen"] != after)["screen"] == "movie":
            self.key(ESCAPE)

    def look_at(self, x, y):
        """Moves the battle's view with the arrow keys until its corner is there, and returns it."""
        for _ in range(100):
            camera = self.screen()["camera"]
            events = []
            for gap, more, less in ((x - camera["x"], RIGHT, LEFT), (y - camera["y"], DOWN, UP)):
                # Each press moves the view by a cell.
                code, presses = (more if gap > 0 else less), min(12, abs(gap) // CELL)
                if presses:
                    events += [{"kind": "key_down", "scancode": code}] * presses
                    events.append({"kind": "key_up", "scancode": code})
            if not events:
                return camera
            self.client.ask("input", events=events)
        raise Failure(f"the view did not reach {x},{y}: {self.screen()}")

    def send_to(self, cell):
        """Orders what is selected to a cell of the map."""
        x, y = cell[0] * CELL, cell[1] * CELL - LIFT
        camera = self.look_at(max(0, x - AIM[0]), max(0, y - AIM[1]))
        self.key(M)
        self.click(x - camera["x"], y - camera["y"])


def same_digest(player):
    """The digest given between two ticks is what the log gives for the second.

    The log has a line for every hundredth tick, so the answer that counts is the
    one at the tick before. A slow machine can pass it; the next one is taken then.
    """
    client = player.client
    refused = client.request("match", state_hash="yes")
    expect("a state_hash that is neither true nor false", refused["error"]["code"], "bad_request")
    expect("a digest not asked for", "state_hash" in client.ask("match"), False)
    deadline = time.monotonic() + TIMEOUT
    while (match := client.ask("match", state_hash=True))["tick"] % REPORTED != REPORTED - 1:
        if time.monotonic() > deadline:
            raise Failure(f"no answer came just before a reported tick: {match}")
    reported = match["tick"] + 1
    player.until("reported tick", lambda shown: shown["tick"] > reported)
    line = f"Tick {reported}: state "
    while True:
        player.game.take_output()
        told = [text for text in player.game.lines if text.startswith(line)]
        if told:
            break
        if time.monotonic() > deadline:
            raise Failure(f"the log has no line for tick {reported}")
        time.sleep(0.05)
    expect(f"the digest before tick {reported}", match["state_hash"], told[-1][len(line):][:8])


def expect(what, found, wanted):
    if found != wanted:
        raise Failure(f"{what}: {found!r}, not {wanted!r}")


def connect(game):
    endpoint = game.endpoint()
    client = Client(endpoint["address"])
    hello = client.ask("hello", versions=[1], client="check", token=endpoint["token"])
    client.canvas = hello["canvas"]
    client.ask("subscribe", events="all")
    return client


def pictured(client, **fields):
    """What the answer says of the window's next picture, and its pixels."""
    client.next_id += 1
    client.send_raw(automation.encode({"id": client.next_id, "op": "frame", "format": "rgb", **fields}))
    answer, pixels = client.read_frame()
    if not answer.get("ok"):
        raise Failure(f"frame was refused: {answer}")
    return answer["image"], pixels


def presented(client):
    """The size and the pixels of the window's next picture."""
    image, pixels = pictured(client)
    return (image["width"], image["height"]), pixels


def refused_without_window(args, scratch):
    run = subprocess.run(
        [*automation.RUNNER, str(args.native), "--game", "kingdoms", "--game-dir", args.kingdoms_dir,
         "--skip-intro", "--mute", "--preferences-file", str(scratch / "refused.conf"),
         "--headless-check", "--fark", "--fark-file", str(scratch / "refused.json")],
        cwd=scratch, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=TIMEOUT)
    expect("exit status with --headless-check", run.returncode, 2)
    if "--fark cannot be used with --headless-check" not in run.stdout:
        raise Failure(f"--headless-check was not refused: {run.stdout[-500:]}")


def defeat(player):
    client = player.client
    menu = player.reach("mainmenu1", [])
    expect("camera on the menu", menu["camera"], None)
    names = {control["name"] for control in client.ask("controls")["controls"]}
    wanted = {"PlayComputer", "PlayStory", "PlayPlayer", "Credits", "Options", "Exit", "oa.button"}
    if missing := wanted - names:
        raise Failure(f"the main menu does not list {missing}: {names}")
    size, resting = presented(client)
    expect("the picture's size", (size, len(resting)), ((640, 480), 640 * 480 * 3))

    player.press("PlayComputer")
    player.reach("battlemenusingle")
    if presented(client)[1] == resting:
        raise Failure("the battle room's picture is the main menu's")
    room = client.ask("controls")["controls"]
    expect("the seats' names", [c["text"] for c in room if c["name"] == "PlayerName"][:3:2],
           ["Player", "Empty"])
    player.press("Play")
    player.reach("battle")
    match = client.ask("match")
    expect("the match", (match["in_match"], match["game_over"], match["local_player"]),
           (True, False, 0))
    expect("the seats", [(seat["slot"], seat["status"], seat["units_created"])
                         for seat in match["players"]], [(0, "local", 1), (1, "computer", 1)])
    # Nothing is sent meanwhile but the questions.
    first, began = client.ask("match")["tick"], time.monotonic()
    player.until("second of battle", lambda shown: shown["tick"] >= first + TICKS_A_SECOND)
    seconds = time.monotonic() - began
    if seconds < 0.8:
        raise Failure(f"a second of battle took {seconds:.2f} s")
    same_digest(player)

    player.key(F1)
    player.reach("battle", ["f2menu"])
    stopped = player.screen()["tick"]
    time.sleep(0.5)
    expect("the tick under the battle's menu", player.screen()["tick"], stopped)
    player.press("Resume")
    player.reach("battle", [])

    player.key(CTRL, A)
    player.key(CTRL, D)
    player.reach("defeat")
    match = client.ask("match")
    expect("the result", (match["game_over"], match["outcome"], match["players"][0]["losses"]),
           (True, "defeat", 1))
    player.press("Proceed")
    player.reach("battlemenusingle")
    player.press("Previous")
    player.reach("mainmenu1", [])
    expect("a match after the battle", client.ask("match")["in_match"], False)
    expect("the screens", [event["name"] for event in client.heard("screen")],
           ["mainmenu1", "battlemenusingle", "battle", "defeat", "battlemenusingle", "mainmenu1"])
    expect("the match's events", client.heard("match"), [{"change": "started"}, {"change": "ended"}])
    expect("the result's event", client.heard("game_over"), [{"outcome": "defeat", "winner": None}])


def play_mission(player, lose=False):
    """Plays the mission from its aims to its result, and returns that screen's name."""
    client = player.client
    player.reach("battle", ["briefing"])
    expect("the tick under the aims", player.screen()["tick"], 0)
    player.key(ENTER)
    opening = player.reach("battle", [])["camera"]
    if lose:
        # Emen can only be selected once the first tick is played, and he must
        # die with the others.
        player.until("second of battle", lambda shown: shown["tick"] >= TICKS_A_SECOND)
        player.key(CTRL, A)
        player.key(CTRL, D)
        return player.until("defeat", lambda shown: shown["screen"] != "battle")["screen"]
    while client.ask("match")["speed"] < 20:
        player.key(FASTER)
    for box in SOLDIERS:
        player.drag(*box)
        player.send_to(CROSSING)
        player.look_at(opening["x"], opening["y"])
    player.until("head start", lambda shown: shown["tick"] >= HEAD_START)
    player.click(*MESSENGER)
    player.until("messenger", lambda _: MESSENGER_NAME in [
        c["text"] for c in client.ask("controls")["controls"] if c["name"] == "UnitText"])
    player.send_to(GOAL)
    return player.until("result", lambda shown: shown["screen"] != "battle", 2 * TIMEOUT)["screen"]


def victory(player):
    client = player.client
    player.reach("mainmenu1", [])
    player.press("PlayStory")
    # The film is on screen while the endpoint answers, and a key ends it.
    player.reach("movie")
    player.key(ESCAPE)
    player.reach("playerdialogue")
    player.press("PlayerEditName")
    player.key(SHIFT, W)
    for letter in (A, L, K):
        player.key(letter)
    player.press("OK")
    player.reach("bod")
    player.press("Play")
    player.skip_film("bod")
    result, lost = play_mission(player, lose=True), 0
    while result == "defeat" and lost < TRIES:
        lost += 1
        # Proceed starts a lost mission again, film and all.
        player.press("Proceed")
        player.skip_film("defeat")
        result = play_mission(player)
    expect("the result's screen", result, "victoryara")
    expect("the matches' events", client.heard("match"),
           [{"change": "started"}, {"change": "ended"}] * lost + [{"change": "started"}])
    match = client.ask("match")
    expect("the result", (match["game_over"], match["outcome"]), (True, "victory"))
    expect("the results' events", client.heard("game_over"),
           [{"outcome": "defeat", "winner": None}] * lost
           + [{"outcome": "victory", "winner": match["players"][0]["name"]}])
    player.press("MainMenu")
    player.reach("mainmenu1", [])


def scaled(player):
    client = player.client
    player.reach("mainmenu1", [])
    left, top, width, height = client.canvas["rect"]
    expect("the picture's place in the window", (left, top, width, height), (160, 0, 960, 720))
    whole, pixels = pictured(client)
    expect("the frame's size and place", (whole["width"], whole["height"], whole["window_rect"]),
           (width, height, [left, top, width, height]))
    for region in ([0, 0, 640, 480], [320, 240, 320, 240]):
        image, part = pictured(client, region=region, space="game")
        x, y, across, down = (value * 3 // 2 for value in region)
        expect(f"the size of {region}", (image["width"], image["height"]), (across, down))
        rows = (pixels[((y + row) * width + x) * 3:][:across * 3] for row in range(down))
        if part != b"".join(rows):
            raise Failure(f"{region} is not that part of the picture")


def listed(client):
    return {control["name"]: control for control in client.ask("controls")["controls"]}


def check_focus(player):
    """Walks the main menu's two buttons, then opens Settings with the focused one."""
    client = player.client
    library, settings = "oa.button", "oa.settings-button"
    said = {name: {"name": name, "label": listed(client)[name]["text"], "role": "button"}
            for name in (library, settings)}

    def point(name):
        at = hits.centre(listed(client)[name]) if name else hits.AWAY
        hits.send(client, [hits.at_window("pointer_move", at)], f"pointing at {name}")

    expect("the focus of a menu that opens", player.screen()["focused"], None)
    steps = [("Tab", lambda: player.key(TAB), library), ("Tab again", lambda: player.key(TAB), settings),
             ("Left", lambda: player.key(LEFT), library),
             ("the pointer off the buttons", lambda: point(None), None),
             ("the pointer on Settings", lambda: point(settings), settings),
             ("the pointer on the Library", lambda: point(library), library),
             ("the gamepad", lambda: player.tap("right"), settings)]
    for what, act, name in steps:
        before = len(client.heard("focus"))
        act()
        player.until(f"focus on {name} after {what}", lambda shown: shown["focused"] == name)
        focused = [control for control, shown in listed(client).items() if shown["focused"]]
        expect(f"the controls focused after {what}", focused, [name] if name else [])
        expect(f"the focus told after {what}", client.heard("focus")[before:],
               [said[name] if name else {"name": None, "label": "", "role": ""}])
    player.key(ENTER)
    player.until("Settings", lambda shown: shown["dialogs"] == ["oa.settings"])


def check_places(client):
    """Press each button at its reported centre, keeping its columns as it scrolls into view."""
    out_of_view = 0
    for section, buttons in (("game-content", ("content-check.check-again", "content-copy.copy-again",
                                               "content-open.open-folder")),
                             ("games", ("games.keys.change",)),
                             ("system", ("first-run", "user-folder.mods"))):
        hits.show_section(client, f"oa.settings.nav.{section}")
        hits.show_focus(client, hits.SETTINGS)
        top = listed(client)
        for suffix in buttons:
            name = hits.SETTINGS + suffix
            first = top[name]
            button = hits.bring_into_view(client, name)
            owner = name.rpartition(".")[0] if hits.is_part(button, top) else name
            failure = hits.press_answers(client, button, owner)
            hits.send(client, [], f"releasing away from {name}")
            if failure:
                raise Failure(failure)
            if not first["visible"]:
                out_of_view += 1
                expect(f"{name}'s columns", first["window_rect"][::2], button["window_rect"][::2])
    return out_of_view


def check_preferences(player):
    """Changes a setting both games share and one of Kingdoms' own, and asks for them.

    The shared one was stored as off before the game started."""
    client = player.client
    shared, own = "open-annihilation.vertical-sync", "InterfaceOptions\\UseLeftClickIface"

    def answered():
        return client.ask("prefs", names=[shared, own])["values"]

    for on in (True, False):
        for section, row, value in (("graphics", "vertical-sync", on),
                                    ("controls", "left-click-orders", not on)):
            hits.show_section(client, f"oa.settings.nav.{section}")
            half = hits.bring_into_view(client, f"oa.settings.{row}." + ("on" if value else "off"))
            if not half["checked"]:
                hits.click(client, half)
        hits.click_named(client, "oa.settings.ok")
        player.until("menu", lambda shown: shown["dialogs"] == [])
        stored = player.game.preferences.read_text(encoding="utf-8")
        values = answered()
        expect("the shared setting's value", values.get(shared), "1" if on else "0")
        expect("Kingdoms' own setting's value", values.get(own), "0" if on else "1")
        for name, value in values.items():
            line = '"{}" "{}"'.format(name.replace("\\", "\\\\"), value)
            expect(f"{line} is stored", line in stored, True)
        if on:
            hits.open_settings(client)


def check_mirrored_sections(player, first, previous, following):
    """From the first section, the left-handed right shoulder wraps to the last."""
    for action, target in (("rb", previous), ("lb", first), ("lb", following), ("rb", first),
                           ((CTRL, TAB), following), ((CTRL, SHIFT, TAB), first)):
        if isinstance(action, str):
            player.tap(action)
        else:
            player.key(*action)
        screen = player.screen()
        expect(f"visible focus after {action}", (screen["focused"], screen["focus_shown"]),
               (target, True))
        tab = listed(player.client)[target]
        expect(f"section after {action}", (tab["checked"], tab["visible"]), (True, True))


def own(player):
    player.reach("mainmenu1", [])
    check_focus(player)
    hits.show_section(player.client, "oa.settings.nav.controller")
    handed = hits.bring_into_view(player.client, "oa.settings.pad-left-handed.on")
    expect("Left-handed is on", handed["checked"], True)
    hits.show_section(player.client, "oa.settings.nav.controls")
    check_mirrored_sections(player, "oa.settings.nav.controls", "oa.settings.nav.mods",
                            "oa.settings.nav.accessibility")
    hits.click_named(player.client, "oa.settings.key-layout.edit")
    check_mirrored_sections(player, "oa.key-editor.view.list", "oa.key-editor.view.mouse",
                            "oa.key-editor.view.keyboard")
    player.key(ESCAPE)
    out_of_view = check_places(player.client)
    if player.client.canvas["rect"][3] == 480:
        if not out_of_view:
            raise Failure("no button was out of view at 640x480")
        expect("Graphics needs scrolling back from System",
               listed(player.client)["oa.settings.nav.graphics"]["visible"], False)
    check_preferences(player)
    hits.click_named(player.client, "oa.button")
    check_mirrored_sections(player, "oa.library.tab.games", "oa.library.tab.registries",
                            "oa.library.tab.active")
    player.key(ESCAPE)


def check_downloads(player):
    """Empty counts the Library's downloads, removes them and leaves other files alone."""
    folder = player.game.preferences.parent / "data" / "content" / "downloads"
    folder.mkdir(parents=True, exist_ok=True)
    packages = [folder / f"kept.{kind}" for kind in ("oamut", "oabrain", "oakeys", "oagfx")]
    for package in packages:
        package.write_bytes(b"package")
    other = folder / "notes.part"
    other.write_bytes(b"notes")

    client = player.client
    hits.open_settings(client)
    hits.show_section(client, "oa.settings.nav.downloads")
    name = "oa.settings.downloaded-files.empty"
    empty = hits.bring_into_view(client, name)
    expect("Empty with downloads", empty["enabled"], True)
    hits.click(client, empty)
    expect("Empty after removal", listed(client)[name]["enabled"], False)
    hits.close_settings(client)
    expect("downloads left after Cancel", [p.name for p in packages if p.exists()], [])
    expect("unrelated file", other.read_bytes(), b"notes")


def switch(player):
    client = player.client
    player.reach("main_menu", [])
    check_downloads(player)
    # The Library's buttons are placed in the window, which here is the canvas.
    player.press("oa.button")
    player.until("the Library", lambda shown: shown["dialogs"] == ["oa.library"])
    player.press("oa.library.games.kingdoms.play")
    player.press("oa.game-switch.cancel")
    expect("Cancel stays on Games", listed(client)["oa.library.tab.games"]["checked"], True)
    player.press("oa.library.games.kingdoms.play")
    player.press("oa.game-switch.play")
    player.reach("mainmenu1", [])
    names = {control["name"] for control in client.ask("controls")["controls"]}
    if "PlayComputer" not in names:
        raise Failure(f"Kingdoms' menu was not listed: {names}")
    check_downloads(player)
    heard = [(event["name"], event["previous"]) for event in client.heard("screen")]
    expect("the screens", heard, [("main_menu", None), ("mainmenu1", None)])


def field_edges(resolution):
    """The playfield's right edge and the strip's top, in window pixels.

    Kingdoms keeps 128 columns and 48 rows for the side panel and the footer.
    """
    width, height = (int(part) for part in resolution.split("x"))
    return width - 128, height - 48


def check_replay_field(client, right, foot, when):
    """No replay control crosses the field, and the bar meets its right and foot."""
    controls = client.ask("controls")["controls"]
    bar = None
    for control in controls:
        name = control["name"]
        if not name.startswith("oa.replay-viewer."):
            continue
        rect = control["window_rect"]
        edge, bottom = rect[0] + rect[2], rect[1] + rect[3]
        if edge > right or bottom > foot:
            raise Failure(f"{name} leaves the field {when}: {rect} past {right},{foot}")
        if name == "oa.replay-viewer.bar":
            bar = rect
    if bar is None:
        raise Failure(f"the bar is not listed {when}")
    if bar[0] + bar[2] != right or bar[1] + bar[3] != foot:
        raise Failure(f"the bar does not meet the field {when}: {bar} vs {right},{foot}")


def check_player_colours(client):
    """Each player's row carries its own colour."""
    rows = [control for control in client.ask("controls")["controls"]
            if control["name"].startswith("oa.replay-viewer.player.")]
    if len(rows) < 2:
        raise Failure(f"too few player rows: {len(rows)}")
    colours = [control.get("description", "") for control in rows]
    if "" in colours or len(set(colours)) != len(rows):
        raise Failure(f"player colours are not distinct: {colours}")


def settle_camera(player):
    """The view once it has stopped moving, after the opening has had time to aim."""
    same = None
    stable = 0
    deadline = time.monotonic() + 20
    last = None
    while time.monotonic() < deadline:
        last = player.screen()
        camera = last.get("camera")
        if last["tick"] >= 30 and camera is not None and camera == same:
            stable += 1
            if stable >= 8:
                return camera
        else:
            same = camera
            stable = 0
        time.sleep(0.05)
    raise Failure(f"the view did not settle: {last}")


def nudged_camera(player):
    """One arrow, whichever moves the view, and the place it moved to."""
    for code in (RIGHT, LEFT, DOWN, UP):
        before = player.screen()["camera"]
        player.key(code)
        deadline = time.monotonic() + 2
        while time.monotonic() < deadline:
            camera = player.screen()["camera"]
            if camera != before:
                return camera
            time.sleep(0.05)
    raise Failure(f"the arrows did not move the view: {player.screen()['camera']}")


def check_jump_keeps_view(player, settled):
    """A jump back keeps the view the arrows moved to, not the opening place."""
    moved = nudged_camera(player)
    if moved == settled:
        raise Failure(f"the nudge stayed on the opening view: {moved}")
    tick = player.screen()["tick"]
    player.key(13)  # J, back ten seconds
    player.until(
        "the view after a jump back",
        lambda view: view["tick"] != tick and view.get("camera") == moved and
        view.get("camera") != settled,
    )


def viewer(player, native, resolution):
    """Watch from Replays, operate the bar and compare the end with a straight play."""
    client = player.client
    right, foot = field_edges(resolution)
    player.reach("mainmenu1", [])
    hits.click_named(client, "oa.button")
    hits.click_named(client, "oa.library.tab.replays")

    def watch():
        player.until("recording", lambda _: "oa.library.row.replay.1" in listed(client) or
                     "oa.library.action.watch" in listed(client))
        if "oa.library.action.watch" not in listed(client):
            hits.click_named(client, "oa.library.details")
        hits.click_named(client, "oa.library.action.watch")

    watch()
    player.reach("battle")
    prefix = "oa.replay-viewer."

    def press(name):
        hits.click_named(client, prefix + name)

    def control(name):
        return listed(client)[prefix + name]

    player.key(5)  # B pins the bar
    check_replay_field(client, right, foot, "while the bar is pinned")
    check_player_colours(client)
    settled = settle_camera(player)
    check_jump_keeps_view(player, settled)
    player.key(TAB)
    player.key(SHIFT, TAB)
    expect("Shift+Tab", control("leave")["focused"], True)
    player.key(TAB)
    expect("Tab", control("back")["focused"], True)
    player.key(TAB)
    player.key(ENTER)
    expect("paused", control("play")["text"], "Play")
    held = player.screen()["tick"]
    player.key(22)  # S steps once
    player.until("one tick", lambda view: view["tick"] == held + 1)
    for speed, word in ((500, "½×"), (1000, "1×"), (2000, "2×"),
                        (4000, "4×"), (8000, "8×"), (16000, "16×")):
        press("speed")
        expect("speed choice", control(f"speed-{speed}")["text"], word)
        press(f"speed-{speed}")
        expect("speed", control("speed")["text"], word)
    press("play")
    player.until("playing", lambda view: view["tick"] > held + 1)
    press("play")
    at = player.screen()["tick"]
    press("forward")
    player.until("forward", lambda view: view["tick"] == at + 300)
    press("back")
    player.until("back", lambda view: view["tick"] == at)
    player.key(SHIFT, 15)  # Shift+L
    player.until("a minute forward", lambda view: view["tick"] == at + 1800)
    player.key(SHIFT, 13)  # Shift+J
    player.until("a minute back", lambda view: view["tick"] == at)
    press("keys")
    if not control("keys-card")["text"]:
        raise Failure("no shortcuts")
    press("keys")
    press("chat")
    expect("hidden chat", control("chat")["pressed"], False)
    press("chat")
    expect("shown chat", control("chat")["pressed"], True)
    whole = control("view")["text"]
    player.key(CTRL, TAB)
    first = control("view")["text"]
    if first == whole:
        raise Failure("Ctrl+Tab stayed on the whole view")
    player.key(CTRL, SHIFT, TAB)
    expect("previous view", control("view")["text"], whole)
    player.key(CTRL, TAB)
    player.key(20)  # Q
    expect("whole view", control("view")["text"], whole)
    row = control("player.1")
    if first not in row["text"] or " / " not in row["text"]:
        raise Failure(f"missing player figures: {row}")
    point = hits.centre(row)
    hits.send(client, [hits.at_window(kind, point, button="left", clicks=2)
                       for kind in ("button_down", "button_up")], "double-click figures")
    expect("player figures", control("view")["text"], first)
    for row in (1, 2, 0):
        press("view")
        label = control(f"view-item.{row}")["text"]
        press(f"view-item.{row}")
        expect("view", control("view")["text"], label)
    press("leave")
    player.until("playback menu", lambda _: "Resume" in listed(client))
    player.press("Resume")
    player.reach("battle")
    player.key(CTRL, 74)  # Home
    player.until("start", lambda view: view["tick"] == 0)
    player.key(15)  # L
    player.until("ten seconds", lambda view: view["tick"] == 300)
    player.key(13)  # J
    player.until("ten seconds back", lambda view: view["tick"] == 0)
    def jumping():
        """The speed button says Skip while a jump is still running through the recording."""
        speed = listed(client).get(prefix + "speed")
        return speed is not None and speed["text"] == "Skip"

    def after_jump(what, met):
        """The screen once a jump has ended: not still skipping, and the same tick several times."""
        previous = None
        stable = 0
        deadline = time.monotonic() + TIMEOUT
        last = None
        while time.monotonic() < deadline:
            last = player.screen()
            tick = last["tick"]
            if not jumping() and met(last) and tick == previous:
                stable += 1
                if stable >= 4:
                    return last
            else:
                stable = 0
            previous = None if jumping() else tick
            time.sleep(0.05)
        raise Failure(f"no {what} once the jump ended within {TIMEOUT:.0f} s: {last}")

    press("timeline")
    middle = after_jump("middle", lambda view: view["tick"] > 2000)["tick"]
    line = control("timeline")
    held_at = hits.centre(line)
    earlier = (line["window_rect"][0] + line["window_rect"][2] // 10, held_at[1])
    hits.send(client, [hits.at_window("button_down", held_at, button="left"),
                       hits.at_window("pointer_move", earlier)], "drag the timeline back")
    time.sleep(0.5)
    expect("the battle while the handle is held", player.screen()["tick"], middle)
    hits.send(client, [hits.at_window("button_up", earlier, button="left")], "let the timeline go")
    after_jump("the place it was let go", lambda view: 0 < view["tick"] < middle // 2)
    player.key(CTRL, 77)  # End
    after_jump("end card", lambda _: prefix + "watch-again" in listed(client))
    check_replay_field(client, right, foot, "on the end card")
    last = player.screen()["tick"]
    final = client.ask("match", state_hash=True)
    digest = final["unit_digest"]
    source = player.game.preferences.parent / "player" / "Recordings" / "default" / "watch.tkd"
    plain = subprocess.run([*automation.RUNNER, str(native),
                           "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
                           "--skip-intro", "--mute", "--headless-check", "--play-demo", str(source),
                           "--preferences-file", str(player.game.preferences), "--match-ticks", str(last)],
                           check=True, capture_output=True, text=True, timeout=120)
    if digest not in plain.stdout:
        raise Failure(f"different final units: {digest} vs {plain.stdout[-1200:]}")
    print("controlled and straight playback:", digest)
    press("watch-again")
    player.until("restart", lambda view: view["tick"] < 1000)
    player.key(CTRL, 77)
    after_jump("end after restart", lambda _: prefix + "watch-again" in listed(client))
    expect("end state after restart", client.ask("match", state_hash=True)["state_hash"],
           final["state_hash"])
    print("end state:", final["state_hash"])
    press("library")
    player.until("Replays", lambda _: "oa.library.tab.replays" in listed(client))
    expect("back on Replays", listed(client)["oa.library.tab.replays"]["checked"], True)
    watch()
    player.reach("battle")
    player.key(CTRL, 77)
    press("export")
    player.until("export dialog", lambda _: "oa.library.export.export" in listed(client))


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("part", choices=("defeat", "victory", "scaled", "own", "switch", "viewer"))
    parser.add_argument("--recording", choices=("tkd", "cgr1"))
    parser.add_argument("--native", required=True, type=Path)
    parser.add_argument("--resolution", help="the window's size, for own")
    parser.add_argument("--totala-dir", help="Total Annihilation's folder, for switch")
    args = parser.parse_args()
    args.kingdoms_dir = os.environ["OA_KINGDOMS_GAME_DIR"]
    with tempfile.TemporaryDirectory(prefix="oa-fark-") as folder:
        scratch = Path(folder)
        if args.part == "viewer":
            folder = scratch / "player" / "Recordings" / "default"
            folder.mkdir(parents=True)
            source = Path(__file__).parent / "data" / "original-hosts-game.tkd"
            if args.recording == "cgr1":
                source = Path(os.environ["OA_KINGDOMS_CORPUS_DIR"]) / "relay" / "513a65dedcef72" / "513a65dedcef72-steve-out.rec.zst"
            shutil.copyfile(source, folder / ("watch." + args.recording))
        if args.part == "defeat":
            refused_without_window(args, scratch)
        if args.part == "switch":
            game = automation.Game(args.native, args.totala_dir, scratch, ["--resolution", "640x480"])
        else:
            game = automation.Game(
                args.native, args.kingdoms_dir, scratch,
                ["--game", "kingdoms", "--user-folder", str(scratch / "player"),
                 *(["--resolution", "1280x720"] if args.part == "scaled" else []),
                 *(["--resolution", args.resolution] if args.resolution else [])], keeps_data=False,
                stored=('"open-annihilation.vertical-sync" "0"\n'
                        '"open-annihilation.pad-left-handed" "1"\n') if args.part == "own" else "")
        client = None
        try:
            client = connect(game)
            player = Player(client, game)
            {"defeat": defeat, "victory": victory, "scaled": scaled,
             "own": own, "switch": switch,
             "viewer": lambda user: viewer(user, args.native, args.resolution)}[args.part](player)
            if args.part == "defeat":
                exit_button = automation.find_control(client, "Exit")["rect"]
                x, y = exit_button[0] + exit_button[2] // 2, exit_button[1] + exit_button[3] // 2
                client.send_raw(automation.encode({
                    "id": client.next_id + 1, "op": "input", "events": automation.click_events(x, y)}))
            else:
                client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
            game.wait_end()
        except Exception:
            game.take_output()
            print("\n".join(game.lines[-40:]), file=sys.stderr)
            raise
        finally:
            if client is not None:
                client.close()
            game.stop()
    print(f"kingdoms fark {args.part}: ok")


if __name__ == "__main__":
    main()
