#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The report of a check for a new release names the game that was open.

A server on this machine serves a signed feed that names its own address for
reports, and offers nothing newer. Kingdoms at its main menu checks by itself
and reports `tak`, once. The server refuses that report, and the menu shows
nothing of it. With Check for updates at Never nothing is asked and nothing
is sent.

With --totala-dir the player starts one game with a feed that names no
address, goes to the other from the Library in the same program, and the
feed then names one: the report names the game played now. Back in the first
game its check is inside the hour of that report, and sends none.
"""

import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import threading
import time

import check_native_fark as fark
from check_native_update_install import FEED, LINUX_PACKAGE, STORED, automation, expect, helper, tool, wait_for

PINGS = "/v1/engine/pings"
REGISTRY = "report-check"
INSTALL_ID = "7f3a90d2-1b2c-4d5e-8f90-a1b2c3d4c91e"
SKIPPED = 77
QUIET_SECONDS = 3
PACKAGE_ID = {"darwin": "macos-universal", "win32": "windows-x64"}.get(sys.platform, LINUX_PACKAGE)


class Service:
    """The feed's server: what it was asked for, and the reports it was sent."""

    def __init__(self, oa_tool, scratch):
        service = self

        class Handler(BaseHTTPRequestHandler):
            """Answers GET for the feed and POST for the reports."""

            def do_GET(self):  # pylint: disable=invalid-name
                """Sends a file, or 404."""
                body = service.files.get(self.path)
                self.answer(404 if body is None else 200, body or b"")
                service.asked.append(self.path)

            def do_POST(self):  # pylint: disable=invalid-name
                """Keeps a report, and takes or refuses it."""
                body = self.rfile.read(int(self.headers["Content-Length"])).decode()
                service.reports.append((self.path, body))
                self.answer(service.status, b"")

            def answer(self, status, body):
                """Sends a status and a body."""
                self.send_response(status)
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            def log_message(self, format, *args):  # pylint: disable=redefined-builtin
                """Keeps the check's output to its own lines."""

        self.asked, self.reports, self.status, self.files = [], [], 204, {}
        self.server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        self.address = f"http://127.0.0.1:{self.server.server_address[1]}"
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        phrase, key = scratch / "passphrase", scratch / "key"
        phrase.write_text(helper.PASSPHRASE, encoding="utf-8")
        made = tool(oa_tool, "catalogue", "keygen", "--id", "check", "--out", key, "--passphrase-file", phrase)
        self.key = "check=" + helper.public_key(made)
        self.feeds = {}
        for name, ping in (("silent", {}), ("reported", {"ping": {"url": self.address + PINGS,
                                                                  "registry": REGISTRY}})):
            feed = scratch / f"{name}.json"
            feed.write_text(json.dumps({"feed": 1, "channel": "stable", **ping, "releases": [{
                "release": 1, "version": "0.0.1", "date": "2026-12-24", "from": "0.0.1",
                "packages": {PACKAGE_ID: {"file": "engine.zip", "size": 1, "sha256": "0" * 63 + "1",
                                          "mirrors": [self.address + "/v1/engine/"]}}}]}), encoding="utf-8")
            tool(oa_tool, "engine-feed", "sign", "--key", key, "--passphrase-file", phrase, feed)
            self.feeds[name] = {FEED: feed.read_bytes(), FEED + ".sig": Path(f"{feed}.sig").read_bytes()}

    def serve(self, name, status=204):
        """Serves one of the feeds from now on, with nothing asked or reported yet."""
        self.files, self.status = self.feeds[name], status
        self.asked.clear()
        self.reports.clear()

    def checked(self):
        """Waits until a game has fetched the feed and its signature."""
        wait_for("check for a release", lambda: FEED + ".sig" in self.asked)


class Run:
    """One program, started in one of the games, and its player."""

    def __init__(self, native, scratch, service, start, folder, stored):
        scratch.mkdir()
        preferences = scratch / "player.conf"
        lines = [*STORED, f'"open-annihilation.last-game" "{start}"', *stored]
        preferences.write_text("\n".join(lines) + "\n", encoding="utf-8")
        named = ["--game", "kingdoms"] if folder == os.environ["OA_KINGDOMS_GAME_DIR"] else []
        self.game = automation.Game(native, folder, scratch, [
            *named, "--resolution", "1280x960", "--user-folder", str(scratch / "player"),
            "--update-feed", service.address + FEED, "--update-key", service.key,
            "--preferences-file", str(preferences)])
        try:
            self.player = fark.Player(fark.connect(self.game), self.game)
            self.player.reach("main_menu" if start == "totala" else "mainmenu1", [])
        except Exception:
            self.stop()
            raise

    def __enter__(self):
        return self

    def __exit__(self, kind, value, trace):
        if kind is None:
            client = self.player.client
            client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
            self.game.wait_end()
        else:
            self.stop()

    def stop(self):
        """Ends a run that failed, and prints what it wrote."""
        self.game.stop()
        time.sleep(0.2)
        self.game.take_output()
        print("\n".join(self.game.lines[-40:]), file=sys.stderr)

    def logged(self, line):
        """Waits for a line of the game's log."""
        def found():
            self.game.take_output()
            return any(line in written for written in self.game.lines)
        wait_for(f"line {line!r}", found)

    def controls(self):
        """The names of what the player can see."""
        return sorted(control["name"] for control in self.player.client.ask("controls")["controls"]
                      if control["visible"])

    def go_to(self, game, menu):
        """Goes to the other game from the Library."""
        self.player.press("oa.button")
        self.player.press(f"oa.library.games.{game}.play")
        self.player.press("oa.game-switch.play")
        self.player.reach(menu, [])


def report(version, game, install_id=""):
    """The one report the server is sent for an automatic check."""
    return [(PINGS, json.dumps({"version": version, "platform": PACKAGE_ID, "channel": "stable",
                                "install_id": install_id, "trigger": "automatic", "game": game},
                               separators=(",", ":")))]


def kingdoms(native, scratch, service, version):
    """Never, then a report that is refused."""
    folder = os.environ["OA_KINGDOMS_GAME_DIR"]
    service.serve("reported")
    with Run(native, scratch / "never", service, "kingdoms", folder,
             ['"open-annihilation.update-check" "never"']) as run:
        time.sleep(QUIET_SECONDS)
        expect("requests and reports at Never", (service.asked, service.reports), ([], []))
        menu = run.controls()
    service.serve("reported", status=400)
    with Run(native, scratch / "refused", service, "kingdoms", folder,
             [f'"open-annihilation.install-id.{REGISTRY}" "{INSTALL_ID}"']) as run:
        run.logged("the report failed: the server answered 400")
        time.sleep(QUIET_SECONDS)
        expect("Kingdoms' report", service.reports, report(version, "tak", INSTALL_ID))
        expect("the menu after a refused report", (run.player.screen()["dialogs"], run.controls()), ([], menu))
    print("Kingdoms reported tak once, showed nothing of a refusal, and at Never sent nothing")


def switched(native, scratch, service, version, totala):
    """Each game's report after the player came to it from the other."""
    off = [f'"open-annihilation.install-id.{REGISTRY}" "off"']
    menus = {"totala": "main_menu", "kingdoms": "mainmenu1"}
    for start, other, name in (("totala", "kingdoms", "tak"), ("kingdoms", "totala", "ta")):
        service.serve("silent")
        # Naming a game on the command line would lock the Library's rows.
        with Run(native, scratch / start, service, start, totala, off) as run:
            service.checked()
            expect(f"reports to a feed that names no address, in {start}", service.reports, [])
            service.serve("reported")
            run.go_to(other, menus[other])
            run.logged("update check: reported (204)")
            expect(f"the report in {other}", service.reports, report(version, name))
            service.asked.clear()
            run.go_to(start, menus[start])
            service.checked()
            time.sleep(QUIET_SECONDS)
            expect(f"the reports back in {start}", service.reports, report(version, name))
        print(f"{start} to {other} in one program: the report names {name}")


def main():
    """Runs Kingdoms' part, or the switches with both games."""
    reader = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    reader.add_argument("--tool", required=True, type=Path, help="oa-tool, which signs the feed")
    reader.add_argument("--totala-dir", help="Total Annihilation's folder, for the switches")
    reader.add_argument("native", type=Path, help="open-annihilation")
    options = reader.parse_args()
    line = subprocess.run([*automation.RUNNER, options.native, "--version"],
                          capture_output=True, text=True, check=True).stdout
    found = re.search(r"Annihilation v?(\d+\.\d+\.\d+)(\S*)", line)
    if found[2]:
        print(f"{line.strip()}: a build whose version has a label reports nothing")
        sys.exit(SKIPPED)
    with tempfile.TemporaryDirectory(prefix="oa-update-report-") as folder:
        scratch = Path(folder).resolve()
        service = Service(options.tool, scratch)
        try:
            if options.totala_dir:
                switched(options.native, scratch, service, found[1], options.totala_dir)
            else:
                kingdoms(options.native, scratch, service, found[1])
        except automation.AutomationFailure as failure:
            sys.exit(str(failure))
        finally:
            service.server.shutdown()


if __name__ == "__main__":
    main()
