#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A Kingdoms recording goes to Core Prime and comes back, on the running service.

Skips unless OA_REPLAY_LIVE says what may be done there:

  pages  Opens the replays page of both games, signed out, and holds each
         against the list the service gives for that game. Changes nothing.
  share  Does that, then shares one battle and gets it back. Two copies of the
         game on this machine play it. OA_BY_USER with OA_BY_PASSWORD shares it
         as unlisted, and OA_BY_JOIN_USER with OA_BY_JOIN_PASSWORD opens it,
         downloads it and plays it to the units the battle ended with.

Core Prime lets no player remove a recording: an operator does. So "share"
means that an operator is there now. The check prints the title to remove, also
when a step failed, and passes only once the game can no longer open the
recording. Core Prime may also ask for a person before it gives the file. The
check prints that question for a person to answer and waits.

With --rehearse the service is a stand-in on this machine, which removes the
recording itself, and OA_REPLAY_LIVE is not read.

No account name or password is written to the output, a file or a command line.
"""

import argparse
from contextlib import contextmanager
from http.server import ThreadingHTTPServer
import json
import os
from pathlib import Path
import shutil
import sys
import threading
import time
from urllib.parse import urlsplit
from urllib.request import Request, urlopen

ROOT = Path(__file__).resolve().parents[5]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "src" / "kingdoms" / "app" / "tests"))

import check_native_shared_recordings as shared  # noqa: E402
from check_native_fark import Failure, expect, listed  # noqa: E402
from check_native_lan_match import DIGEST, ENDED, watch  # noqa: E402
from check_native_library_actions import LIBRARY, back, open_library, player_session, select_row, select_tab  # noqa: E402
from kingdoms_lan import play  # noqa: E402
from native_registry import disabled_registries  # noqa: E402

SKIP = 77
SERVICE = "https://api.coreprime.net"
TICKS = 2400  # by then both seats hold the same copy of every unit
SIZE = "1920x1080"
BACKSPACE = 42  # its scancode
ANSWER = 10  # seconds the service has to answer when a recording is opened
PERSON = 30 * 60  # seconds a person has for the service's question, as the service allows
OPERATOR = 30 * 60  # seconds an operator has to remove the recording
ACCOUNTS = ("OA_BY_USER", "OA_BY_PASSWORD", "OA_BY_JOIN_USER", "OA_BY_JOIN_PASSWORD")
# The game keeps away from Core Prime when its first video driver shows no
# window. This list names one that cannot start here, then the dummy driver.
WATCHED = {"SDL_VIDEO_DRIVER": "x11,dummy", "DISPLAY": "", "WAYLAND_DISPLAY": "", "CI": ""}


def redact(text):
    """Takes the account names and passwords out of a text."""
    for name in ACCOUNTS:
        if value := os.environ.get(name):
            text = text.replace(value, f"<{name}>")
    return text


def tell(text):
    print(redact(text), flush=True)


class StandIn(shared.Recordings):
    """A service with one unlisted recording. The check calls remove in the operator's place."""

    def __init__(self):
        super().__init__(b"")
        self.title = ""
        self.names = {os.environ[name]: os.environ[secret]
                      for name, secret in (ACCOUNTS[:2], ACCOUNTS[2:])}

    def entry(self):
        return {**super().entry(), "title": self.title, "visibility": "unlisted",
                "length_ms": TICKS * 1000 // 30}

    def remove(self):
        self.shared = None


def stand_in_handler(state):
    class Handler(shared.handler(state)):
        def do_GET(self):
            if urlsplit(self.path).path == shared.LIST:
                self._json(200, {"game": "kingdoms", "replays": 1, "items": [], "total": 0, "next": ""})
                return
            super().do_GET()

        def do_POST(self):
            if self.path not in ("/graphql", shared.LIST):
                super().do_POST()
                return
            raw = self.rfile.read(int(self.headers["Content-Length"]))
            if self.path == "/graphql":
                given = json.loads(raw)["variables"]
                known = state.names.get(given["handle"]) == given["password"]
                state.logins.append(known)
                self._json_headers(
                    200, {"data": {"login": {"ok": known, "error": None if known else "Wrong.",
                                             "account": {"handle": given["handle"]} if known else None}}},
                    [("Set-Cookie", "cp_session=made-up-token; Path=/; HttpOnly; Secure")] if known else [])
                return
            if b'name="visibility"\r\n\r\nunlisted' not in raw:
                self._json(400, {"error": "bad_request", "message": "Not unlisted."})
                return
            state.title = raw.split(b'name="title"\r\n\r\n')[1].split(b"\r\n")[0].decode()
            state.recorded = state.shared = shared.feed.multipart_replay(raw)
            state.real_sha = shared.feed.hashlib.sha256(state.shared).hexdigest()
            self._json(201, {**state.entry(), "needs": []})

    return Handler


@contextmanager
def stand_in():
    """Serves the stand-in and points the games at it."""
    for name in ACCOUNTS:
        os.environ[name] = "rehearsal-" + name.rsplit("BY_", 1)[1].lower()
    state = StandIn()
    server = ThreadingHTTPServer(("127.0.0.1", 0), stand_in_handler(state))
    state.base = os.environ["OA_REPLAY_API"] = f"http://127.0.0.1:{server.server_port}"
    serving = threading.Thread(target=server.serve_forever)
    serving.start()
    try:
        yield state
    finally:
        server.shutdown()
        serving.join()
        server.server_close()


@contextmanager
def replays_page(args, user, game="kingdoms"):
    """Opens the Library of either game on Core Prime's replays."""
    run = args.work / f"run-{time.monotonic_ns()}"
    run.mkdir()
    disabled_registries(user / "Registries.yaml")
    with player_session(args.game, run, user, SIZE, game, variables=None if args.rehearse else WATCHED) as player:
        open_library(player, "mouse")
        select_tab(player, "replays", "mouse")
        shared.press(player, "replays.source.core-prime")
        yield player


def rows(player):
    """The titles listed, from the top."""
    controls = listed(player.client)
    found = []
    while row := controls.get(f"{LIBRARY}row.replay.{len(found) + 1}"):
        found.append(row["text"])
    return found


def is_battle(row):
    """Whether a row is the battle played here. The list shows no titles."""
    return all(part in row for part in (shared.MAP, "Host", "Join", " · 1:20 · "))


def first_page(game):
    """The service's own list for a game: how many there are, and the newest of them."""
    query = "?game=kingdoms" if game == "kingdoms" else ""
    request = Request(SERVICE + shared.LIST + query, headers={"User-Agent": "replay-check"})
    with urlopen(request, timeout=30) as answer:
        page = json.load(answer)
    # Total Annihilation's list was made before the service knew two games, so it names none.
    expect(f"the list's game for {game}", page.get("game"), "kingdoms" if game == "kingdoms" else None)
    for entry in page["items"]:
        files = sorted(entry["files"])
        expect(f"{entry['id']} is a recording of {game}", "tkd" in files, game == "kingdoms")
    return page


def check_pages(args):
    """Each game's page shows that game's list and nothing of the other's."""
    pages = {game: first_page(game) for game in ("kingdoms", "totala")}
    ids = {game: {entry["id"] for entry in page["items"]} for game, page in pages.items()}
    expect("recordings in both lists", ids["kingdoms"] & ids["totala"], set())
    for game, page in pages.items():
        with replays_page(args, args.work / f"{game}-pages", game) as player:
            if not page["items"]:
                shared.wait_for(player, "status", shared.NO_REPLAYS)
                expect(f"{game} rows", rows(player), [])
            else:
                shared.wait_for(player, shared.ROW)
                for row, entry in zip(rows(player), page["items"]):
                    expect(f"{game} row {row!r} is {entry['map']['name']}", entry["map"]["name"] in row, True)
            tell(f"{game}: the service lists {page['total']}, the page shows {len(rows(player))} of them first")


def sign_in(player, name, secret):
    shared.press(player, "action.sign-in")
    for field, variable in (("handle", name), ("password", secret)):
        shared.press(player, "sign-in." + field)
        # The handle of the last account is still there.
        for _ in listed(player.client)[LIBRARY + "sign-in." + field].get("text", ""):
            player.key(BACKSPACE)
        player.client.ask("input", events=[{"kind": "text", "text": os.environ[variable]}])
    shared.press(player, "sign-in.submit")
    shared.wait_for(player, "action.sign-out", "Sign out")


def battle(args):
    """Two seats of this machine play a short battle; the host's recording and the final units."""
    command = [str(args.game), "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check"]
    texts, _logs = play(command, args.work / "battle", lambda folder, name: [
        "--seed", "7", "--match-ticks", str(TICKS), "--give-orders",
        "--trace-digest", str(folder / f"{name}.trace"), "--net-record", str(folder / "match.tkd")])
    ended = [DIGEST.findall(text) for text in texts]
    expect("units both seats ended with", ended[0], ended[1])
    expect("counts of the units", len(ended[0]), 1)
    return args.work / "battle" / "host" / "match.tkd", ended[0]


def check_downloaded(args, file, ended):
    """The downloaded recording plays to its end, with the units the battle ended with."""
    command = [str(args.game), "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check"]
    [text], _logs = watch(command, args.work, {"downloaded": file}, TICKS)
    expect("ticks played", [int(tick) for tick, _records in ENDED.findall(text)], [TICKS])
    expect("units at the end", DIGEST.findall(text), ended)


def open_shared(player):
    """Opens the shared recording on Core Prime by its address, as its card offers."""
    shared.press(player, "replays.source.computer")
    shared.wait_for(player, shared.ROW)
    select_row(player, "mouse")
    shared.press(player, "action.open-shared")


def download(player):
    """Downloads the opened recording; a person answers when the service asks for one."""
    shared.press(player, "action.download")
    asked, deadline = "", time.monotonic() + PERSON
    while True:
        controls = listed(player.client)
        if "Downloaded" in controls.get(LIBRARY + "action.download", {}).get("text", ""):
            return
        note = controls.get(LIBRARY + "note", {}).get("text", "")
        if note != asked:
            asked = note
            tell(f"Core Prime says: {note}")
        if time.monotonic() > deadline:
            raise Failure(f"no download, the card says {note!r}")
        time.sleep(0.5)


def opens(player):
    """Whether the game can open the shared recording; the list must answer either way."""
    open_shared(player)
    deadline = time.monotonic() + ANSWER
    while time.monotonic() < deadline:
        time.sleep(0.5)
        if any(is_battle(row) for row in rows(player)):
            return True
    said = listed(player.client).get(LIBRARY + "status", {}).get("text", "")
    if said in (shared.OFFLINE, shared.UNAVAILABLE):
        raise Failure(f"Core Prime does not answer: {said}")
    return False


def wait_removed(player, title, remove):
    """Asks the operator to remove the recording, until the game can no longer open it."""
    unsure = f"look for the unlisted Kingdoms replay titled {title!r} and remove it"
    try:
        # After a failed step a sign-in may be open or missing, and the card then opens nothing.
        if LIBRARY + "sign-in.cancel" in listed(player.client):
            shared.press(player, "sign-in.cancel")
        if LIBRARY + "action.sign-in" in listed(player.client):
            sign_in(player, *ACCOUNTS[:2])
        # A recording that does not open now would look removed from the start.
        expect("the recording opens before it is removed", opens(player), True)
        tell(f"OPERATOR: remove the unlisted Kingdoms replay titled {title!r} now")
        remove()
        deadline = time.monotonic() + OPERATOR
        missed = 0
        while missed < 3:
            if time.monotonic() > deadline:
                raise Failure("nobody removed it")
            missed = 0 if opens(player) else missed + 1
    except (Failure, OSError) as error:
        raise Failure(f"{unsure}: {error}") from error
    tell("removed: the game can no longer open it")


def check_share(args, remove):
    recording, ended = battle(args)
    user = args.work / "player"
    file = user / "Recordings" / "default" / "battle.tkd"
    file.parent.mkdir(parents=True)
    shutil.copyfile(recording, file)
    mark = f" check {time.time_ns() // 10**9}"
    with replays_page(args, user) as player:
        sign_in(player, *ACCOUNTS[:2])
        shared.press(player, "replays.source.computer")
        shared.wait_for(player, shared.ROW)
        select_row(player, "mouse")
        shared.press(player, "action.share")
        shared.press(player, "share.title")
        player.client.ask("input", events=[{"kind": "text", "text": mark}])
        title = shared.wait_for(player, "share.title", mark)
        # The game does not tell which choice is made; the stand-in refuses any but this one.
        shared.press(player, "share.unlisted")
        try:
            shared.press(player, "share.submit")
            shared.wait_for(player, "note", "Shared on Core Prime")
            tell(f"shared as unlisted: {title!r}")
            back(player, "mouse")
            shared.press(player, "action.sign-out")
            sign_in(player, *ACCOUNTS[2:])
            expect("the other account opens it", opens(player), True)
            download(player)
            [saved] = (user / "Recordings" / "Core Prime").glob("*.tkd")
            check_downloaded(args, saved, ended)
            tell(f"the other account downloaded it, and it plays to unit digest {ended[0]}")
        except Failure as error:
            # The recording may be there all the same, so its removal comes first.
            tell(f"failed: {error}")
            raise
        finally:
            wait_removed(player, title, remove)
    if not args.rehearse:
        check_pages(args)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--rehearse", action="store_true")
    args = parser.parse_args()
    allowed = os.environ.get("OA_REPLAY_LIVE", "")
    if not args.rehearse and allowed not in ("pages", "share"):
        print("skipped: OA_REPLAY_LIVE is neither pages nor share")
        return SKIP
    shutil.rmtree(args.work, ignore_errors=True)
    args.work.mkdir(parents=True)
    try:
        if args.rehearse:
            with stand_in() as service:
                check_share(args, service.remove)
            return 0
        os.environ.pop("OA_REPLAY_API", None)
        needed = ("OA_KINGDOMS_GAME_DIR", "OA_GAME_DIR", *(ACCOUNTS if allowed == "share" else ()))
        if unset := [name for name in needed if not os.environ.get(name)]:
            raise Failure("unset: " + ", ".join(unset))
        check_pages(args)
        if allowed == "share":
            check_share(args, lambda: None)
    except (Failure, OSError) as error:
        tell(f"failed: {error}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
