#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The game speaks MCP on standard input and standard output, then leaves.

The game runs on the dummy SDL drivers, started with --mcp. This client
initializes, lists the tools, calls game.status and game.quit, and waits
for the process to exit 0. Standard input stays open until the process
has exited, so the game leaves because of game.quit. The log and the
preferences go to a scratch folder.
"""
import sys

import mcp_client
from mcp_client import require


def check(native, game_dir, folder):
    """Reads the game's status, then asks it to quit."""
    with mcp_client.start(native, game_dir, folder, "native-mcp-stdio") as mcp:
        require(mcp.server.get("name") == "open-annihilation", f"server is {mcp.server}")
        mcp.require_tools("game.status", "game.quit")
        status = mcp.tool("game.status")
        require("tick" in status and status.get("in_match") is False, f"status is {status}")
        mcp.leave()


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-stdio", check))
