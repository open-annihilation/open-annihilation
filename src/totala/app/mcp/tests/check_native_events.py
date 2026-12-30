#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A subscribed client hears a unit go idle and an order finish.

The game runs on the dummy SDL drivers, started with --mcp and --fark, and
without --give-orders, so the commander's queue starts empty. This client
starts a skirmish the way the orders check does, subscribes to unit_idle and
order_done, and moves the commander a short way. events.read then shows both
for that unit, stamped with the match's tick, and oa://events holds the same
notes. Standard input and output are the MCP stream. The automation endpoint
is the socket --fark-file names. The log, the preferences and the user folder
go to a scratch folder that is new for every run.
"""
import json
import sys
import time

import mcp_client
from mcp_client import Failure, commander_of, require

MATCH_TIMEOUT = 180


def seen(body, commander_id, applied, kind):
    """Events of one kind for the commander at or after the move's tick."""
    found = []
    for event in body.get("events") or []:
        if event.get("event") != kind or event.get("unit") != commander_id:
            continue
        tick = event.get("tick")
        if isinstance(tick, int) and tick >= applied and isinstance(event.get("seq"), int):
            found.append(event)
    return found


def check(native, game_dir, folder):
    """Moves the commander and reads the events of that move."""
    with mcp_client.start(native, game_dir, folder, "native-mcp-events", fark=True, timeout=180) as mcp:
        mcp.require_tools("events.subscribe", "events.read", "orders.issue")
        mcp.skirmish("native-mcp-events")
        mcp.settled(MATCH_TIMEOUT)

        commander = None
        deadline = time.monotonic() + MATCH_TIMEOUT
        while commander is None:
            mine = mcp.try_tool("units.list", {"owner": "me"})
            commander = commander_of(mine.get("units") or [])
            require(time.monotonic() < deadline, f"the commander did not appear: {mine}\n{mcp.tail()}")
            time.sleep(0.2)
        commander_id = commander.get("id")
        position = commander.get("position") or []
        require(
            isinstance(commander_id, int) and len(position) >= 3,
            f"the commander is {commander}",
        )

        subscribed = mcp.tool("events.subscribe", {"events": ["unit_idle", "order_done"]})
        kinds = subscribed.get("events") or []
        require(
            "unit_idle" in kinds and "order_done" in kinds,
            f"the subscription is {subscribed}",
        )
        cursor = subscribed.get("next")
        require(isinstance(cursor, int), f"the subscription named no seq: {subscribed}")

        origin_x, origin_y, origin_z = position[0], position[1], position[2]
        moved = mcp.tool("orders.issue", {
            "units": [commander_id], "kind": "move", "point": [origin_x + 48, origin_y, origin_z], "append": False})
        applied = moved.get("applied_tick")
        require(isinstance(applied, int), f"the move named no tick: {moved}")

        idle = []
        done = []
        body = None
        deadline = time.monotonic() + MATCH_TIMEOUT
        while time.monotonic() < deadline:
            body = mcp.try_tool("events.read", {"after": cursor})
            if "_error" in body:
                time.sleep(0.2)
                continue
            idle = seen(body, commander_id, applied, "unit_idle")
            done = seen(body, commander_id, applied, "order_done")
            if idle and done:
                break
            time.sleep(0.2)
        require(
            idle and done,
            f"no idle and order-done after tick {applied}: {body}\n"
            f"{mcp.tail()}",
        )

        resources = mcp.request("resources/list")
        uris = {item.get("uri") for item in resources.get("resources") or []}
        require("oa://events" in uris, f"resources are {sorted(uris)}")

        reading = mcp.request("resources/read", {"uri": "oa://events"})
        text = ((reading.get("contents") or [{}])[0]).get("text") or ""
        try:
            held = json.loads(text)
        except json.JSONDecodeError as error:
            raise Failure(f"oa://events was not JSON: {text[:200]!r}") from error
        require(
            seen(held, commander_id, applied, "unit_idle")
            and seen(held, commander_id, applied, "order_done"),
            f"oa://events lacks the notes: {held}",
        )

        mcp.leave()


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-events", check))
