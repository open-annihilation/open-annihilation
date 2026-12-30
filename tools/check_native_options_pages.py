#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The Options pages as the original draws them, from the menus and in a match.

The game runs on the dummy SDL drivers, started with --mcp, in a 640x480
window, from a fresh preferences file. Each Options page merges a sub-panel
into the tabs' panel, and the merge draws the panel as its first draw does:
the sub-panel's buttons and labels lose the colour their file gives them
(15, a row of the light table) and are drawn plain, never lit. The tab whose
page is open shows pressed.

From the main menu, Single player's Options opens SOUND, MUSIC, INTERFACE and
VISUALS in turn, and in a skirmish F2's in-game menu does the same through
its Options button. Each page is shot with the pointer parked away from the
panel, and the pictures are kept with --pictures when it is given. On each
screen:

- the open tab's picture differs from the same tab's on another page, and
  each other tab's is the same on every page;
- in the menus, SOUND's Sound Test is the BUTTONS0 frame the tabs' own
  Restore Defaults shows: the rows above and below their captions match;
- on MUSIC, the condition button TRACKTYPE, whose five stages commongui has
  no art of their own for, shows the four-stage art TRACKMODE shows, never a
  plain bevel: the rows above and below their captions match, left of the
  lamps that show their stages;
- in the match, Restore Defaults and Undo Changes show the same frame on
  every page. INTERFACE's sub-panel gives its records no colour, so its two
  are drawn plain whatever the merge does, and the others match them above
  and below their captions, where the quick key each page gives them is not
  underlined.

Update checks stay off, so the game does not contact a catalogue.
"""
from pathlib import Path
import shutil
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src/totala/app/mcp/tests"))
import native_offline  # noqa: E402
import mcp_client  # noqa: E402
from mcp_client import click, leaves, picture_of, require, tree_of, wait_screen  # noqa: E402
from native_pictures import png_pixels  # noqa: E402

MATCH_WAIT_MS = 90000
# The tabs, by record name, in the order they are opened. SPEEDS is INTERFACE.
TABS = ("SOUND", "MUSIC", "SPEEDS", "VISUALS")
# Where the pointer rests while a page is shot: the bottom-right corner of the
# battlefield, away from both screens' panels.
PARKED = (630, 470)
# Rows of a 20-high button at its top and at its bottom that its caption,
# centred down it, and the caption's quick-key underline leave clear.
FRAME_ROWS = 3
# Columns at the right of a four-stage button its lamps take, the one lit
# showing its stage.
LAMP_COLUMNS = 40


def shown_controls(client):
    """The shown controls by name: the first of each name the tree lists."""
    tree = tree_of(client)
    found = {}
    for leaf in leaves(tree):
        name = str(leaf.get("name") or "")
        if name and leaf.get("visible") and name not in found:
            found[name] = leaf
    return found


class Page:
    """One page shot: its picture and its controls' rectangles."""

    def __init__(self, name, raw, controls):
        self.name = name
        self.raw = raw
        self.width, self.height, self.pixels = png_pixels(raw)
        self.controls = controls

    def rect(self, name):
        """The window rectangle of a shown control: left, top, width, height."""
        leaf = self.controls.get(name)
        require(leaf is not None, f"{self.name} shows no {name}")
        rect = leaf.get("window_rect") or leaf.get("rect")
        require(isinstance(rect, list) and len(rect) == 4, f"{self.name}'s {name} has rect {rect}")
        return [int(value) for value in rect]

    def block(self, rect, rows=None, columns=None):
        """The pixels of a rectangle, row by row: all of them, or of some rows,
        and of its first columns."""
        left, top, wide, high = rect
        picked = range(high) if rows is None else rows
        across = wide if columns is None else columns
        out = bytearray()
        for offset in picked:
            row = top + offset
            require(0 <= row < self.height, f"{self.name}: row {row} is off the picture")
            require(
                0 <= left and left + across <= self.width,
                f"{self.name}: columns {left} to {left + across - 1} are off the picture",
            )
            at = (row * self.width + left) * 3
            out += self.pixels[at:at + across * 3]
        return bytes(out)


def shoot(client, name, pictures):
    """Parks the pointer, shoots the presented picture and reads the controls."""
    client.call("ui.pointer", {"x": PARKED[0], "y": PARKED[1], "space": "game"})
    raw = picture_of(client)
    page = Page(name, raw, shown_controls(client))
    require(
        (page.width, page.height) == (640, 480),
        f"{name} was shot {page.width}x{page.height}, not 640x480",
    )
    if pictures:
        (pictures / f"{name}.png").write_bytes(raw)
    return page


def check_tabs(pages, where):
    """The open tab differs from itself on another page; the others never change."""
    for tab in TABS:
        rect = pages[tab].rect(tab)
        for other in TABS:
            if other == tab:
                continue
            here = pages[tab].block(rect)
            there = pages[other].block(pages[other].rect(tab))
            require(
                here != there,
                f"{where}: {tab} looks the same with its page open as with {other}'s: "
                "the open tab is not drawn pressed",
            )
    for tab in TABS:
        shown = [pages[page].block(pages[page].rect(tab)) for page in TABS if page != tab]
        require(
            all(block == shown[0] for block in shown),
            f"{where}: {tab} changes between the pages it is not open on",
        )


def frame_rows(height):
    """The rows of a button at its top and bottom that its caption leaves clear."""
    return list(range(FRAME_ROWS)) + list(range(height - FRAME_ROWS, height))


def check_condition_art(page, where):
    """MUSIC's TRACKTYPE shows the four-stage art TRACKMODE shows."""
    mode = page.rect("TRACKMODE")
    condition = page.rect("TRACKTYPE")
    require(
        condition[2:] == mode[2:],
        f"{where}: TRACKTYPE is {condition[2]}x{condition[3]}, TRACKMODE {mode[2]}x{mode[3]}",
    )
    rows = frame_rows(mode[3])
    columns = mode[2] - LAMP_COLUMNS
    require(
        page.block(condition, rows, columns) == page.block(mode, rows, columns),
        f"{where}: TRACKTYPE is not drawn with TRACKMODE's four-stage art",
    )


def check_menu_pages(pages):
    """The menus' Options: the tabs, SOUND's Sound Test drawn plain, MUSIC's art."""
    check_tabs(pages, "the menus' Options")
    check_condition_art(pages["MUSIC"], "the menus' MUSIC")
    sound = pages["SOUND"]
    test = sound.rect("TEST")
    restore = sound.rect("RESTORE")
    require(
        test[2:] == restore[2:],
        f"Sound Test is {test[2]}x{test[3]} and Restore Defaults {restore[2]}x{restore[3]}",
    )
    rows = frame_rows(test[3])
    require(
        sound.block(test, rows) == sound.block(restore, rows),
        "the menus' Sound Test is not the frame Restore Defaults shows: it is drawn lit",
    )


def check_match_pages(pages):
    """The match's Options: the tabs, MUSIC's art and the pages' buttons drawn plain."""
    check_tabs(pages, "the in-game Options")
    check_condition_art(pages["MUSIC"], "the in-game MUSIC")
    plain = pages["SPEEDS"]
    for button in ("RESTORE", "UNDO"):
        rows = frame_rows(plain.rect(button)[3])
        reference = plain.block(plain.rect(button), rows)
        for tab in TABS:
            page = pages[tab]
            require(
                page.rect(button) == plain.rect(button),
                f"{tab}'s {button} is at {page.rect(button)}, INTERFACE's at {plain.rect(button)}",
            )
            require(
                page.block(page.rect(button), rows) == reference,
                f"{tab}'s {button} differs from INTERFACE's: it is drawn lit",
            )


def open_pages(client, prefix, pictures, wait):
    """Opens each tab's page in turn and shoots it."""
    pages = {}
    for tab in TABS:
        click(client, tab)
        wait(tab)
        pages[tab] = shoot(client, f"{prefix}-{tab.lower()}", pictures)
    return pages


def drive(client, pictures):
    """The menus' Options pages, then a skirmish's."""
    wait_screen(client, "main_menu")
    click(client, "SINGLE")
    wait_screen(client, "single_player")
    click(client, "Options")
    wait_screen(client, "options")
    # Each of the menus' pages is a screen of its own, named after its tab.
    menu_pages = open_pages(
        client, "menu-options", pictures, lambda tab: wait_screen(client, tab.lower())
    )
    check_menu_pages(menu_pages)
    click(client, "CANCEL")
    wait_screen(client, "single_player")
    click(client, "Skirmish")
    wait_screen(client, "skirmish")
    click(client, "Start")
    wait_screen(client, "match", wait_ms=MATCH_WAIT_MS)
    client.call("ui.key", {"action": "game.menu", "phase": "tap"})
    wait_screen(client, "match", "OK")
    # O is the in-game menu's Options button.
    client.call("ui.key", {"chord": "O", "phase": "tap"})
    wait_screen(client, "match", "PREV")
    match_pages = open_pages(
        client, "match-options", pictures, lambda tab: wait_screen(client, "match", "RESTORE")
    )
    check_match_pages(match_pages)


def launch(native, game_dir, workdir, walk, choices="", sound=False, mix=None, arguments=()):
    """Starts the game from a fresh preferences file, gives its client to walk and has the game leave.

    choices is added to the preferences and arguments to the command line. With
    sound the game is not muted, and plays on the dummy audio driver: the CD
    music runs only then. With sound and mix, the disk driver writes what is
    heard to that file instead, 16-bit stereo at 44,100 Hz, as it is played.
    """
    disk = {} if mix is None else {"SDL_AUDIO_DRIVER": "disk", "SDL_AUDIO_DISK_OUTPUT_FILE": str(mix)}
    with mcp_client.start(native, game_dir, workdir, "native-options-pages", "--resolution", "640x480", *arguments,
                          preferences=native_offline.preferences_text() + choices, muted=not sound,
                          variables=disk, step_timeout=45) as client:
        walk(client)
        client.leave()


def check(native, game_dir, folder, pictures):
    """Walks the pages, and keeps their pictures in a folder when one is named."""
    if pictures:
        pictures = Path(pictures)
        if pictures.exists():
            shutil.rmtree(pictures)
        pictures.mkdir(parents=True)
    launch(native, game_dir, folder, lambda client: drive(client, pictures))


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-options-pages", check, pictures="a folder to keep the pages' pictures in"))
