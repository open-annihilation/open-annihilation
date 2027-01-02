#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Share a Kingdoms recording between two players via the Library.

Both runs use the games' automation endpoint and SDL's dummy drivers. The
loopback feed uses the sign-in and result routes of the other game's check.
It lists a replay only after a signed-in upload and signs the download URL.
An older feed ignores the requested game and offers Total Annihilation.
"""

from contextlib import contextmanager
import hashlib
import hmac
from http.server import ThreadingHTTPServer
import json
import os
from pathlib import Path
import secrets
import struct
import sys
import tempfile
import threading
import time
from urllib.parse import parse_qs, urlsplit

from check_native_fark import SCALE, Failure, expect, listed
from check_native_library_actions import LIBRARY, activate, back, library_session, select_row, select_tab
from check_native_recordings import NEWER, recorded_today
import check_native_replays_core_prime as feed
from native_registry import disabled_registries

LIST = "/content/v1/replays"
REPLAY = "r_pu6hRIMjeZnc_8Gsrw6FHQ"
DOWNLOAD = "/api/v1/downloads"
MAP = "abnar's terrace"
ROW = "row.replay.1"
UNAVAILABLE = "Core Prime does not offer Kingdoms replays yet."
OFFLINE = "Core Prime cannot be reached."
NO_REPLAYS = "Core Prime has no replays to show."
# The test inserts a key press immediately before the last chunk of this recording.
END_BYTES = 16
KEY_DOWN = struct.pack("<BBHIII", 5, 0, 0, 177318, 5000, 28) + struct.pack("<BBHI20x", 3, 0, 4, 97)


def newer_of(recording):
    """The same recording, marked as a later version of the file."""
    data = bytearray(recording)
    struct.pack_into("<H", data, 4, 2)
    return bytes(data)


class Recordings(feed.FeedState):
    """The server's copy leaves out the key press in the upload."""

    def __init__(self, recording):
        super().__init__(recording)
        self.original = recording[:-END_BYTES] + KEY_DOWN + recording[-END_BYTES:]
        self.shared = None
        self.refusal = None
        self.received = threading.Event()
        self.release = threading.Event()
        self.secret = secrets.token_bytes(32)
        self.urls = []
        self.gets = []
        self.finished = []

    def publish(self, recording):
        """Offer another file under the same replay."""
        self.shared = recording
        self.real_sha = hashlib.sha256(recording).hexdigest()

    def entry(self):
        return {
            "id": REPLAY, "revision": 1, "title": MAP, "source": "upload", "visibility": "public",
            "recorded_at": "2026-12-20T11:14:05Z", "length_ms": 166666,
            "game": {"name": "kingdoms", "kind": "multiplayer"}, "map": {"name": MAP},
            "players": [{"name": name, "side": "Aramon", "colour": colour, "team": 0,
                         "result": "", "kills": 0} for name, colour in (("Join", 1), ("Host", 0))],
            "mod": None, "engine_needs": "", "uploader": "nj", "downloads": 0,
            "files": {"tkd": {"size": len(self.shared), "sha256": self.real_sha}},
        }

    def signed_url(self, download):
        path = f"/v1/r/{self.real_sha}.tkd?download={download}"
        signature = hmac.digest(self.secret, path.encode(), "sha256").hex()
        return f"{path}&signature={signature}"


def handler(state):
    """Answer the two game-specific GETs, the upload and download keys."""

    class Handler(feed.make_handler(state)):
        def do_GET(self):
            target = urlsplit(self.path)
            if target.path.startswith("/v1/r/"):
                if self.path not in state.urls:
                    self._send(403, b"", "text/plain")
                    return
                state.gets.append(self.path)
                data = state.shared
                if state.mode == "corrupt":
                    data = data[:-1] + bytes([data[-1] ^ 1])
                self._send(200, data, "application/octet-stream")
                return
            if state.mode == "old":
                return super().do_GET()
            if parse_qs(target.query).get("game") != ["kingdoms"]:
                self._json(400, {"error": "bad_request", "message": "Name the game."})
                return
            if target.path == LIST:
                state.queries.append(target.query)
                rows = [] if state.shared is None else [state.entry()]
                self._json(200, {"game": "kingdoms", "replays": 1, "items": rows,
                                 "total": len(rows), "next": ""})
            elif target.path == LIST + "/" + REPLAY and state.shared is not None:
                state.entry_gets.append(self.path)
                self._json(200, {**state.entry(), "needs": []})
            else:
                self._json(404, {"error": "unknown_replay", "message": "No such replay."})

        def do_POST(self):
            if self.path.startswith(DOWNLOAD + "/") and self.path.endswith("/result"):
                state.finished.append(self.path)
            if self.path not in (LIST, DOWNLOAD):
                return super().do_POST()
            raw = self.rfile.read(int(self.headers["Content-Length"]))
            if self.path == LIST:
                state.uploads.append(raw)
                auth = self.headers.get("Authorization")
                if auth != "Bearer made-up-token" or state.mode == "old":
                    self._json(401, {"error": "signed_out", "message": "Sign in first."})
                    return
                if (self.headers.get_content_type() != "multipart/form-data" or
                        b'name="game"' in raw or b'name="visibility"\r\n\r\npublic' not in raw or
                        feed.multipart_replay(raw) != state.original):
                    self._json(400, {"error": "bad_request", "message": "Check the recording."})
                    return
                if state.mode == "stall":
                    state.received.set()
                    state.release.wait(30)
                    return
                if state.refusal:
                    status, body = state.refusal
                    self._json_headers(status, body, [("Retry-After", "23")] if status == 429 else [])
                    return
                if state.shared is not None:
                    self._json(409, {"error": "duplicate", "id": REPLAY, "message": "Already there."})
                    return
                uploaded = feed.multipart_replay(raw)
                state.shared = uploaded[:-END_BYTES - len(KEY_DOWN)] + uploaded[-END_BYTES:]
                self._json(201, {**state.entry(), "needs": []})
                return

            request = json.loads(raw)
            state.keys.append(request)
            wanted = {"kind": "tkd", "package": REPLAY, "release": 1,
                      "sha256": state.real_sha, "reason": "install"}
            if any(request.get(key) != value for key, value in wanted.items()):
                self._json(400, {"error": "bad_request", "message": "Wrong download."})
                return
            if state.mode == "limit":
                self._json_headers(429, {"error": "rate_limited", "message": "Slow down."},
                                   [("Retry-After", "30")])
                return
            download = f"dl{len(state.urls) + 1}"
            state.urls.append(state.signed_url(download))
            self._json(201, {"download": download, "expires": "2099-01-01T00:00:00Z",
                             "url": state.base + state.urls[-1]})

    return Handler


def press(player, control):
    activate(player, control, "mouse")


def wait_for(player, control, words=""):
    """Wait for the actual caption, including errors delivered by a worker."""
    deadline = time.monotonic() + 15 * SCALE
    while True:
        controls = listed(player.client)
        row = controls.get(LIBRARY + control)
        if row and words in row.get("text", ""):
            return row["text"]
        if time.monotonic() > deadline:
            seen = {name: item.get("text") for name, item in controls.items()
                    if name.startswith(LIBRARY) and "password" not in name}
            raise Failure(f"waiting for {control} {words!r}, got {seen}")
        time.sleep(0.05)


@contextmanager
def replays(native, size, state, local=False):
    """Give each player their own preferences, cache and recordings."""
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder)
        user = home / "player"
        disabled_registries(user / "Registries.yaml")
        if local:
            file = user / "Recordings" / "default" / "join.tkd"
            file.parent.mkdir(parents=True)
            file.write_bytes(state.original)
        os.environ["OA_REPLAY_API"] = state.base
        with library_session(native, home, user, size) as player:
            select_tab(player, "replays", "mouse")
            press(player, "replays.source.core-prime")
            yield player, user
        if local:
            expect("original kept", file.read_bytes() == state.original, True)


def sign_in(player):
    """Use the account the loopback sign-in accepts."""
    press(player, "action.sign-in")
    for field, text in (("handle", "nj"), ("password", "made-up-secret")):
        press(player, "sign-in." + field)
        player.client.ask("input", events=[{"kind": "text", "text": text}])
    press(player, "sign-in.submit")
    wait_for(player, "action.sign-out", "Sign out")
    wait_for(player, "replays.account", "Signed in to Core Prime as nj.")


def share(player, state, user):
    """Cancel in flight, retry refused uploads, share and sign out."""
    wait_for(player, "status", NO_REPLAYS)
    sign_in(player)
    press(player, "replays.source.computer")
    wait_for(player, ROW, MAP)
    select_row(player, "mouse")
    press(player, "action.share")
    privacy = wait_for(player, "share.privacy", "Everyone can watch and download")
    for words in ("allies", "chat", "named", "watchers", "left", "addresses", "password", "keys"):
        expect("privacy notice", words in privacy.lower(), True)
    # The file can change while the question is open. Neither a file over
    # the limit, a file of the wrong game, one that a newer version made nor
    # one cut short in its header may be sent under a .tkd name.
    file = user / "Recordings" / "default" / "join.tkd"
    with file.open("r+b") as recording:
        recording.truncate(64 * 1024 * 1024 + 1)
    press(player, "share.submit")
    wait_for(player, "share.note", "The replay is larger than the limit.")
    expect("oversize requests", len(state.uploads), 0)
    file.write_bytes(b"PK\x03\x04recording.tad")
    press(player, "share.submit")
    wait_for(player, "share.note", "This file cannot be read.")
    expect("other game's requests", len(state.uploads), 0)
    file.write_bytes(newer_of(state.original))
    press(player, "share.submit")
    wait_for(player, "share.note", NEWER)
    expect("newer version's requests", len(state.uploads), 0)
    file.write_bytes(state.original[:10])
    press(player, "share.submit")
    wait_for(player, "share.note", "The recording is incomplete.")
    expect("cut recording's requests", len(state.uploads), 0)
    file.write_bytes(state.original)
    state.mode = "stall"
    press(player, "share.submit")
    expect("upload reached service", state.received.wait(15), True)
    press(player, "share.cancel")
    wait_for(player, "share.note", "Sharing cancelled.")
    state.release.set()
    state.mode = "play"
    for status, error, code, message, sentence in (
        (403, "account_not_active", "", "Not active.", "This account cannot share replays."),
        (409, "replay_removed", "", "The recording was removed.", "The recording was removed."),
        (413, "too_large", "", "Too large.", "The replay is larger than the limit."),
        (422, "invalid_replay", "bad_recording", "No battle recorded.", "No battle recorded."),
        (422, "invalid_replay", "later_version", "Unknown version.",
         "This recording cannot be shared yet. Core Prime does not know its version."),
        (429, "rate_limited", "", "Slow down.", "This account has shared its replays for today. Try again in 23 s."),
        (429, "busy", "", "Busy.", "Busy. Try again in 23 s."),
        (503, "uploads_off", "", "Turned off.", "Uploads are not available."),
    ):
        state.refusal = status, {"error": error, "code": code, "message": message}
        press(player, "share.submit")
        wait_for(player, "share.note", sentence)
    state.refusal = None
    press(player, "share.submit")
    wait_for(player, "note", "Shared on Core Prime")
    press(player, "action.share")
    press(player, "share.submit")
    wait_for(player, "note", "Already on Core Prime")
    press(player, "action.share")
    state.refusal = 401, {"error": "signed_out", "message": "Session expired."}
    press(player, "share.submit")
    wait_for(player, "sign-in.note", "Sign in to share a replay.")
    press(player, "sign-in.password")
    player.client.ask("input", events=[{"kind": "text", "text": "made-up-secret"}])
    press(player, "sign-in.submit")
    wait_for(player, "action.share")
    back(player, "mouse")
    press(player, "action.sign-out")
    wait_for(player, "action.sign-in", "Sign in")
    wait_for(player, "replays.account", "Signed out of Core Prime.")
    expect("logins", state.logins, [True, True])
    select_row(player, "mouse")
    expect("signed-out Share", LIBRARY + "action.share" in listed(player.client), False)


def download(player, user, state):
    """Check Cancel, a failed digest and a successful Download, then watch."""
    wait_for(player, ROW, MAP)
    select_row(player, "mouse")
    folder = user / "Recordings" / "Core Prime"
    state.mode = "limit"
    press(player, "action.download")
    wait_for(player, "note", "Try again in 30 s.")
    wait_for(player, "action.download", "Cancel")
    press(player, "action.download")
    wait_for(player, "note", "Download cancelled.")
    wait_for(player, "action.download", "Download")
    state.mode = "corrupt"
    press(player, "action.download")
    wait_for(player, "note", "The file does not match the replay.")
    expect("corrupt file refused", list(folder.glob("*.tkd")), [])
    state.mode = "play"
    press(player, "action.download")
    wait_for(player, "action.download", "Downloaded")
    files = list(folder.glob("*.tkd"))
    expect("saved recordings", len(files), 1)
    expect("cleaned copy", files[0].read_bytes() == state.recorded, True)
    expect("signed addresses", state.gets, state.urls)
    expect("result routes", state.finished, [f"{DOWNLOAD}/dl{n}/result" for n in (1, 2)])
    expect("results", [json.loads(body)["result"] for body in state.results], ["failed", "installed"])
    expect("details for Kingdoms", LIST + "/" + REPLAY + "?game=kingdoms" in state.entry_gets, True)
    press(player, "action.watch")
    player.reach("battle")
    player.until("recorded battle running", lambda screen: screen["tick"] >= 30)
    expect("Watch used the saved copy", len(state.keys), 3)


def watch_newer(player, state, user):
    """A recording a newer version made is saved, and Watch says why it does not play."""
    wait_for(player, ROW, MAP)
    select_row(player, "mouse")
    press(player, "action.watch")
    wait_for(player, "note", NEWER)
    files = list((user / "Recordings" / "Core Prime").glob("*.tkd"))
    expect("the newer recording kept", [file.read_bytes() for file in files], [state.shared])


def main(native):
    source = Path(__file__).resolve().parent / "data" / "original-hosts-game.tkd"
    for size in ("640x480", "1920x1080"):
        state = Recordings(bytes(recorded_today(source)))
        server = ThreadingHTTPServer(("127.0.0.1", 0), handler(state))
        state.base = f"http://127.0.0.1:{server.server_port}"
        serving = threading.Thread(target=server.serve_forever)
        serving.start()
        try:
            with replays(native, size, state, local=True) as (player, user):
                share(player, state, user)
            with replays(native, size, state) as (player, user):
                download(player, user, state)
            played = state.shared
            state.publish(newer_of(played))
            with replays(native, size, state) as (player, user):
                watch_newer(player, state, user)
            state.publish(played)
            state.mode = "old"
            before = len(state.uploads)
            with replays(native, size, state, local=True) as (player, _):
                wait_for(player, "status", UNAVAILABLE)
                expect("other game's list hidden", LIBRARY + ROW in listed(player.client), False)
                sign_in(player)
                press(player, "replays.source.computer")
                wait_for(player, ROW, MAP)
                select_row(player, "mouse")
                expect("old service offers no Share", LIBRARY + "action.share" in listed(player.client), False)
            expect("no upload to old server", len(state.uploads), before)
        finally:
            state.release.set()
            server.shutdown()
            serving.join()
            server.server_close()
        with replays(native, size, state) as (player, _):
            wait_for(player, "status", OFFLINE)
        print(f"Kingdoms {size}: share, download, watch, account, limits, refusals, cancellation, old feed and offline passed")


if __name__ == "__main__":
    main(*sys.argv[1:])
