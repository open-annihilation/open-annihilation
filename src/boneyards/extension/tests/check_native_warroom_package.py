#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Enter Kingdoms against the local catalogue used by Total Annihilation's entry.

The last two visits find the same registry as one the game ships with, in the
registries folder beside the program. A recording must not ask it. A run that
ends after so many frames must, and fetches the package it lists.
"""

import argparse
import os
from pathlib import Path
import shutil
import sys
import tempfile
import threading
import time
import zipfile

import check_native_boneyards_entry as entry

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "kingdoms/app/tests"))
from check_native_fark import Player, automation, connect, expect, listed, pictured  # noqa: E402


class Handler(entry.CountingHandler):
    """Hold a package for Cancel, without delaying the catalogue or update feed."""

    release = threading.Event()
    requested = threading.Event()
    asked = []

    def do_GET(self):
        self.asked.append(self.path)
        if self.path.endswith(".oaexp"):
            self.requested.set()
            if not self.release.wait(60):
                self.send_error(408)
                return
        super().do_GET()


def servers(revision):
    """The list a package offers at login; each release names another server."""
    return f"yard{revision}\texample.invalid\t2\tYard {revision}\tD\tUS East\r\n"


def publish(site, revision, case):
    """Sign a real listing, optionally serving another game's manifest or damaged bytes."""
    folder = site.work / f"{case}-{revision}"
    folder.mkdir()
    other = case in ("foreign", "mismatch")
    game, key = ("totala", "boneyards") if other else ("kingdoms", "kingdoms-boneyards")
    version = "2" if revision == 2 else "1"
    entry.stage_expansion(None, folder, [], revision, game, key, version)
    package = folder / "entry.oaexp"
    with zipfile.ZipFile(package, "w") as archive:
        archive.write(folder / "oaexp.yaml", "oaexp.yaml")
        archive.writestr("Boneyards/version.txt", f"{version}\n")
        archive.writestr("Boneyards/server.byd", servers(revision))
    if case == "mismatch":
        game, key = "kingdoms", "kingdoms-boneyards"
    digest = entry.publish_catalogue(
        site.arguments.tool, site.serve_dir, site.key, site.passphrase, package, revision,
        game=game, package_id=key, version=version)
    if case == "damaged":
        (site.serve_dir / "v1/p" / (digest + ".oaexp")).write_bytes(b"!" * package.stat().st_size)
    return digest


def ship_registry(site):
    """A copy of the program whose only built-in registry is the local one."""
    built = site.arguments.game.resolve()
    folder = site.work / "program"
    (folder / "registries").mkdir(parents=True)
    try:
        os.link(built, folder / built.name)
    except OSError:
        shutil.copy2(built, folder / built.name)
    for name in ("fonts", "languages", "brains"):
        (folder / name).symlink_to(built.parent / name)
    shutil.copy2(site.serve_dir / "registry.yaml", folder / "registries/local.yaml")
    return folder / built.name


def visit(site, arguments, case, program=None, offered=None):
    """Press the War Room button, then inspect the actual login or failure prompt.

    With a list given as offered, the picture of the first server's row is added to it.
    """
    work = site.work
    (work / "endpoint/automation.json").unlink(missing_ok=True)
    run = automation.Game(program or site.arguments.game, Path(os.environ["OA_KINGDOMS_GAME_DIR"]), work,
                          arguments, profile=False)
    client = None
    try:
        client = connect(run)
        player = Player(client, run)
        player.reach("mainmenu1", [])
        player.press("PlayPlayer")
        player.reach("selectgame")
        player.press("Boneyards")
        if case == "cancel":
            button = "oa.expansion-fetch.cancel"
            player.until("a cancellable fetch", lambda _: Handler.requested.is_set()
                         and button in listed(client))
            player.press(button)
            player.until("connection list", lambda shown: shown["screen"] == "selectgame"
                         and button not in listed(client))
        elif case in ("damaged", "mismatch"):
            body = "oa.prompt.body"
            player.until("a failed package", lambda _: body in listed(client))
            message = listed(client)[body]["text"]
            if case == "mismatch" and "not one of the game's expansions" not in message:
                raise automation.AutomationFailure(message)
            if case == "damaged" and "catalogue promised" not in message:
                raise automation.AutomationFailure(message)
        else:
            if case == "challenge":
                code = "oa.challenge.code"
                player.until("a registry check", lambda _: code in listed(client)
                             or "oa.prompt.body" in listed(client))
                expect("code", listed(client).get(code, {}).get("text"), site.registry.code)
                expect("package before confirmation", entry.fetched_count(), 0)
                site.registry.answer_check()
            player.reach("byloginconsole")
            if offered is not None:
                time.sleep(1)  # the box opens over a few frames
                offered.append(pictured(client, region=[130, 257, 118, 18], space="game")[1])
        client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
        run.wait_end()
        opened = any("War Room: session opened" in line for line in run.lines)
        expect(case, opened, case not in ("cancel", "damaged", "mismatch"))
        return "\n".join(run.lines)
    except Exception:
        run.take_output()
        print("\n".join(run.lines[-30:]), file=sys.stderr)
        raise
    finally:
        Handler.release.set()
        if client:
            client.close()
        run.stop()


def check(site):
    work = site.work
    prefs = work / "prefs.conf"
    entry.write_preferences(prefs, False)
    with prefs.open("a", encoding="utf-8") as out:
        out.write('"open-annihilation.update-check" "when-asked"\n'
                  '"open-annihilation.content-updates" "library"\n')
    install = work / "update"
    install.mkdir()
    feed = entry.feed_arguments(site, install)
    arguments = ["--game", "kingdoms", "--user-folder", str(work / "user"),
                 "--preferences-file", str(prefs), *feed]
    Handler.release.set()
    publish(site, 1, "foreign")
    visit(site, arguments, "foreign")
    expect("only the other game listed", entry.fetched_count(), 0)
    marker = site.folder / "Boneyards/version.txt"
    kept = marker.with_name("player.txt")
    offered = []
    for revision in (1, 2):
        digest = publish(site, revision, "install")
        for attempt in ("install", "again"):
            output = visit(site, arguments, attempt)
            expect("package fetches", entry.fetched_count(), revision)
            expect("record", entry.recorded_package(site.folder), (digest, revision))
            expect("installed bytes", marker.read_text(), f"{revision}\n")
            expect("installed servers", marker.with_name("server.byd").read_text(newline=""),
                   servers(revision))
            source = f"War Room: using Boneyards version {revision} from {marker}"
            expect("War Room version and folder", source in output, True)
            expect("no mod or repair question", "OA screen expansion-mod" in output or
                   "OA screen expansion-files" in output, False)
            if attempt == "again":
                # Without a server on the command line, the login box offers the package's.
                named = arguments.index("--boneyards-server")
                visit(site, arguments[:named] + arguments[named + 2:], attempt, offered=offered)
            if revision == 1 and attempt == "install":
                kept.write_bytes(entry.WAR_MAP)
            expect("player file", kept.read_bytes(), entry.WAR_MAP)
            print(revision, attempt, "passed", flush=True)
    expect("each release's own server in the login box", len(set(map(bytes, offered))), 2)
    for revision, case in enumerate(("damaged", "mismatch", "cancel"), 3):
        publish(site, revision, case)
        Handler.requested.clear()
        if case == "cancel":
            Handler.release.clear()
        visit(site, arguments, case)
        expect(case, Handler.requested.is_set(), True)
        expect("old record", entry.recorded_package(site.folder), (digest, 2))
        expect("old file", marker.read_bytes(), b"2\n")
        expect("other game", (work / "user/Expansions/totala").exists(), False)
        print(case, "passed", flush=True)
    check_shipped(site, prefs, feed)

    checked = entry.Fixture(site.arguments, work / "checked", tokens=True, game="kingdoms")
    try:
        entry.reset_fetched()
        digest = publish(checked, 1, "challenge")
        checked.registry.files[digest] = "oaexp"
        checked.registry.ask_for_check("HXQ7-4KP2")
        visit(checked, ["--game", "kingdoms", "--user-folder", str(checked.work / "user"),
                        "--preferences-file", str(prefs), *feed], "challenge")
        expect("confirmed download", entry.fetched_count(), 1)
        expect("confirmed package", entry.recorded_package(checked.folder), (digest, 1))
    finally:
        checked.close()


def check_shipped(site, prefs, feed):
    """Only a run that plays asks a registry the game ships with."""
    Handler.release.set()
    digest = publish(site, 6, "shipped")
    program = ship_registry(site)
    user = site.work / "shipped-user"
    installed = user / "Expansions/kingdoms/kingdoms-boneyards"
    arguments = ["--game", "kingdoms", "--user-folder", str(user),
                 "--preferences-file", str(prefs), *feed]
    for case, extra, fetches in (
            ("recording", ["--boneyards-replay", str(site.arguments.replay)], 0),
            ("unattended", ["--frames", "1000000"], 1)):
        entry.reset_fetched()
        Handler.asked.clear()
        visit(site, [*arguments, *extra], case, program)
        expect(f"{case} asks the built-in registry", "/v1/catalogue.json" in Handler.asked,
               fetches == 1)
        expect(f"{case} package fetches", entry.fetched_count(), fetches)
        expect(f"{case} record", entry.recorded_package(installed),
               (digest, 6) if fetches else None)
        print(case, "passed", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("tool", type=Path)
    parser.add_argument("replay", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as work:
        site = entry.Fixture(args, Path(work), game="kingdoms", handler=Handler)
        try:
            check(site)
        finally:
            site.close()


if __name__ == "__main__":
    main()
