#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The game's screens, driven from MCP by each control's name.

The game runs on the dummy SDL drivers, started with --mcp. This client
speaks one request at a time. It lists the tools, then from the main menu
opens single player, the skirmish setup and comes back, opens the Library
and Settings and comes back, and opens the multiplayer providers screen
from the main menu strip and comes back. INTRO, EXIT and Start are not
clicked. Each step names a control from ui.tree. Two pictures are saved.
The preferences, the log and the pictures' scratch live in a fresh folder,
so a run writes nothing a later run would read.
"""
import sys

import mcp_client
from mcp_client import (
    Failure, click, find_leaf, leaves, picture_of, require, sample_names, screen_name, wait_for, wait_screen)

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
UI_TOOLS = (
    "ui.screen",
    "ui.tree",
    "ui.click",
    "ui.select",
    "ui.type",
    "ui.key",
    "ui.pointer",
    "ui.scroll",
    "ui.drag",
    "ui.wait",
    "capture.screenshot",
    "game.status",
    "game.quit",
)
STRIP = ("SINGLE", "MULTI", "INTRO", "EXIT")


def wait_until_gone(client, name):
    """Reads the tree until that control is no longer listed."""
    last = {}
    for _attempt in range(30):
        last = client.tool("ui.tree")
        if find_leaf(last, name) is None:
            return
    raise Failure(f"{name} is still listed; controls: {sample_names(last)}")


def first_tab(tree):
    """The first visible Library tab, or None."""
    for leaf in leaves(tree):
        name = str(leaf.get("name") or "")
        if leaf.get("visible") and name.startswith("oa.library.tab.") and "scroll" not in name:
            return name
    return None


def shoot(client, path):
    """Saves a presented picture, narrowed, and checks that it is a PNG."""
    raw = picture_of(client, max_width=160)
    require(raw.startswith(PNG_SIGNATURE), "the picture is not a PNG")
    width = int.from_bytes(raw[16:20], "big")
    require(1 <= width <= 160, f"the picture is {width} wide")
    path.write_bytes(raw)


def check(native, game_dir, folder):
    """Drives the screens and saves the two pictures."""
    with mcp_client.start(native, game_dir, folder, "native-mcp-ui", step_timeout=45) as client:
        client.require_tools(*UI_TOOLS)

        shown = client.tool("ui.screen")
        require(screen_name(shown) == "main_menu", f"the screen is {screen_name(shown)}")
        menu = client.tool("ui.tree")
        require(screen_name(menu) == "main_menu", f"the tree's screen is {screen_name(menu)}")
        for part in STRIP:
            require(
                find_leaf(menu, part) is not None,
                f"the main menu strip has no {part}; controls: {sample_names(menu)}",
            )
        shoot(client, folder / "main.png")

        click(client, "SINGLE")
        wait_screen(client, "single_player")
        click(client, "Skirmish")
        wait_screen(client, "skirmish")
        shoot(client, folder / "skirmish.png")
        click(client, "PrevMenu")
        wait_screen(client, "single_player")
        click(client, "PrevMenu")
        wait_screen(client, "main_menu")

        click(client, "oa.button")
        wait_for(client, control="oa.library.close")
        library = client.tool("ui.tree")
        settings_row = find_leaf(library, "oa.library.settings")
        require(
            settings_row is None or not settings_row.get("visible"),
            "the Library shows oa.library.settings",
        )
        tab = first_tab(library)
        if tab is not None:
            client.call("ui.click", {"name": tab})
        click(client, "oa.library.close")
        wait_until_gone(client, "oa.library.close")

        click(client, "oa.settings-button")
        wait_for(client, control="oa.settings.ok")
        click(client, "oa.settings.nav.controls")
        click(client, "oa.settings.ok")
        wait_until_gone(client, "oa.settings.ok")

        click(client, "MULTI")
        wait_screen(client, "mp_providers")
        click(client, "PrevMenu")
        wait_screen(client, "main_menu")
        client.leave()


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-ui", check))
