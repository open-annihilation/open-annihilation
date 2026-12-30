#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The in-game menu's and the order buttons' keys.

The game runs on the dummy SDL drivers, started with --mcp and a stepped
clock, in a 640x480 window. Two launches each write their own preferences.

The first uses the default keys. On the battlefield a held Right pans the
camera. In the in-game menu Tab and Shift+Tab walk, Down moves the ring,
Enter with the ring hidden resumes, and Escape resumes. On Options, Right
steps the sound slider and the stepped value is still there when the page
opens again.

The second installs a layout that binds next to F7, previous to Shift+F7
and the panel focus to Shift+F12, and keeps pan-down on Down and on S. A
mod offers the team menu in this solo game. Tab opens and closes that menu
on the battlefield and over the in-game menu, and does not walk the menu.
Closing it resumes the match. F7 walks the menu and the order buttons. With
the ring showing, a held Down
moves the ring and leaves the camera where it is, and a held S still pans.
Enter presses and hides the ring. Escape leaves only once the ring shows.
Shift+F12 enters and leaves.

Update checks stay off, so the game does not contact a catalogue.
"""

from pathlib import Path
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src/totala/app/mcp/tests"))
import native_offline  # noqa: E402
import mcp_client  # noqa: E402
from mcp_client import (  # noqa: E402
    Failure, leaves, press, require, sample_names, tree_of, wait_for, wait_screen)

LAYOUT_TEXT = """oakeys: 1
id: rebound
name: "Rebound"
version: "1.0"
author: {name: "Open Annihilation"}
tags: [grid]
base: oa-default
bindings:
  ui.hud-focus: ["Shift+F12"]
  ui.menu-focus-next: ["F7"]
  ui.menu-focus-previous: ["Shift+F7"]
  camera.pan-down: ["Down", "S"]
"""

PROFILE_TEXT = """oamod: 1
id: team-menu
name: Team menu
version: "1.0"
requires: {base: ta-3.1c, catalogue: 1}
author: {name: "Open Annihilation"}
packaging: {revision: 1, date: 2026-11-08, packager: Open Annihilation}
hacks:
  teams.alliance-menu-all-game-types: true
"""


def select_unit(client):
    """Selects the player's first unit, the commander."""
    units = client.tool("units.list", {"owner": "me"}).get("units") or []
    require(units, "the player has no unit")
    chosen = units[0].get("id")
    selected = client.tool("units.select", {"units": [chosen]})
    require(chosen in (selected.get("selected") or []), f"unit {chosen} is not selected: {selected}")


def visible(tree, name):
    """A shown control of that name, a focused one first."""
    folded = name.casefold()
    found = None
    for leaf in leaves(tree):
        if str(leaf.get("name") or "").casefold() != folded or leaf.get("hidden"):
            continue
        if leaf.get("focused"):
            return leaf
        if found is None:
            found = leaf
    return found


def focus_of(client):
    """The control ui.screen names, and whether its ring is drawn."""
    body = client.tool("ui.screen")
    focused = body.get("focused")
    if isinstance(focused, dict):
        focused = focused.get("name")
    return focused, bool(body.get("focus_shown"))


def camera_of(client):
    """The battlefield camera's map pixel, or a failure when the match has none."""
    body = client.tool("ui.screen")
    camera = body.get("camera")
    require(isinstance(camera, dict), f"the screen has no camera: {body.get('screen')}")
    return int(camera.get("x") or 0), int(camera.get("y") or 0)


def click_named(client, wanted):
    """Clicks the control by the name the menus use.

    A menu's tree can list that name as hidden while the click still reaches
    it, which is how the main menu's SINGLE starts a skirmish.
    """
    client.call("ui.click", {"name": wanted})


def settle_focus(client, predicate, label):
    """Polls the focus until predicate accepts it. Frames keep drawing."""
    last = None
    for _ in range(30):
        last = focus_of(client)
        if predicate(last):
            return last
        time.sleep(0.05)
    raise Failure(f"{label}: focus is {last[0]!r}, ring {last[1]}")


def hold(client, chord):
    """Holds a chord across ten stepped frames, then releases it."""
    client.call("ui.key", {"chord": chord, "phase": "press"})
    for _ in range(10):
        client.call("clock.step", {"ticks": 3})
        time.sleep(0.05)
    client.call("ui.key", {"chord": chord, "phase": "release"})
    client.call("clock.step", {"ticks": 1})


def center_pointer(client):
    """Parks the pointer away from the edges, so only a held key can pan."""
    client.call("ui.pointer", {"x": 320, "y": 240, "space": "window"})


def start_skirmish(client):
    """Starts the solo skirmish from the main menu and lets the clock step."""
    wait_screen(client, "main_menu")
    click_named(client, "SINGLE")
    wait_screen(client, "single_player")
    click_named(client, "Skirmish")
    wait_screen(client, "skirmish")
    click_named(client, "Start")
    wait_screen(client, "match", wait_ms=90000)
    client.call("clock.step", {"ticks": 30})
    center_pointer(client)


def open_menu(client):
    """Opens the in-game menu. The ring is hidden and a stop is focused."""
    press(client, "F2")
    wait_for(client, screen="match", control="OK")
    return settle_focus(client, lambda item: item[0] and not item[1], "the menu at open")


def menu_gone(client):
    """True when the in-game menu and the options page are both gone."""
    tree = tree_of(client)
    return visible(tree, "LOADGAME") is None and visible(tree, "PREV") is None


def leave_menus(client):
    """Escape leaves the options page and the in-game menu."""
    for _ in range(4):
        if menu_gone(client):
            return
        press(client, "Escape")
        wait_screen(client, "match")
    require(menu_gone(client), "the in-game menu stayed open")


def tab_until(client, name, limit=40):
    """Tabs until that control is the shown focus, and returns it."""
    folded = name.casefold()
    for _ in range(limit):
        tree = tree_of(client)
        leaf = visible(tree, name)
        focused, _shown = focus_of(client)
        if leaf is not None and leaf.get("focused") and str(focused or "").casefold() == folded:
            return leaf
        press(client, "Tab")
        wait_screen(client, "match")
    tree = tree_of(client)
    raise Failure(f"Tab did not reach {name}; controls: {sample_names(tree)}")


def slider_value(client, name):
    """The integer value of a shown slider."""
    leaf = visible(tree_of(client), name)
    require(leaf is not None and "value" in leaf, f"{name} has no value: {leaf}")
    return int(leaf["value"])


def check_default_keys(client):
    """Tab, the arrows, Enter, Escape, a saved slider step, and a pan."""
    start_skirmish(client)
    before = camera_of(client)
    hold(client, "Right")
    after = camera_of(client)
    require(
        abs(after[0] - before[0]) > 100,
        f"a held Right did not pan (camera {before} then {after})",
    )

    opened, _shown = open_menu(client)
    press(client, "Tab")
    focused, shown = settle_focus(
        client, lambda item: item[0] == "LOADGAME" and item[1], "Tab in the in-game menu"
    )
    require(focused == "LOADGAME" and shown, f"Tab landed on {focused!r}, ring {shown}")
    press(client, "Shift+Tab")
    focused, shown = settle_focus(
        client,
        lambda item: item[0] == opened and item[1],
        "Shift+Tab in the in-game menu",
    )
    require(focused == opened and shown, f"Shift+Tab landed on {focused!r}, ring {shown}")
    press(client, "Down")
    moved, shown = settle_focus(
        client, lambda item: item[0] not in (None, opened) and item[1], "Down in the in-game menu"
    )
    require(moved != opened and shown, f"Down stayed on {moved!r}, ring {shown}")
    menu_camera = camera_of(client)
    require(
        menu_camera == after,
        f"Down in the menu moved the camera from {after} to {menu_camera}",
    )
    leave_menus(client)

    open_menu(client)
    press(client, "Enter")
    for _ in range(20):
        if menu_gone(client):
            break
        time.sleep(0.05)
    require(menu_gone(client), "Enter with the ring hidden did not resume")

    open_menu(client)
    press(client, "Escape")
    for _ in range(20):
        if menu_gone(client):
            break
        time.sleep(0.05)
    require(menu_gone(client), "Escape did not resume")

    open_menu(client)
    press(client, "O")
    wait_for(client, screen="match", control="PREV")
    if visible(tree_of(client), "FXVOL") is None:
        click_named(client, "SOUND")
        wait_for(client, screen="match", control="FXVOL")
    tab_until(client, "FXVOL")
    _focused, shown = focus_of(client)
    require(shown, "the sound slider's ring is hidden")
    started = slider_value(client, "FXVOL")
    press(client, "Right")
    time.sleep(0.1)
    stepped = slider_value(client, "FXVOL")
    if stepped == started:
        press(client, "Left")
        time.sleep(0.1)
        stepped = slider_value(client, "FXVOL")
    require(stepped != started, f"the sound slider stayed at {started}")
    leave_menus(client)
    open_menu(client)
    press(client, "O")
    wait_for(client, screen="match", control="PREV")
    if visible(tree_of(client), "FXVOL") is None:
        click_named(client, "SOUND")
        wait_for(client, screen="match", control="FXVOL")
    kept = slider_value(client, "FXVOL")
    require(kept == stepped, f"the sound slider returned to {kept}, not {stepped}")
    leave_menus(client)


def allies_open(client):
    """True when the team menu's Allies control is shown."""
    return visible(tree_of(client), "ALLIES") is not None


def wait_allies(client, want, label):
    """Waits until the team menu's Allies button is shown, or gone."""
    for _ in range(30):
        if allies_open(client) == want:
            return
        time.sleep(0.05)
    tree = tree_of(client)
    state = "open" if want else "closed"
    raise Failure(f"{label}: the team menu stayed {state}; controls: {sample_names(tree)}")


def open_and_close_team_menu(client, where):
    """Tab opens the team menu and the next Tab closes it."""
    press(client, "Tab")
    wait_allies(client, True, f"Tab {where}")
    press(client, "Tab")
    wait_allies(client, False, f"the second Tab {where}")


def check_rebound_keys(client):
    """A rebound layout, the team menu's Tab, and a pan that is not an arrow."""
    start_skirmish(client)
    open_and_close_team_menu(client, "on the battlefield")
    client.call("clock.step", {"ticks": 5})

    opened, shown = open_menu(client)
    require(not shown, f"the menu opened with the ring on {opened!r}")
    press(client, "Tab")
    wait_allies(client, True, "Tab over the in-game menu")
    focused, _shown = focus_of(client)
    require(focused != "LOADGAME", f"Tab walked the in-game menu to {focused!r}")
    press(client, "Tab")
    wait_allies(client, False, "the second Tab over the in-game menu")
    # Closing the team menu resumes the match, as it does from the battlefield.
    for _ in range(30):
        if menu_gone(client):
            break
        time.sleep(0.05)
    require(menu_gone(client), "closing the team menu left the in-game menu open")
    client.call("clock.step", {"ticks": 5})

    opened, shown = open_menu(client)
    require(not shown, f"the menu opened again with the ring on {opened!r}")
    press(client, "F7")
    focused, shown = settle_focus(
        client, lambda item: item[0] not in (None, opened) and item[1], "F7 in the in-game menu"
    )
    require(focused != opened and shown, f"F7 landed on {focused!r}, ring {shown}")
    walked = focused
    press(client, "Shift+F7")
    focused, shown = settle_focus(
        client, lambda item: item[0] == opened and item[1], "Shift+F7 in the in-game menu"
    )
    require(focused == opened and shown, f"Shift+F7 landed on {focused!r}, ring {shown}")
    press(client, "Tab")
    wait_allies(client, True, "Tab after the rebound walk")
    focused, _shown = focus_of(client)
    require(focused != walked, f"Tab walked the rebound menu to {focused!r}")
    press(client, "Tab")
    wait_allies(client, False, "the second Tab after the rebound walk")
    for _ in range(30):
        if menu_gone(client):
            break
        time.sleep(0.05)
    require(menu_gone(client), "the in-game menu stayed open after the team menu closed")
    client.call("clock.step", {"ticks": 5})
    center_pointer(client)

    # The battle opens with nothing selected, and an empty panel has no button.
    select_unit(client)
    press(client, "Shift+F12")
    entered, shown = settle_focus(
        client, lambda item: bool(item[0]) and not item[1], "Shift+F12"
    )
    require(entered and not shown, f"the panel focus is {entered!r}, ring {shown}")
    press(client, "Tab")
    time.sleep(0.15)
    if allies_open(client):
        press(client, "Tab")
        for _ in range(30):
            if not allies_open(client):
                break
            time.sleep(0.05)
        client.call("clock.step", {"ticks": 5})
        press(client, "Shift+F12")
        entered, shown = settle_focus(
            client, lambda item: bool(item[0]) and not item[1], "Shift+F12 after the team menu"
        )
    else:
        stayed, shown = focus_of(client)
        require(stayed == entered and not shown, f"Tab walked the panel to {stayed!r}, ring {shown}")
    press(client, "F7")
    walked, shown = settle_focus(
        client, lambda item: item[0] not in (None, entered) and item[1], "F7 on the panel"
    )
    require(shown, f"F7 left the ring hidden on {walked!r}")
    before = camera_of(client)
    hold(client, "Down")
    landed, shown = focus_of(client)
    after = camera_of(client)
    require(landed != walked and shown, f"Down stayed on {landed!r}, ring {shown}")
    require(
        abs(after[0] - before[0]) < 2 and abs(after[1] - before[1]) < 2,
        f"a held Down panned while the ring showed ({before} to {after})",
    )
    hold(client, "S")
    panned = camera_of(client)
    require(
        abs(panned[1] - after[1]) > 100,
        f"a held S did not pan while the ring showed ({after} to {panned})",
    )
    press(client, "Enter")
    pressed, shown = settle_focus(
        client, lambda item: bool(item[0]) and not item[1], "Enter on the panel"
    )
    require(pressed and not shown, f"Enter left {pressed!r}, ring {shown}")
    press(client, "F7")
    _again, shown = settle_focus(client, lambda item: item[1], "F7 shows the ring again")
    require(shown, "F7 did not show the ring again")
    press(client, "Escape")
    left, shown = settle_focus(client, lambda item: not item[0], "Escape leaves the panel")
    require(left is None and not shown, f"Escape left the focus on {left!r}, ring {shown}")
    press(client, "Shift+F12")
    entered, shown = settle_focus(
        client, lambda item: bool(item[0]) and not item[1], "Shift+F12 again"
    )
    require(entered and not shown, f"Shift+F12 is {entered!r}, ring {shown}")
    press(client, "Shift+F12")
    left, shown = settle_focus(client, lambda item: not item[0], "Shift+F12 leaves")
    require(left is None and not shown, f"Shift+F12 left the focus on {left!r}")


def check(native, game_dir, folder):
    """Runs the default launch and the rebound launch, each from its own folder."""
    layout, profile = folder / "layout", folder / "team.oamod.yaml"
    layout.mkdir()
    (layout / "oakeys.yaml").write_text(LAYOUT_TEXT, encoding="utf-8")
    profile.write_text(PROFILE_TEXT, encoding="utf-8")
    # The ring is hidden when a screen opens.
    stored = native_offline.preferences_text(
        ("multiplayer|tcpaddr", "192.0.2.7"),
        ("open-annihilation.access.always-show-focus", "0"))
    for name, drive, extra in (("default", check_default_keys, ()),
                               ("rebound", check_rebound_keys, ("--keys", str(layout), "--mod", str(profile)))):
        work = folder / name
        work.mkdir()
        with mcp_client.start(native, game_dir, work, "native-match-panel-keys", "--mcp-clock", "stepped",
                              "--resolution", "640x480", *extra, preferences=stored, step_timeout=45) as client:
            drive(client)
            client.leave()


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-match-panel-keys", check))
