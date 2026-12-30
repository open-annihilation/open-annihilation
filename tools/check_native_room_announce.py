#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A battle-room join over loopback is spoken.

The host runs with MCP and the screen-reader preference on. Once its
battle room is up, a joiner named Visitor arrives, also with MCP and
the same preference. The host posts an announce note for that join.
Neither side hears a line that is not a change: no "An option changed"
for the count of seated players, no colour change while the host picks
Visitor's colour, and no "Hoster joined" on the joiner, who found the
host there. The host then leaves, and the joiner posts "The host has left".
Nothing on the wire is this check's to change: it only reads the notes.
"""
from pathlib import Path
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src/totala/app/mcp/tests"))
import native_offline  # noqa: E402
import mcp_client  # noqa: E402
from mcp_client import Failure, require, wait_screen  # noqa: E402
from native_check import free_port  # noqa: E402

ADDRESS = "127.0.0.1"
# Seconds a game may take to reach the battle room, or to speak a change in it.
ROOM_TIMEOUT = 120
ANNOUNCE_TIMEOUT = 90
# Seconds both sides keep listening after the join, for a line that is not a change.
SETTLE_SECONDS = 3
# Words neither side may hear for the join alone.
NOT_CHANGES = ("An option changed", "changed colour", "Hoster joined")
PREFERENCES = native_offline.preferences_text(
    ("multiplayer|tcpaddr", "192.0.2.7"),
    ("open-annihilation.access.screen-reader", "on"),
    ("open-annihilation.access.speak-chat", "all"),
    ("open-annihilation.access.speak-lobby", "1"),
    ("open-annihilation.access.speak-ticker", "0"),
)


def enter(native, game_dir, workdir, label, *arguments):
    """Starts a game that hosts or joins the room, subscribes to its announcements and returns its client."""
    client = mcp_client.start(native, game_dir, workdir, "native-room-announce", *arguments,
                              preferences=PREFERENCES, label=label, timeout=ROOM_TIMEOUT, step_timeout=ROOM_TIMEOUT)
    try:
        client.require_tools("ui.wait", "events.read")
        accepted = client.tool("events.subscribe", {"events": ["announce"]}).get("events") or []
        require("announce" in accepted, f"subscribe refused announce; accepted {accepted}")
    except BaseException:
        client.stop()
        raise
    return client


def announcements(client):
    """The announce notes still kept."""
    notes = client.tool("events.read", timeout=30).get("events") or []
    return [str(note.get("text") or "") for note in notes if note.get("event") == "announce"]


def wait_announcement(client, heard, what):
    """Reads the announcements until heard() takes one of them."""
    deadline = time.monotonic() + ANNOUNCE_TIMEOUT
    while True:
        texts = announcements(client)
        if any(heard(text) for text in texts):
            return
        if time.monotonic() > deadline:
            raise Failure(f"no announce for {what}; announcements were {texts[-12:]!r}\n{client.tail()}")
        time.sleep(0.25)


def check(native, game_dir, folder):
    """Hosts a room and requires Visitor's join, and the host's leave, to be announced."""
    port = ("--dplay-port", str(free_port()))
    with enter(native, game_dir, folder, "host-", *port, "--host", "--player-name", "Hoster",
               "--game-name", "Open Room") as host:
        wait_screen(host, "mp_battleroom", wait_ms=ROOM_TIMEOUT * 1000)
        with enter(native, game_dir, folder, "joiner-", *port, "--join", ADDRESS,
                   "--player-name", "Visitor") as visitor:
            wait_announcement(host, lambda text: "Visitor" in text and "joined" in text, "Visitor joining")
            time.sleep(SETTLE_SECONDS)
            texts = announcements(host)
            for side, heard in (("host", texts), ("joiner", announcements(visitor))):
                wrong = [text for text in heard if any(words in text for words in NOT_CHANGES)]
                require(not wrong, f"the {side} heard a line that is not a change: {wrong!r}")
            require(texts.count("Visitor joined") == 1,
                    f"the host did not hear the join once; announcements were {texts!r}")
            host.leave()
            wait_announcement(visitor, lambda text: "The host has left" in text, "the host leaving")
    return ("Visitor joining was an announce note with no false line beside it, "
            "and the host leaving was one too")


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-room-announce", check))
