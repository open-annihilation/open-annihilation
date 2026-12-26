#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Enter the War Room with a mod, a stray archive, a missing feed and a signed local offer."""

import argparse
import os
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "src/kingdoms/app/tests"))
from check_native_fark import ESCAPE, Player, automation, connect, expect, listed  # noqa: E402
from check_native_library import MOD  # noqa: E402
from check_native_switch import small_kingdoms  # noqa: E402
from check_native_update_install import serve  # noqa: E402
from check_native_updates import FEED, FILE, KEY, SIGNATURE  # noqa: E402
from native_registry import disabled_registries  # noqa: E402


# An older release signed with a disposable test key, for a current game.
CURRENT = FEED.replace("999999999", "1").replace("9.9.9", "0.0.2").encode()
CURRENT_KEY = "test-key=ed25519:MPKVbcsWIca+0oNBORxQ6q9fxGWs3uXzuKwboefp5j0="
CURRENT_SIGNATURE = (b"ed25519 test-key wfdrO+AziKYnJ57hQi3qlgbXW1grBRPrM8WC+ldG"
                     b"AwyNlEDHNIuqg/otMUXJKGRhyEmWIlMR+ZLwvraJI7SPBQ==\n")


def wait_button(player, button):
    """Require a visible, enabled button in the actual question."""
    def ready(_):
        control = listed(player.client).get(button)
        return control and control["visible"] and control["enabled"]

    try:
        player.until(button, ready)
    except automation.AutomationFailure as failure:
        shown = {name: item["text"] for name, item in listed(player.client).items() if item["visible"]}
        raise automation.AutomationFailure(f"{failure}. Visible controls: {shown}") from failure


def back_at_list(player, button):
    """The question is gone and the connection screen stays open."""
    player.until("back on the connection screen", lambda shown: shown["screen"] == "selectgame"
                 and button not in listed(player.client))


def repair(player, preferences, server):
    """Cancel leaves the choice off. Turn on reaches the file check before the feed."""
    services = "oa.expansion-services.turn-on"
    wait_button(player, services)
    player.tap("b")
    back_at_list(player, services)
    update = '"open-annihilation.update-check"'
    expect("Cancel kept Never", update + ' "never"' in preferences.read_text(encoding="utf-8"), True)
    player.press("Boneyards")
    wait_button(player, services)
    player.press(services)
    button = "oa.expansion-files.repair"
    wait_button(player, button)
    body = listed(player.client)["oa.expansion-files.body"]["text"]
    if "Ridge.ufo" not in body or "Kingdoms" not in body:
        raise automation.AutomationFailure(f"the question leaves out the game or its file: {body}")
    expect("Turn on", update + ' "automatically"' in preferences.read_text(encoding="utf-8"), True)
    expect("feed requests on a stray archive", server.asked, [])
    player.key(ESCAPE)
    back_at_list(player, button)
    player.press("Boneyards")
    wait_button(player, button)
    player.press(button)
    player.until("Game Content", lambda _: "oa.settings.content-check.check-again" in listed(player.client))


def cancel_files(player, server):
    """Cancel and Escape act while the files are read, and the next press checks them afresh."""
    cancel = "oa.expansion-check-files.cancel"
    for leave in (lambda: player.press(cancel), lambda: player.key(ESCAPE)):
        wait_button(player, cancel)
        leave()
        back_at_list(player, cancel)
        expect("feed requests after a cancelled file check", server.asked, [])
        player.press("Boneyards")
    wait_button(player, "oa.expansion-retry.try-again")
    expect("feed requests after the whole file check", server.asked, [(FILE, 0)])


def offer(player, server):
    """The retry must ask again and present the new release without entering."""
    retry = "oa.expansion-retry.try-again"
    wait_button(player, retry)
    expect("asking the missing feed", server.asked, [(FILE, 0)])
    server.files.update({FILE: FEED.encode(), FILE + ".sig": SIGNATURE.encode()})
    player.press(retry)
    wait_button(player, "oa.expansion-update.update")
    body = listed(player.client)["oa.expansion-update.body"]["text"]
    if "9.9.9" not in body:
        raise automation.AutomationFailure(f"the offer leaves out its version: {body}")
    expect("retry and signature", server.asked, [(FILE, 0), (FILE, 0), (FILE + ".sig", 0)])
    cancel = "oa.expansion-update.cancel"
    player.press(cancel)
    back_at_list(player, cancel)


def switch_mod(player, preferences, server, restore):
    """Switch off, follow the restart, leave the login screen and answer once."""
    switch = "oa.expansion-mod.switch-off"
    wait_button(player, switch)
    expect("before switching", server.asked, [(FILE, 0), (FILE + ".sig", 0)])
    player.press(switch)
    player.reach("byloginconsole")
    expect("after restarting", server.asked, [(FILE, 0), (FILE + ".sig", 0)] * 2)
    stored = preferences.read_text(encoding="utf-8")
    for item in ("kingdoms.mod-directory", "expansion.enter-once"):
        expect(item, item in stored, False)
    player.key(ESCAPE)
    later = "oa.expansion-leave.not-now"
    wait_button(player, later)
    if restore:
        player.tap("a")
        player.reach("mainmenu1", [])
    else:
        player.press(later)
        back_at_list(player, later)
    expect("restored the mod", "kingdoms.mod-directory" in preferences.read_text(encoding="utf-8"), restore)
    expect("cleared the reminder", "expansion.switched-" in preferences.read_text(encoding="utf-8"), False)


def check(game, server, folder, size, case, language):
    """One run with its own installation or the installed game, on the dummy drivers."""
    server.asked.clear()
    server.files.clear()
    disabled_registries(folder / "player" / "Registries.yaml")
    stray = case == "repair"
    stored = ""
    key = KEY
    resumed = case == "offer" and language == "en"
    if resumed:
        stored = '"open-annihilation.kingdoms.expansion.enter-once" "1"\n'
    if case == "mod":
        mod = folder / "player" / "Mods" / "tak-ridge"
        mod.mkdir(parents=True)
        (mod / "oamod.yaml").write_text(MOD, encoding="utf-8")
        stored = f'"open-annihilation.kingdoms.mod-directory" "{mod.as_posix()}"\n'
        key = CURRENT_KEY
        server.files.update({FILE: CURRENT, FILE + ".sig": CURRENT_SIGNATURE})
    install = small_kingdoms(folder) if stray else Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    mode = "never" if stray else "when-asked"
    preferences = folder / "preferences.conf"
    preferences.write_text(
        'open-annihilation-preferences 1\n'
        + ('' if case == "unrecorded" else '"open-annihilation.first-run" "done"\n') +
        f'"open-annihilation.language" "{language}"\n'
        f'"open-annihilation.update-check" "{mode}"\n'
        '"open-annihilation.content-updates" "library"\n' + stored, encoding="utf-8")
    run = automation.Game(
        game, install, folder,
        ["--game", "kingdoms", "--user-folder", str(folder / "player"),
         "--preferences-file", str(preferences), "--resolution", size,
         "--boneyards-server", "127.0.0.1", *(["--updated-from", "0.0.1"] if resumed else []),
         "--update-feed", f"http://127.0.0.1:{server.server_port}{FILE}", "--update-key", key],
        profile=False)
    client = None
    try:
        client = connect(run)
        player = Player(client, run)
        if resumed:
            player.reach("selectgame")
            expect("used the request", "expansion.enter-once" in preferences.read_text(encoding="utf-8"), False)
        else:
            player.reach("mainmenu1", [])
            player.press("PlayPlayer")
            player.reach("selectgame")
            expect("checks before the War Room", server.asked, [])
            if stray:
                (install / "Ridge.ufo").write_bytes(b"stray archive")
            player.press("Boneyards")
        if stray:
            repair(player, preferences, server)
        elif case == "mod":
            switch_mod(player, preferences, server, size == "1280x960")
        elif case == "cancel":
            cancel_files(player, server)
        elif case == "unrecorded":
            # No check ever starts before the welcome is recorded, so Try again could never help.
            player.reach("byloginconsole")
            expect("feed requests before the welcome", server.asked, [])
        else:
            offer(player, server)
        client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
        run.wait_end()
        if case not in ("mod", "unrecorded") and any("War Room: session opened" in line for line in run.lines):
            raise automation.AutomationFailure("a refused or cancelled check opened the War Room")
        print(size, language, case, "passed", flush=True)
    except Exception:
        run.take_output()
        print("\n".join(run.lines[-40:]), file=sys.stderr)
        raise
    finally:
        if client is not None:
            client.close()
        run.stop()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    args = parser.parse_args()
    server = serve({})
    try:
        with tempfile.TemporaryDirectory() as folder:
            check(args.game, server, Path(folder), "640x480", "unrecorded", "en")
        for size in ("640x480", "1280x960"):
            with tempfile.TemporaryDirectory() as folder:
                check(args.game, server, Path(folder), size, "cancel", "en")
            for language in ("en", "de", "fr", "es", "it"):
                for case in ("mod", "repair", "offer"):
                    with tempfile.TemporaryDirectory() as folder:
                        check(args.game, server, Path(folder), size, case, language)
    finally:
        server.shutdown()
        server.server_close()


if __name__ == "__main__":
    main()
