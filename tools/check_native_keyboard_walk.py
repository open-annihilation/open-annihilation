#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Tab through every base menu, and fail when the keyboard walk breaks.

The game runs on the dummy SDL drivers, started with --mcp, in a 640x480
window. Each launch writes a new preferences file, user folder and data
folder, with update checks off and Always show focus off, so one run cannot
leave an answer the next would read, and no catalogue or download another
run kept in the shared data folder reaches a screen.

At each screen, before any key, ui.screen must say the ring is hidden.
Tab then walks until the focused name returns to the first stop Tab
reached. The recorded order is a rotation of the screen's order: a screen
that opens on its first stop records the cycle from the second stop and
meets the first again at the end. A stop with no label fails. The label
is the tree leaf's label, the words a screen reader reads, and whitespace
does not count. A press that leaves nothing focused fails. While a modal
dialog covers the screen, the focused control's dialog must be that dialog.
A button drawn over the screen is listed as a dialog and does not cover it.

The orders are the ones the menu tests document. A kit name may carry the
oa. prefix the endpoint adds; the comparison ignores that one prefix.
Return on PREFS, in the in-game menu, walks the sound page. The O key
walks the Options hub.
"""
from pathlib import Path
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src/totala/app/mcp/tests"))
import native_offline  # noqa: E402
import mcp_client  # noqa: E402
from mcp_client import (  # noqa: E402
    Failure, leaves, press, require, sample_names, tree_of, wait_for, wait_screen)
from native_check import free_port  # noqa: E402

WALK_LIMIT = 80

# Any Mission shows only once every mission is unlocked, which a new
# preferences file never says, so it is not a stop here.
SINGLE = ["NewCamp", "Skirmish", "Options", "LoadGame", "PrevMenu"]
CAMPAIGN = ["Arm", "Core", "Campaign", "Missions", "Difficulty", "mutators", "Start", "PrevMenu"]
LOAD = ["GAMES", "LOAD", "CANCEL"]
MAP_SELECT = ["MAPNAMES", "more-maps", "LOAD", "PREVMENU"]
HUB = ["SOUND", "MUSIC", "SPEEDS", "VISUALS", "PREV", "CANCEL", "RESTORE", "UNDO"]
SECTIONS = ["SOUND", "MUSIC", "SPEEDS", "VISUALS"]
FOOTER = ["PREV", "CANCEL", "RESTORE", "UNDO"]
SOUND = SECTIONS + ["MODE", "FXVOL", "SPEECH", "TEST"] + FOOTER
VISUALS = SECTIONS + ["GAMMA", "VIDSLDR", "SHADING", "ANTI", "BSHADOWS"] + FOOTER
SPEEDS = SECTIONS + ["GAME", "SCREEN", "TXTSCROL", "MAXLINES", "UNITCHAT", "LEFTCLICK"] + FOOTER
MUSIC = SECTIONS + [
    "NOTRAK", "MUSICVOL", "TRACKMODE", "CDPREV", "CDSTOP", "CDPLAY", "CDNEXT", "TRACKTYPE",
] + FOOTER
# The game folder decides the main menu, not the walk: an install with the
# Boneyards shows the strip, and a 3.1c install without them the four plain
# buttons. Each order is pinned whole.
MENU_PLAIN = ["SINGLE", "MULTI", "INTRO", "EXIT", "button", "settings-button"]
MENU_STRIP = [
    "SingleBtn", "MultiBtn", "EnterBYBtn", "CreditsBtn", "IntroBtn", "ExitBtn",
    "button", "settings-button",
]
RULES = ["CommanderDeath", "StartLocation", "Mapping", "LineOfSight", "Difficulty"]
SKIRMISH_ROW = ["Player", "Side", "Color", "Allies", "Metal", "Energy"]
MUTATORS = [
    "mutators.filter", "mutators.search", "mutators.list", "mutators.cancel", "mutators.use",
    "mutators.close",
]
# Controls, with no mod played. Edge stickiness is the next row in the
# section table and is not a stop in this round: Window edge is followed
# by Focus lost.
CONTROLS = [
    "settings.nav.controls",
    "settings.key-layout.change",
    "settings.key-layout.edit",
    "settings.show-keys-on-buttons",
    "settings.wheel-zoom",
    "settings.max-zoom-out",
    "settings.max-zoom-in",
    "settings.view-past-map-edge",
    "settings.middle-click-pan",
    "settings.invert-3d-camera-pan",
    "settings.invert-3d-camera-rotation",
    "settings.invert-mouse-zoom",
    "settings.double-click-selects",
    "settings.window-edge",
    "settings.focus-lost",
    "settings.group-keys-centre",
    "settings.restore-defaults",
    "settings.cancel",
    "settings.ok",
    "settings.close-x",
]
KEY_EDITOR = [
    "key-editor.view.list",
    "key-editor.search",
    "key-editor.find",
    "key-editor.category",
    "key-editor.list",
    "key-editor.undo",
    "key-editor.more",
    "key-editor.cancel",
    "key-editor.save",
    "key-editor.close",
]
LIBRARY = [
    "library.games.totala-demo.install",
    "library.games.kingdoms.locate",
    "library.games.kingdoms-demo.install",
    "library.close",
    "library.refresh",
    "library.close-x",
    "library.tab.games",
]
WELCOME = [
    "first-run.language.skip",
    "first-run.language.next",
    "first-run.language.previous",
    "first-run.language.card.en",
    "first-run.language.next-card",
]
OVERLAY = ["keys-overlay.edit", "keys-overlay.close", "keys-overlay.list"]
MATCH_HUB = ["CANCEL", "SOUND", "MUSIC", "SPEEDS", "VISUALS", "PREV"]
MATCH_SOUND = [
    "CANCEL", "UNDO", "MODE", "FXVOL", "SPEECH", "TEST", "RESTORE",
    "SOUND", "MUSIC", "SPEEDS", "VISUALS", "PREV",
]
MAP_BROWSER = [
    "maps-filter-all", "maps-players", "maps-size", "maps-search", "maps-card-acid-foursome",
    "maps-cancel", "maps-close",
]
# The host's row, the column under its Enhanced Mode switch, Select Map,
# Mutators, the sliders, then chat. START is absent while nobody is ready.
ROOM = [
    "prevmenu", "ready0", "side0", "logo0", "teamicons0", "enhanced-mode", "commander",
    "fixedloc", "mapping", "lostype", "cheating", "watching", "gameopen", "restrictions", "map",
    "mutators", "metal", "energy", "maxunits", "output", "message",
]


def norm(name):
    """A control name without one leading oa. prefix, for comparison."""
    text = str(name or "")
    if text.casefold().startswith("oa."):
        text = text[3:]
    return text.casefold()


def cyclic_equal(got, expected):
    """Whether got is expected rotated, ignoring one oa. prefix."""
    got_n = [norm(name) for name in got]
    exp_n = [norm(name) for name in expected]
    if len(got_n) != len(exp_n) or not got_n:
        return False
    for shift in range(len(exp_n)):
        if exp_n[shift:] + exp_n[:shift] == got_n:
            return True
    return False


def shown(order):
    """The walked names, for a failure."""
    return ", ".join(str(name) for name in order)


def expect_one(title, order, options):
    """Requires the walk to be one of those orders, rotated."""
    if any(cyclic_equal(order, expected) for expected in options):
        return
    raise Failure(f"ORDER {title}: {shown(order)}")


def skirmish_order():
    """Enhanced Mode, the rules, two full player rows, the other eight players, the footer."""
    order = ["enhanced-mode", *RULES]
    for slot in range(2):
        order.extend(f"{part}{slot}" for part in SKIRMISH_ROW)
    order.extend(f"Player{slot}" for slot in range(2, 10))
    order.extend(["SelectMap", "mutators", "Start", "PrevMenu"])
    return order


def without(order, name):
    """The round with that one stop taken out."""
    wanted = norm(name)
    return [item for item in order if norm(item) != wanted]


def expect_after(title, order, name, previous):
    """That stop sits immediately after previous, around the round."""
    names = [norm(item) for item in order]
    turned = names[names.index(norm(previous)):] + names[:names.index(norm(previous))]
    require(
        len(turned) > 1 and turned[1] == norm(name),
        f"ORDER {title}: {shown(order)}",
    )


def expect_skirmish(order):
    """One rotation of the skirmish round."""
    expect_one("skirmish", order, (skirmish_order(),))


def canon_room(name):
    """A battle-room stop, with the local player's slot written as 0."""
    text = norm(name)
    for prefix in ("ready", "side", "logo", "teamicons"):
        rest = text[len(prefix):]
        if text.startswith(prefix) and rest.isdigit():
            return prefix + "0"
    return text


def expect_room(order):
    """The host's round. START follows the chat line only once the room can start.

    This launch never readies a player, so START stays disabled and is left out.
    """
    names = [canon_room(name) for name in order]
    if "start" in names:
        require(names.count("start") == 1, f"ORDER battle room: {shown(order)}")
        expect_one("battle room", without(names, "start"), (ROOM,))
        expect_after("battle room", names, "start", "message")
        return
    expect_one("battle room", names, (ROOM,))


def expect_settings(order):
    """Controls, from the section list through the close mark."""
    expect_one("settings", order, (CONTROLS,))


def expect_library(order):
    """Games and the available actions, including Play when both games are here."""
    order = [name.replace("kingdoms.play", "kingdoms.locate") for name in order]
    expect_one("library", order, (LIBRARY,))


def expect_key_editor(order):
    """The list view, search, the list and the footer."""
    expect_one("key editor", order, (KEY_EDITOR,))


def expect_map_browser(order):
    """The source pill, the two strips, search, the first card, then Cancel and Close.

    Select is a stop only while the chosen card can be played. This folder's
    first card cannot, so Select is absent. When it is a stop it sits between
    Cancel and Close.
    """
    names = [norm(name) for name in order]
    if "maps-select" in names:
        require(names.count("maps-select") == 1, f"ORDER map browser: {shown(order)}")
        expect_one("map browser", without(names, "maps-select"), (MAP_BROWSER,))
        expect_after("map browser", names, "maps-select", "maps-cancel")
        return
    expect_one("map browser", names, (MAP_BROWSER,))


def expect_mutators(order):
    """The filter, search, the list and the footer.

    A new data folder holds no mutator, so nothing is chosen and the details
    pane has no stop.
    """
    expect_one("mutators", order, (MUTATORS,))


def expect_welcome(order):
    """Skip, Next, the language move, the English card and the next card. Back is off."""
    expect_one("welcome", order, (WELCOME,))


def expect_overlay(order):
    """Edit keys, Close and the list."""
    expect_one("keys overlay", order, (OVERLAY,))


def expect_match_menu(order):
    """Load Game, Save Game, Options, the briefing, Help, Exit and Resume.

    Options is the PREFS gadget. Return on it opens the sound page.
    """
    names = [norm(name) for name in order]
    wanted = ["loadgame", "savegame", "prefs", "mission", "help", "exit", "ok"]
    require(names == wanted, f"ORDER in-game menu: {shown(order)}")


def expect_match_options(order):
    """The in-game Options hub: Cancel, the four sections and Previous."""
    expect_one("in-game options", order, (MATCH_HUB,))


def expect_match_sound(order):
    """The sound page Return on PREFS opens."""
    expect_one("in-game sound", order, (MATCH_SOUND,))


def screen_of(client):
    """What ui.screen reports."""
    body = client.tool("ui.screen")
    require(isinstance(body, dict), f"the screen is {type(body).__name__}")
    return body


def focused_leaf(tree, name):
    """The leaf ui.screen named, preferring the one that has the keyboard."""
    folded = str(name).casefold()
    found = None
    for leaf in leaves(tree):
        if str(leaf.get("name") or "").casefold() != folded:
            continue
        if leaf.get("focused") and not leaf.get("hidden"):
            return leaf
        if found is None:
            found = leaf
    return found


def click_first(client, names):
    """Clicks the first of those controls that is shown and takes a click."""
    tree = tree_of(client)
    for wanted in names:
        folded = wanted.casefold()
        for leaf in leaves(tree):
            if str(leaf.get("name") or "").casefold() != folded:
                continue
            if leaf.get("visible") and leaf.get("enabled", True):
                client.call("ui.click", {"name": leaf["name"]})
                return leaf["name"]
    raise Failure(f"none of {names} is shown; controls: {sample_names(tree)}")


def focus_named(client, name):
    """Tabs until that control has the keyboard."""
    wanted = norm(name)
    for _step in range(WALK_LIMIT):
        if norm(screen_of(client).get("focused")) == wanted:
            return
        press(client, "Tab")
    raise Failure(f"Tab did not reach {name}")


def covering_dialog(body, tree):
    """The modal dialog that takes the keys, or None when nothing covers the screen.

    ui.screen names every dialog, and a button drawn over the screen is one of
    them. Only a modal dialog keeps the focus inside itself.
    """
    modal = []
    for leaf in leaves(tree):
        if leaf.get("hidden") or not leaf.get("modal"):
            continue
        dialog = leaf.get("dialog")
        if dialog and dialog not in modal:
            modal.append(dialog)
    if not modal:
        return None
    for dialog in body.get("dialogs") or []:
        if dialog in modal:
            return dialog
    return modal[0]


def walk(client, title, limit=WALK_LIMIT, check_ring=True):
    """Tabs until the order wraps. The ring must be hidden before the first Tab.

    The Library opens with the ring on Games. That station passes check_ring false.
    """
    print(f"walking {title}", flush=True)
    opened = screen_of(client)
    if check_ring:
        require(
            not opened.get("focus_shown"),
            f"{title}: the ring shows before a key ({opened.get('focused')!r})",
        )
    order = []
    first = None
    for _step in range(limit):
        press(client, "Tab")
        body = screen_of(client)
        name = body.get("focused")
        require(name, f"{title}: Tab left no focus after {shown(order)}")
        if first is None:
            first = name
        elif name == first:
            break
        else:
            require(name not in order, f"{title}: {name} repeats before the order wraps")
        order.append(name)
        tree = tree_of(client)
        leaf = focused_leaf(tree, name)
        require(leaf is not None, f"{title}: {name} is not in the tree")
        label = str(leaf.get("label") or "").strip()
        require(label, f"{title}: {name} has no label")
        cover = covering_dialog(body, tree)
        if cover is not None:
            require(
                leaf.get("dialog") == cover,
                f"{title}: {name} is in {leaf.get('dialog')!r}, not the top dialog {cover!r}",
            )
    else:
        raise Failure(f"{title}: Tab did not wrap after {limit}; ORDER {shown(order)}")
    require(order, f"{title}: Tab walked no stop")
    print(f"ORDER {title}: {shown(order)}", flush=True)
    return order


def check_sections(client, current, following):
    """The section shortcuts select a neighbour and return with the ring on the open tab."""
    for chord, tab_name in (("Ctrl+Tab", following), ("Ctrl+Shift+Tab", current)):
        press(client, chord)
        screen = screen_of(client)
        focus = screen.get("focused")
        require(screen.get("focus_shown") and norm(focus) == tab_name,
                f"{chord} expected {tab_name}, focused {focus!r}")
        require(any(norm(leaf.get("name")) == tab_name and leaf.get("checked")
                    for leaf in leaves(tree_of(client))), f"{tab_name} is not selected")


def drive_menus(client):
    """The menus from the main menu through Settings, the editors and the Library."""
    wait_screen(client, "main_menu")
    opened = screen_of(client)
    require(
        opened.get("focused") is None and not opened.get("focus_shown"),
        f"the main menu at open names {opened.get('focused')!r}, ring {opened.get('focus_shown')}",
    )
    # A second installation adds no stop.
    expect_one("main menu", walk(client, "main menu"), (MENU_PLAIN, MENU_STRIP))
    click_first(client, ["SINGLE", "SingleBtn"])
    wait_screen(client, "single_player")
    expect_one("single player", walk(client, "single player"), (SINGLE,))
    click_first(client, ["NewCamp"])
    wait_for(client, control="Arm")
    expect_one("new campaign", walk(client, "new campaign"), (CAMPAIGN,))
    click_first(client, ["PrevMenu"])
    wait_screen(client, "single_player")
    click_first(client, ["LoadGame"])
    wait_screen(client, "load_game")
    wait_for(client, control="OK")
    expect_one("load game message", walk(client, "load game message"), (["OK"],))
    click_first(client, ["OK"])
    wait_screen(client, "single_player")
    click_first(client, ["Options"])
    wait_for(client, control="SOUND")
    expect_one("options", walk(client, "options"), (HUB,))
    for name, order in (("SOUND", SOUND), ("MUSIC", MUSIC), ("SPEEDS", SPEEDS), ("VISUALS", VISUALS)):
        click_first(client, [name])
        wait_for(client, control=order[len(SECTIONS)])
        expect_one(name.lower(), walk(client, name.lower()), (order,))
    click_first(client, ["PREV"])
    wait_screen(client, "single_player")
    click_first(client, ["Skirmish"])
    wait_screen(client, "skirmish")
    expect_skirmish(walk(client, "skirmish"))
    click_first(client, ["SelectMap"])
    wait_for(client, control="MAPNAMES")
    expect_one("map selection", walk(client, "map selection"), (MAP_SELECT,))
    click_first(client, ["oa.more-maps", "more-maps"])
    wait_for(client, control="oa.maps-search")
    expect_map_browser(walk(client, "map browser"))
    click_first(client, ["oa.maps-close", "maps-close"])
    wait_for(client, control="MAPNAMES")
    click_first(client, ["PREVMENU"])
    wait_screen(client, "skirmish")
    click_first(client, ["oa.mutators", "Mutators"])
    wait_for(client, control="oa.mutators.close")
    expect_mutators(walk(client, "mutators"))
    click_first(client, ["oa.mutators.close", "mutators.close"])
    wait_screen(client, "skirmish")
    click_first(client, ["PrevMenu"])
    wait_screen(client, "single_player")
    click_first(client, ["PrevMenu"])
    wait_screen(client, "main_menu")
    click_first(client, ["oa.settings-button", "settings-button"])
    wait_for(client, control="oa.settings.ok")
    expect_settings(walk(client, "settings"))
    check_sections(client, "settings.nav.controls", "settings.nav.accessibility")
    click_first(client, ["oa.settings.key-layout.edit"])
    wait_for(client, control="oa.key-editor.close")
    expect_key_editor(walk(client, "key editor"))
    check_sections(client, "key-editor.view.list", "key-editor.view.keyboard")
    click_first(client, ["oa.key-editor.close"])
    wait_for(client, control="oa.settings.ok")
    click_first(client, ["oa.settings.close-x"])
    wait_screen(client, "main_menu")
    click_first(client, ["oa.button"])
    wait_for(client, control="oa.library.close")
    opened = screen_of(client)
    require(
        opened.get("focus_shown") and norm(opened.get("focused")) == "library.tab.games",
        f"the library at open names {opened.get('focused')!r}, ring {opened.get('focus_shown')}",
    )
    expect_library(walk(client, "library", check_ring=False))
    check_sections(client, "library.tab.games", "library.tab.active")
    click_first(client, ["oa.library.close-x"])
    wait_screen(client, "main_menu")


def drive_welcome(client):
    """The welcome's language step. Return is not pressed."""
    deadline = time.monotonic() + mcp_client.START_TIMEOUT
    while True:
        tree = tree_of(client)
        if any("first-run." in str(leaf.get("name") or "") and leaf.get("visible") for leaf in leaves(tree)):
            break
        require(time.monotonic() < deadline, "the welcome did not open")
        time.sleep(0.25)
    expect_welcome(walk(client, "welcome"))


def walk_load_game(client):
    """Saves the match under a name, then walks the Load Game dialog that lists it."""
    click_first(client, ["SAVEGAME"])
    wait_screen(client, "load_game")
    client.call("ui.type", {"text": "walk", "submit": True})
    wait_screen(client, "match")
    wait_for(client, control="LOADGAME")
    click_first(client, ["LOADGAME"])
    wait_for(client, control="GAMES")
    expect_one("load game", walk(client, "load game"), (LOAD,))
    click_first(client, ["CANCEL"])
    wait_screen(client, "match")
    wait_for(client, control="OK")


def drive_match(client):
    """A skirmish, then the keys overlay, the in-game menu, Load Game, the sound page and Options.

    Return on PREFS opens the sound page. Return on Previous comes back to
    Resume. The O key opens the Options hub.
    """
    wait_screen(client, "main_menu")
    click_first(client, ["SINGLE", "SingleBtn"])
    wait_screen(client, "single_player")
    click_first(client, ["Skirmish"])
    wait_screen(client, "skirmish")
    click_first(client, ["Start"])
    wait_screen(client, "match", wait_ms=90000)
    client.call("ui.key", {"action": "ui.keys-overlay", "phase": "tap"})
    wait_for(client, control="oa.keys-overlay.close")
    expect_overlay(walk(client, "keys overlay"))
    click_first(client, ["oa.keys-overlay.close"])
    client.call("ui.key", {"action": "game.menu", "phase": "tap"})
    wait_for(client, control="OK")
    expect_match_menu(walk(client, "in-game menu"))
    walk_load_game(client)
    focus_named(client, "PREFS")
    press(client, "Return")
    wait_for(client, control="FXVOL")
    expect_match_sound(walk(client, "in-game sound"))
    focus_named(client, "PREV")
    press(client, "Return")
    wait_for(client, control="OK")
    press(client, "O")
    wait_for(client, control="PREV")
    expect_match_options(walk(client, "in-game options"))


def drive_room(client):
    """A hosted room on loopback. The match is not started."""
    wait_screen(client, "mp_battleroom")
    opened = screen_of(client)
    require(
        opened.get("focused") == "MESSAGE" and not opened.get("focus_shown"),
        f"the battle room at open names {opened.get('focused')!r}, ring {opened.get('focus_shown')}",
    )
    expect_room(walk(client, "battle room"))


def check(native, game_dir, folder):
    """Runs every launch, each from its own preferences and user folder."""
    for name, drive, extra in (
            ("menus", drive_menus, ()),
            ("welcome", drive_welcome, ("--first-run",)),
            ("match", drive_match, ()),
            ("room", drive_room, ("--host", "--player-name", "Hoster", "--game-name", "Open Room"))):
        print(f"launch {name}", flush=True)
        # The room's port is asked for only now, before another check can take it.
        port = ("--dplay-port", str(free_port())) if name == "room" else ()
        work = folder / name
        (work / "data").mkdir(parents=True)
        # The welcome launch leaves the first run open.
        stored = native_offline.preferences_text(
            ("multiplayer|tcpaddr", "192.0.2.7"),
            ("open-annihilation.access.always-show-focus", "0"),
            *([] if name == "welcome" else [("open-annihilation.first-run", "done")]))
        with mcp_client.start(native, game_dir, work, "native-keyboard-walk", "--resolution", "640x480",
                              "--data-dir", str(work / "data"), *extra, *port,
                              preferences=stored, step_timeout=45) as client:
            drive(client)
            client.leave()


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-keyboard-walk", check))
