#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Selects the local commander at tick 0 of a skirmish.

The game runs on the dummy SDL drivers with --mcp --mcp-clock stepped and
--fark, and without --give-orders. The clock does not advance until
clock.step, and this check never steps it. As soon as the local commander
is listed, even while the match is still paused, units.select must accept
it and the tick must still be 0. Standard input and output are the MCP
stream. The automation endpoint is the socket --fark-file names. The log,
the preferences and the user folder go to a scratch folder that is new for
every run.
"""
import sys
import time

import mcp_client
from mcp_client import commander_of, require

MATCH_TIMEOUT = 180


def check(native, game_dir, folder):
    """Selects the commander before the clock's first step."""
    with mcp_client.start(native, game_dir, folder, "native-mcp-commander", "--mcp-clock", "stepped", fark=True,
                          timeout=180) as mcp:
        mcp.require_tools("units.select", "units.list")
        mcp.skirmish("native-mcp-commander")

        # The commander is placed before the match screen. Select it as
        # soon as it is listed, without waiting for the pause to lift and
        # without stepping the clock.
        commander = None
        deadline = time.monotonic() + MATCH_TIMEOUT
        while commander is None:
            mine = mcp.try_tool("units.list", {"owner": "me"})
            require("_error" in mine or mine.get("tick") == 0,
                    f"the match left tick 0 before the commander was selected: {mine}")
            commander = commander_of(mine.get("units") or [])
            require(commander is not None or time.monotonic() < deadline,
                    f"the commander did not appear at tick 0: {mine}")
            time.sleep(0.2)
        commander_id = commander.get("id")
        require(isinstance(commander_id, int), f"the commander is {commander}")

        selected = mcp.tool("units.select", {"units": [commander_id]})
        require(selected.get("applied_tick") == 0, f"select landed on {selected}")
        require(commander_id in (selected.get("selected") or []), f"selected is {selected}")

        got = mcp.tool("units.get", {"id": commander_id})
        require(
            ((got.get("unit") or {}).get("flags") or {}).get("selected") is True,
            f"the commander is not selected: {got}",
        )
        status = mcp.tool("game.status")
        require(
            status.get("tick") == 0 and status.get("in_match") is True,
            f"the match is {status}",
        )
        require(
            f"mcp: 0 units.select {commander_id}" in mcp.log_text(),
            "the log has no units.select line for tick 0",
        )
        mcp.leave()
        return "tick 0"


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-commander", check))
