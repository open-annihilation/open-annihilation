#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A skirmish lists its units, and a factory's queue, over MCP.

The game runs on the dummy SDL drivers, started with --mcp, --fark and
--give-orders. This client starts a skirmish the way the benchmark does,
then reads units.list, the factory's queue, units.get and units.types.
Standard input and output are the MCP stream. The automation endpoint is
the socket --fark-file names, so the two do not share a stream. Its first
frame is hello, carrying the token from the endpoint file. The log, the
preferences and the user folder go to a scratch folder that is new for
every run.
"""
import sys
import time

import mcp_client
from mcp_client import require

MATCH_TIMEOUT = 180


def ids_of(units):
    """The ids of a units array."""
    return [unit.get("id") for unit in units]


def hidden_ids(units):
    """The ids of units the player is not shown."""
    return [unit.get("id") for unit in units if unit.get("shown") is False]


def find_build(queues, name):
    """An order whose product is name, from either queue, or None."""
    for queue in queues:
        for order in queue:
            if order.get("build") == name:
                return order
    return None


def check(native, game_dir, folder):
    """Reads a skirmish's units, and the queue of its factory."""
    with mcp_client.start(native, game_dir, folder, "native-mcp-units", "--give-orders", fark=True, timeout=180) as mcp:
        mcp.require_tools("units.list", "units.get", "units.orders", "units.types", "game.status", "game.speed",
                          "game.pause", "game.quit")
        mcp.skirmish("native-mcp-units")

        lab = None
        deadline = time.monotonic() + MATCH_TIMEOUT
        last = None
        while time.monotonic() < deadline:
            last = mcp.try_tool("units.list", {"owner": "me", "type": "ARMLAB"})
            if "_error" not in last:
                found = last.get("units") or []
                if found:
                    lab = found[0]
                    break
            time.sleep(0.2)
        require(lab is not None, f"no ARMLAB of mine appeared: {last}\n{mcp.tail()}")
        lab_id = lab.get("id")
        require(isinstance(lab_id, int), f"the lab is {lab}")

        orders = mcp.tool("units.orders", {"id": lab_id})
        build = find_build((orders.get("primary") or [], orders.get("secondary") or []), "ARMPW")
        require(
            build is not None and build.get("parameter_2") == 3,
            f"the lab's queue is {orders}",
        )

        mine = mcp.tool("units.list", {"owner": "me"})
        commander = next(
            (unit for unit in mine.get("units") or [] if str(unit.get("type", "")).upper() == "ARMCOM"),
            None,
        )
        require(commander is not None, f"no commander of mine: {mine}")
        got = mcp.tool("units.get", {"id": commander.get("id")})
        require(
            str((got.get("unit") or {}).get("type", "")).upper() == "ARMCOM",
            f"units.get returned {got}",
        )

        catalog = mcp.tool("units.types", {"type": "ARMLAB"})
        types = catalog.get("types") or []
        require(len(types) == 1, f"units.types returned {catalog}")
        builds = [str(name).upper() for name in types[0].get("builds") or []]
        require("ARMPW" in builds, f"ARMLAB builds {builds}")

        shown = mcp.tool("units.list")
        full = mcp.tool("units.list", {"awareness": "full"})
        shown_ids = set(ids_of(shown.get("units") or []))
        full_ids = set(ids_of(full.get("units") or []))
        require(shown_ids <= full_ids, f"the player's list is not within the full list: {shown_ids - full_ids}")
        leaked = [unit_id for unit_id in hidden_ids(full.get("units") or []) if unit_id in shown_ids]
        require(not leaked, f"units the player is not shown are in the list: {leaked}")

        mcp.leave()


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-units", check))
