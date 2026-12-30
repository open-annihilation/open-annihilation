#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""SIGTERM stops a match on the dummy video driver.

The game runs on the dummy SDL drivers with --mcp and --fark, not
--mcp-http. The check reaches a skirmish, sends SIGTERM, and expects the
process to leave within 10 seconds. A window the player cannot answer must
not wait on the exit question. The log goes to a scratch folder. Tokens are
not printed.
"""
import signal
import sys

import mcp_client

QUIT_TIMEOUT = 10


def check(native, game_dir, folder):
    """Sends SIGTERM to a game that plays a skirmish."""
    with mcp_client.start(native, game_dir, folder, "native-mcp-sigterm", fark=True) as mcp:
        mcp.skirmish("check")
        mcp.settled()
        mcp.process.send_signal(signal.SIGTERM)
        mcp.wait_end(QUIT_TIMEOUT)


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-sigterm", check))
