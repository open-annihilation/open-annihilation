#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Find, install, update and remove a registry's graphics pack in Total Annihilation's Library.

A registry on this machine lists one graphics pack for Total Annihilation and
one for Kingdoms (native_pack_registry.py). The game runs on the dummy
display, and every press goes through the automation endpoint as input events.

The refresh icon fetches the list. Graphics then shows Total Annihilation's
pack and never the other. GET downloads and installs it. Settings turns it
off, the registry lists a second release, and UPDATE installs that: the pack
is still off in Settings. ROLL BACK exchanges the two versions twice, and
UPDATE returns only on the older version. UNINSTALL asks and removes the
folder, and the pack is offered again. Of three language packs, one that names
no game, one for Total Annihilation and one for Kingdoms, the Library and
Settings offer the first two. The Kingdoms half is
src/kingdoms/app/tests/check_native_library_registry.py.
"""
from pathlib import Path
import tempfile
import time

import check_native_automation as automation
from check_native_automation_settings import (click, close_library, listed, open_settings_directly,
                                              wait_control, wait_gone, wait_preference)
import native_check
import native_pack_registry as packs

PACK, NAME = packs.PACKS["totala"]
OTHER = packs.PACKS["kingdoms"]
TAB = "oa.library.tab.graphics"
LISTED = f"oa.library.row.{packs.REGISTRY}.{PACK}"
GET = "oa.library.action.get"
UPDATE = "oa.library.action.update"
ROLL_BACK = "oa.library.action.roll-back"
UNINSTALL = "oa.library.action.uninstall"
SWITCH = "oa.settings.graphics-pack-1"
# A language pack that names no game, and those of each game alone.
LANGUAGE, LANGUAGE_NAME = "en-xa", "Every English"
LANGUAGE_MANIFEST = f"""oalang: 1
tag: {LANGUAGE}
name: {LANGUAGE_NAME}
english-name: {LANGUAGE_NAME}
word: Every
version: "1.0"
locales: [{LANGUAGE}]
fallbacks: []
text: {{needs: game-fonts}}
"""
OK = "oa.settings.ok"
# The wheel's turns past the end of Graphics, and how many one request holds.
NOTCHES = 160
EACH = 32
PREFERENCE = f"open-annihilation.graphics-pack.{PACK}"


def require(held, what):
    """Raises unless something held."""
    if not held:
        raise automation.AutomationFailure(what)


def wait_installed(user, version):
    """Waits for the pack to be installed at a version."""
    deadline = time.monotonic() + automation.TIMEOUT
    while packs.installed_version(user, "totala") != version:
        require(time.monotonic() < deadline, f"version {version} was not installed")
        time.sleep(0.1)


def open_graphics(client):
    """Opens the Library, has its lists fetched again and shows Graphics."""
    click(client, "oa.button")
    wait_control(client, "oa.library.close")
    click(client, "oa.library.refresh")
    click(client, TAB)
    wait_control(client, LISTED)
    click(client, LISTED)


def require_own_pack_only(client):
    """The other game's pack is on no control of the Library."""
    for control in listed(client):
        for word in OTHER:
            require(word not in str(control), f"the other game's pack is listed: {control}")


def show_switch(client):
    """Opens Settings at the graphics packs, which end the Graphics section."""
    open_settings_directly(client)
    click(client, "oa.settings.nav.graphics")
    x, _, width, _ = wait_control(client, SWITCH)["rect"]
    _, top, _, height = wait_control(client, "oa.settings.scroll-bar")["rect"]
    for _ in range(NOTCHES // EACH):
        answer = client.request("input", expect_screen="main_menu", events=[
            {"kind": "wheel", "dx": 0, "dy": -1, "x": x + width // 2, "y": top + height // 2}
        ] * EACH)
        require(answer.get("ok"), f"the wheel over Settings was answered {answer}")
    wait_control(client, SWITCH, lambda control: control.get("visible"))


def require_languages(client, prefix, first, where):
    """The languages listed are those for Total Annihilation: the pack's that names no game, and its own."""
    own, other = (packs.LANGUAGES[game][0] for game in ("totala", "kingdoms"))
    row = wait_control(client, first)["rect"]
    # Both lists run past their windows, and only the rows in view are listed.
    wheel = {"kind": "wheel", "dx": 0, "dy": -1, "x": row[0] + row[2] // 2, "y": row[1] + row[3] // 2}
    wanted = {f"{prefix}{tag}" for tag in (LANGUAGE, own)}
    names = set()
    # The catalogue may arrive after a turn of the wheel, and lengthen the list.
    until = time.monotonic() + 30
    while not wanted <= names and time.monotonic() < until:
        answer = client.request("input", expect_screen="main_menu", events=[wheel] * 20)
        require(answer.get("ok"), f"the wheel over {where} was answered {answer}")
        time.sleep(0.1)
        names = {control.get("name") for control in listed(client)}
    require(wanted <= names, f"{where} lists {sorted(name for name in names if str(name).startswith(prefix))}")
    require(f"{prefix}{other}" not in names, f"{where} offers Kingdoms' language")


def check_languages(client):
    """The Library's Languages and Settings' list of languages."""
    click(client, "oa.button")
    wait_control(client, "oa.library.close")
    click(client, "oa.library.refresh")
    click(client, "oa.library.tab.languages")
    require_languages(client, f"oa.library.row.{packs.REGISTRY}.", "oa.library.row.language-en", "the Library")
    close_library(client)
    open_settings_directly(client)
    click(client, "oa.settings.nav.language")
    click(client, "oa.settings.language")
    require_languages(client, "oa.settings.language.", "oa.settings.language.en", "Settings")
    for name in ("oa.settings.language", "oa.settings.cancel"):
        click(client, name)
    wait_gone(client, OK)


def drive(client, registry, user):
    """Takes the pack from the registry through its life."""
    check_languages(client)
    open_graphics(client)
    require_own_pack_only(client)
    click(client, GET)
    wait_installed(user, "1.1")
    wait_control(client, UNINSTALL, lambda control: control.get("visible"))
    require_own_pack_only(client)
    close_library(client)

    show_switch(client)
    click(client, SWITCH + ".off")
    wait_control(client, SWITCH + ".off", lambda control: control.get("checked"))
    click(client, OK)
    wait_gone(client, OK)
    wait_preference(client, PREFERENCE, "0")

    registry.publish(2)
    open_graphics(client)
    wait_control(client, UPDATE, lambda control: control.get("visible"))
    click(client, UPDATE)
    wait_installed(user, "1.2")
    wait_control(client, UNINSTALL, lambda control: control.get("visible"))
    wait_gone(client, UPDATE)
    require_own_pack_only(client)
    close_library(client)

    show_switch(client)
    wait_control(client, SWITCH + ".off", lambda control: control.get("checked"))
    wait_preference(client, PREFERENCE, "0")
    click(client, OK)
    wait_gone(client, OK)

    open_graphics(client)
    for version in ("1.1", "1.2"):
        wait_control(client, ROLL_BACK, lambda control: control.get("visible"))
        click(client, ROLL_BACK)
        wait_control(client, "oa.prompt.body")
        require(any(c["name"] == "oa.prompt.roll-back" for c in listed(client)),
                "Roll back did not ask before restoring the graphics pack")
        click(client, "oa.prompt.roll-back")
        wait_installed(user, version)
        if version == "1.1":
            wait_control(client, UPDATE, lambda control: control.get("visible"))
        else:
            wait_gone(client, UPDATE)
    click(client, UNINSTALL)
    wait_control(client, "oa.prompt.uninstall")
    require((user / "Graphics" / PACK).is_dir(), "UNINSTALL removed the pack before asking")
    click(client, "oa.prompt.uninstall")
    wait_control(client, GET, lambda control: control.get("visible"))
    require(not (user / "Graphics" / PACK).exists(), "the pack is still installed")


def check(native, tool, game_dir, folder):
    """Runs the game against the registry; raises AutomationFailure when it differs."""
    user = folder / "user"
    user.mkdir()
    work = folder / "registry"
    work.mkdir()
    source = folder / LANGUAGE
    source.mkdir()
    (source / "language.yaml").write_text(LANGUAGE_MANIFEST, encoding="utf-8")
    facts = {"english_name": LANGUAGE_NAME, "word": "Every", "locales": [LANGUAGE], "fallbacks": [],
             "needs": "game-fonts"}
    registry = packs.PackRegistry(tool, work, [(source, "oalang", LANGUAGE_NAME, facts)],
                                  packs.language_entries())
    registry.add_to(user)
    game = automation.Game(native, game_dir, folder,
                           ["--user-folder", str(user), "--resolution", "1280x960"])
    client = None
    try:
        endpoint = game.endpoint()
        client = automation.Client(endpoint["address"])
        hello = client.request("hello", versions=[1], client="library", token=endpoint["token"])
        require(hello.get("ok"), f"hello was answered {hello}")
        automation.wait_screen(client, "main_menu")
        drive(client, registry, user)
        client.request("quit")
        game.wait_end()
    except (automation.AutomationFailure, OSError, ValueError) as failure:
        game.stop()
        game.take_output()
        print("\n".join(f"game: {line}" for line in game.lines))
        raise automation.AutomationFailure(f"{type(failure).__name__}: {failure}") from failure
    finally:
        if client:
            client.close()
        registry.close()


def main():
    """Runs the check in a folder of its own."""
    args = native_check.arguments(__doc__, tool={"required": True, "help": "oa-tool, which packs and signs"})
    with tempfile.TemporaryDirectory() as folder:
        check(args.native, args.tool, args.game_dir, Path(folder))
    print(f"library registry check: {NAME} was installed, updated, rolled back twice and removed, "
          "and the Library and Settings offered the languages for Total Annihilation")


if __name__ == "__main__":
    native_check.run(main, "library registry check")
