#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Settings' Updates in Kingdoms, with a feed on this machine.

A server on 127.0.0.1 offers release 9.9.9 in a signed feed. Kingdoms at its
main menu reads it by itself, once, and asks about it over the menu. A copy
that can update itself offers Later and a download in Settings. Another
copy offers OK and names the release in Settings without a download.
Never, chosen in the list, changes the words under Check for updates at
once. OK stores it, and the next start asks the server for nothing.
"""

import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import tempfile
import threading

from battle_steps import key
from check_native_display import Player
from check_native_overlay import GEAR, OK
from check_native_settings import last_dialog

UPDATES = "settings.nav.updates"
CHECK = "settings.update-check"
LATER = "prompt.later"
NOTICE_OK = "update-notice.ok"
DOWNLOAD = "settings.update-status.download"
FILE = "/v1/engine/stable-2.json"
PACKAGE = {"file": "engine.zip", "size": 1, "sha256": "0" * 63 + "1",
           "mirrors": ["http://127.0.0.1/v1/engine/"]}
FEED = json.dumps({"feed": 1, "channel": "stable", "releases": [{
    "release": 999999999, "version": "9.9.9", "date": "2026-10-25", "from": "0.0.1",
    "packages": {name: PACKAGE for name in (
        "linux-x86_64", "linux-arm64", "linux-armhf", "macos-universal", "windows-x64")}}]})
# FEED signed once with the first key of the signature's own published
# examples, which every copy of this check can trust and nothing else does.
KEY = "test-key=ed25519:11qYAYKxCrfVS/7TyWQHOg7hcvPapiMlrwIaaPcHURo="
SIGNATURE = ("ed25519 test-key "
             "tJCW/p9uatzbkstG2r7Qg6fe4XEUARKybcb6MD4ZP7M7"
             "UFdVeRwdmxuyFDQ6tJGnMmxzQGmsqv8j7S2wjz65Ag==\n")
WORDS = {
    "automatically": "at every start and every hour while it runs",
    "never": "OA doesn't look for a newer Open Annihilation.",
}


def serve():
    """Serves the feed on this machine; the server's asked list holds each request."""
    files = {FILE: FEED, FILE + ".sig": SIGNATURE}

    class Handler(BaseHTTPRequestHandler):
        """Answers GET for the two files."""

        def do_GET(self):  # pylint: disable=invalid-name
            """Sends a file, or 404."""
            self.server.asked.append(self.path)
            body = files.get(self.path, "").encode()
            self.send_response(200 if body else 404)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, format, *args):  # pylint: disable=redefined-builtin
            """Keeps the check's output to its own lines."""

    server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    server.asked = []
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server


def lines(shown):
    """The last dialog's lines, joined as a player reads them."""
    return " ".join(line.removeprefix("Dialog line ") for line in last_dialog(shown).splitlines()
                    if line.startswith("Dialog line "))


def require_words(shown, chosen):
    """The page has the words of the choice, and none of another's."""
    said = lines(shown)
    for word, text in WORDS.items():
        if (text in said) != (word == chosen):
            shown.fail(f"with {chosen} the page {'says' if text in said else 'does not say'} {text!r}")


def main():
    """Check the offer, the Updates page and the next start."""
    reader = argparse.ArgumentParser(description=__doc__)
    reader.add_argument("--keep", type=Path, help="a folder for the windows' pictures")
    reader.add_argument("--self-update", choices=("0", "1"), required=True, help="whether this build can update itself")
    reader.add_argument("game", help="open-annihilation")
    options = reader.parse_args()
    if options.keep:
        options.keep.mkdir(parents=True, exist_ok=True)
    server = serve()
    feed = ("--update-feed", f"http://127.0.0.1:{server.server_address[1]}{FILE}", "--update-key", KEY)
    with tempfile.TemporaryDirectory() as folder:
        player = Player(options.game, folder, options.keep, "updates",
                        '"open-annihilation.screen-size" "1600x1200"',
                        '"open-annihilation.first-run" "done"')
        text = player.preferences.read_text(encoding="utf-8")
        player.preferences.write_text(
            "".join(line + "\n" for line in text.splitlines() if "update-check" not in line),
            encoding="utf-8")
        wait = [None] * 90
        opened = player.play("open", [GEAR])
        asked = player.play("asked", [*wait, None], *feed)
        if "OPEN ANNIHILATION VERSION 9.9.9 AVAILABLE" not in lines(asked):
            asked.fail("the main menu does not ask about the release the server offers")
        if server.asked != [FILE, FILE + ".sig"]:
            asked.fail(f"the start asked the server for {server.asked}")
        self_update = options.self_update == "1"
        ignored = [key(27, 41), key(110, 17), key(121, 28)]
        still_open = player.play("unanswered", [*wait, *ignored, None], *feed)
        if (LATER if self_update else NOTICE_OK) not in still_open.controls:
            still_open.fail("Escape, N or Y dismissed the release question")
        answer = [] if self_update or "update-notice.page" not in asked.controls else key(9, 43)
        page = [*wait, answer + key(32, 44), GEAR, opened.press(UPDATES)]
        found = player.play("found", [*page, None], *feed)
        require_words(found, "automatically")
        if "9.9.9" not in lines(found):
            found.fail("the page does not name the release the server offers")
        if (DOWNLOAD in found.controls) != self_update:
            found.fail(f"expected Download with self-update enabled only, got {found.controls}")
        never = [*page, found.press(CHECK + ".never" if CHECK + ".never" in found.controls else CHECK, 8)]
        if CHECK + ".never" not in found.controls:
            never.append(player.play("list", never, *feed).press(CHECK + ".never"))
        require_words(player.play("never", [*never, None], *feed), "never")
        kept = player.play("kept", [*never, found.press(OK), None], *feed)
        if player.stored('"open-annihilation.update-check"') != "never":
            kept.fail("OK did not store Never")
        server.asked.clear()
        after = player.play("next start", [*wait, GEAR, opened.press(UPDATES), None], *feed)
        require_words(after, "never")
        if server.asked or "9.9.9" in lines(after):
            after.fail(f"with Never the start asked the server for {server.asked}")
    server.shutdown()
    print("Updates: 9.9.9 found and asked about by itself, Never says so at once and asks for nothing")


if __name__ == "__main__":
    main()
