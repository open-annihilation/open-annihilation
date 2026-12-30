#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Kingdoms downloads a release, installs it, comes back, and goes back to the kept one.

A server on this machine offers a release in a feed signed with a key made for
the run, and sends its package slowly. The question at Kingdoms' main menu
names the release. Download update shows the pill, drawn on the menu; Pause
stops the server's bytes, Tab goes from the menu's buttons to the pill and Enter
opens the update centre, and Resume asks for the rest alone. Install and restart closes the game,
and oa-update puts the package's files in a plain folder in place of the ones
there and starts Kingdoms again, which reaches its main menu and so confirms
the version.

The next start says what it was updated from. A second release is
downloaded and scheduled for the quit, then the player chooses to go back.
Roll back... asks, the game closes, and the old files are back
under a Kingdoms that was told so.

On Linux the game can also be a Windows x64 build. Set OA_TEST_RUNNER to
wine and give --tool the host's oa-tool.
"""

import argparse
from collections import Counter
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
import platform
from pathlib import Path
import re
import signal
import subprocess
import sys
import tempfile
import threading
import time
import zipfile

import check_native_fark as fark
from check_native_fark import Failure, expect

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import check_native_automation as automation  # noqa: E402
import check_update_helper as helper  # noqa: E402

FEED = "/v1/engine/stable-2.json"
PACKAGE = "/v1/engine/engine.zip"
RELEASE = 999999999
LINUX_PACKAGE = {"x86_64": "linux-x86_64", "aarch64": "linux-arm64"}.get(platform.machine(), "linux-armhf")
FILLING = 6 * 1024 * 1024
PIECE = 128 * 1024
PIECE_SECONDS = 0.06
TAB, SPACE, LEFT = 43, 44, 80
PREFERENCES = "player.conf"
STORED = ("open-annihilation-preferences 1",
          '"open-annihilation.first-run" "done"',
          '"open-annihilation.content-updates" "never"')


def serve(files):
    """Serves the files, the package a piece at a time from the byte asked for."""

    class Handler(BaseHTTPRequestHandler):
        """Answers GET, with Range for the package."""

        def do_GET(self):  # pylint: disable=invalid-name
            """Sends a file, or 404."""
            body = self.server.files.get(self.path)
            asked = re.match(r"bytes=(\d+)-", self.headers.get("Range", ""))
            start = int(asked[1]) if asked and body else 0
            self.server.asked.append((self.path, start))
            self.send_response(404 if body is None else 206 if asked else 200)
            if asked and body:
                self.send_header("Content-Range", f"bytes {start}-{len(body) - 1}/{len(body)}")
            self.send_header("Content-Length", str(len(body or b"") - start))
            self.end_headers()
            for at in range(start, len(body or b""), PIECE):
                try:
                    self.wfile.write(body[at:at + PIECE])
                except OSError:
                    return
                if self.path == PACKAGE:
                    self.server.sent = min(at + PIECE, len(body))
                    time.sleep(PIECE_SECONDS)

        def log_message(self, format, *args):  # pylint: disable=redefined-builtin
            """Keeps the check's output to its own lines."""

    server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    server.files, server.asked, server.sent = files, [], 0
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server


def tool(*arguments):
    """Runs oa-tool and returns what it wrote."""
    done = helper.run([str(argument) for argument in arguments])
    if done.returncode:
        raise Failure(f"oa-tool {arguments[1]} {arguments[2]} exited {done.returncode}")
    return done.stdout


def publish(oa_tool, scratch, version, package_id, release=RELEASE):
    """Makes a key, a package and the feed that offers it; returns the server and the key."""
    archive = scratch / "engine.zip"
    with zipfile.ZipFile(archive, "w") as package:
        for name, body in {**helper.NEW, "filling.bin": os.urandom(FILLING)}.items():
            package.writestr(f"open-annihilation-v{version}-{package_id}/{name}", body)
    server = serve({PACKAGE: archive.read_bytes()})
    mirror = f"http://127.0.0.1:{server.server_address[1]}/v1/engine/"
    entry = {"file": "engine.zip", "size": archive.stat().st_size,
             "sha256": hashlib.sha256(archive.read_bytes()).hexdigest(), "mirrors": [mirror]}
    feed = scratch / "stable-2.json"
    feed.write_text(json.dumps({"feed": 1, "channel": "stable", "releases": [{
        "release": release, "version": version, "date": "2026-12-24", "from": "0.0.1",
        "notes": {"en": ["Wider bars"]}, "packages": {package_id: entry}}]}),
        encoding="utf-8")
    phrase, key = scratch / "passphrase", scratch / "key"
    phrase.write_text(helper.PASSPHRASE, encoding="utf-8")
    made = tool(oa_tool, "catalogue", "keygen", "--id", "check", "--out", key, "--passphrase-file", phrase)
    tool(oa_tool, "engine-feed", "sign", "--key", key, "--passphrase-file", phrase, feed)
    server.files[FEED] = feed.read_bytes()
    server.files[FEED + ".sig"] = Path(f"{feed}.sig").read_bytes()
    return server, "check=" + helper.public_key(made)


def started_again(scratch):
    """The games oa-update started for this check: their process ids and command lines.

    A game this check starts itself has --fark. One whose package was refused
    is started with neither of the helper's flags."""
    listed = subprocess.run(["ps", "-axww", "-o", "pid=,args="], capture_output=True, text=True, check=True)
    found = []
    for line in listed.stdout.splitlines():
        pid, _, words = line.strip().partition(" ")
        # Wine spells an absolute path on its Z drive.
        words = words.replace("\\", "/").replace('"', "").replace("Z:/", "/")
        if str(scratch) in words and "--game kingdoms" in words and "--fark" not in words:
            found.append((int(pid), words))
    return found


def wait_for(what, met, seconds=fark.TIMEOUT):
    """Waits until a condition gives something, and returns it."""
    deadline = time.monotonic() + seconds
    while not (found := met()):
        if time.monotonic() > deadline:
            raise Failure(f"no {what} within {seconds:.0f} s")
        time.sleep(0.05)
    return found


class Run:
    """One start of Kingdoms that this check drives."""

    def __init__(self, options, scratch, server, key, *arguments):
        # The start before this one left its own.
        (scratch / "endpoint/automation.json").unlink(missing_ok=True)
        self.game = automation.Game(
            options.native, os.environ["OA_KINGDOMS_GAME_DIR"], scratch,
            ["--game", "kingdoms", "--resolution", "1280x960", "--user-folder", str(scratch / "player"),
             "--update-feed", f"http://127.0.0.1:{server.server_address[1]}{FEED}", "--update-key", key,
             "--update-install-folder", str(scratch / "install"),
             # The game's own file, kept from one start to the next.
             "--preferences-file", str(scratch / PREFERENCES), *arguments])
        try:
            self.client = fark.connect(self.game)
        except Exception:
            self.stop()
            raise

    def stop(self):
        """Ends a run that failed, and prints what it wrote."""
        self.game.stop()
        self.game.take_output()
        print("\n".join(self.game.lines[-40:]), file=sys.stderr)

    def control(self, name):
        """A control by its name, or None."""
        for control in self.client.ask("controls")["controls"]:
            if control["name"] == name and control["visible"]:
                return control
        return None

    def shown(self, name):
        """Waits for a control, and returns its place."""
        try:
            return wait_for(name, lambda: self.control(name))["rect"]
        except Failure as failure:
            raise Failure(f"{failure}: {self.names()}") from None

    def names(self):
        """Every visible control's name."""
        return [control["name"] for control in self.client.ask("controls")["controls"] if control["visible"]]

    def press(self, name):
        """Waits for a control and clicks it."""
        x, y, width, height = self.shown(name)
        self.client.ask("input", events=automation.click_events(x + width // 2, y + height // 2))

    def key(self, scancode):
        """Presses a key."""
        self.client.ask("input", events=[{"kind": kind, "scancode": scancode} for kind in ("key_down", "key_up")])

    def drawn(self, name):
        """Whether a button's face is in the window's picture: most of it is one colour."""
        _, pixels = fark.pictured(self.client, region=self.shown(name), space="game")
        colours = Counter(pixels[at:at + 3] for at in range(0, len(pixels), 3))
        return colours.most_common(1)[0][1] > len(pixels) / 3 * 0.4

    def answer(self, name, *steps, closes=False):
        """Choose by keyboard. A restart can close the endpoint before it answers."""
        self.shown(name)
        self.key(fark.ESCAPE)
        for step in steps:
            self.key(step)
        self.shown(name)
        if closes:
            self.client.send_raw(automation.encode({
                "id": self.client.next_id + 1, "op": "input",
                "events": [{"kind": "key_down", "scancode": fark.ENTER}]}))
            self.game.wait_end()
        else:
            self.key(SPACE)


def close_by_click(client, game, rect):
    """A click that closes the game can close the endpoint before it answers."""
    x, y, width, height = rect
    client.send_raw(automation.encode({
        "id": client.next_id + 1, "op": "input",
        "events": automation.click_events(x + width // 2, y + height // 2)}))
    game.wait_end()


def confirmed(state_file):
    """The state oa-update keeps, once a start at the main menu has confirmed it."""
    if not state_file.is_file():
        return None
    try:
        state = json.loads(state_file.read_text(encoding="utf-8"))
    except ValueError:
        return None
    return state if state["confirmed"] else None


def came_back(scratch, flag):
    """Waits for the Kingdoms the helper started, and ends it once it is confirmed."""
    # A restored version is already marked confirmed before the helper
    # starts it. Wait for the system to accept the start, too.
    log = scratch / "data/updates/oa-update.log"
    started = b"started the kept version" if flag == "--rolled-back-from" else b"started the new version"
    wait_for("successful restart", lambda: log.is_file() and started in log.read_bytes().splitlines())
    pid, words = wait_for("start by the helper", lambda: started_again(scratch))[0]
    for wanted in (flag, f"--data-dir {scratch / 'data'}", f"--game-dir {os.environ['OA_KINGDOMS_GAME_DIR']}",
                   "--skip-intro", "--mute"):
        if wanted not in words:
            raise Failure(f"the game was started again without {wanted}: {words}")
    state = wait_for("confirmed version", lambda: confirmed(scratch / "data/updates/state.json"))
    os.kill(pid, signal.SIGKILL)
    wait_for("end of the started game", lambda: not started_again(scratch))
    return state


def install(run, scratch, server):
    """Asks, downloads with a pause, installs and restarts."""
    run.answer("oa.prompt.update", TAB, TAB)
    run.press("oa.update-pill.pause")
    run.shown("oa.update-pill.resume")
    time.sleep(1)
    held = server.sent
    time.sleep(1)
    expect("the bytes sent while paused", server.sent, held)
    if held >= FILLING:
        raise Failure("the package had arrived before the pause")
    expect("the pill's button drawn", run.drawn("oa.update-pill.resume"), True)
    for _ in range(3):
        run.key(TAB)
    run.key(fark.ENTER)
    run.shown("oa.update-centre.cancel-download")
    run.answer("oa.update-centre.close", LEFT)
    run.press("oa.update-pill.resume")
    run.shown("oa.ready-update.restart-now")
    parts = [start for path, start in server.asked if path == PACKAGE]
    if len(parts) != 2 or parts[0] != 0 or parts[1] == 0:
        raise Failure(f"the package was asked for from {parts}")
    run.answer("oa.ready-update.restart-now", TAB, closes=True)
    state = came_back(scratch, "--updated-from")
    expect("the installed release", state["installed_release"], RELEASE)
    expect("the new files", helper.same_files(scratch / "install", helper.NEW), True)
    expect("the kept files", helper.same_files(scratch / "data/updates/previous", helper.OLD), True)


def roll_back(run, scratch):
    """A confirmed return to the previous version supersedes a scheduled install."""
    updates = scratch / "data/updates"
    plan = updates / "plan.json"
    plan.unlink(missing_ok=True)
    run.answer("oa.updated-notice.ok")
    run.answer("oa.prompt.update", TAB, TAB)
    run.answer("oa.ready-update.when-i-quit", LEFT)
    scheduled = f'"open-annihilation.update-install-on-quit" "{RELEASE + 1}"'
    wait_for("install scheduled for quit", lambda: scheduled in (scratch / PREFERENCES).read_text(encoding="utf-8"))
    run.press("oa.settings-button")
    run.press("oa.settings.nav.updates")
    run.press("oa.settings.update-previous.roll-back")
    run.answer("oa.update-previous.roll-back", TAB, closes=True)
    expect("another install plan", plan.exists(), False)
    # The helper can already have consumed its plan. Check what it started
    # and that the restored state has given up the kept version.
    restored = came_back(scratch, "--rolled-back-from")
    expect("the previous version after rollback", restored["kept_version"], "")
    expect("the old files", helper.same_files(scratch / "install", helper.OLD), True)
    preferences = (scratch / PREFERENCES).read_text(encoding="utf-8")
    if f'"open-annihilation.update-skipped" "{RELEASE}"' not in preferences:
        raise Failure(f"the release that was left is offered again: {preferences}")


def main():
    """Runs the install and the way back."""
    reader = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    reader.add_argument("--tool", required=True, type=Path, help="oa-tool, which signs the feed")
    reader.add_argument("native", type=Path, help="open-annihilation, with oa-update beside it")
    options = reader.parse_args()
    version = re.search(r"Annihilation v?(\d+\.\d+\.\d+)", subprocess.run(
        [*automation.RUNNER, options.native, "--version"], capture_output=True, text=True, check=True).stdout)[1]
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-update-") as folder:
        scratch = Path(folder).resolve()
        helper.write_tree(scratch / "install", helper.OLD)
        (scratch / PREFERENCES).write_text("\n".join(STORED) + "\n", encoding="utf-8")
        package_id = "windows-x64" if options.native.suffix.lower() == ".exe" else LINUX_PACKAGE
        server, key = publish(options.tool, scratch, version, package_id)
        run = None
        try:
            run = Run(options, scratch, server, key)
            install(run, scratch, server)
            server.shutdown()
            second = scratch / "second"
            second.mkdir()
            server, key = publish(options.tool, second, "9.9.9", package_id, RELEASE + 1)
            run = Run(options, scratch, server, key, "--updated-from", "0.0.1")
            roll_back(run, scratch)
        except Failure as failure:
            if run is not None:
                run.stop()
            for log in sorted((scratch / "data/updates").glob("*.log")):
                print(log.read_text(encoding="utf-8", errors="replace"), file=sys.stderr)
            sys.exit(str(failure))
        finally:
            for pid, _ in started_again(scratch):
                os.kill(pid, signal.SIGKILL)
            server.shutdown()
    print("Updates: downloaded, paused, installed and rolled back in Kingdoms")


if __name__ == "__main__":
    main()
