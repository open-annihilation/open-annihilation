#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""game.speed and game.pause in a skirmish, reported by game.status.

The game runs on the dummy SDL drivers with --mcp and --fark. Standard
input and output are the MCP stream; the log goes to a scratch folder, so
a log line is not an MCP message. The check clicks through the menus on
the automation endpoint. The preferences hold a game speed of 0, at which
no tick would run, so the match has to start at the normal speed and
advance. The check then sets the speed and pauses and resumes. Each
answer names the tick the change landed on, and game.status reports the
same speed and pause. game.quit then leaves the game.
"""
import sys
import time

import mcp_client
from mcp_client import automation, SETTLE_TIMEOUT, require

NORMAL_SPEED = 10


def check(native, game_dir, folder):
    """Changes the speed of a skirmish, then pauses and resumes it."""
    # A saved speed of 0, which a mod's wider speed range can leave behind.
    preferences = automation.PREFERENCES + '"Total Annihilation|gamespeed" "0"\n'
    with mcp_client.start(native, game_dir, folder, "native-mcp-play", preferences=preferences, fark=True) as mcp:
        mcp.require_tools("game.speed", "game.pause", "game.status")
        mcp.skirmish("check")
        status = mcp.settled()
        current = status["speed"]
        require(current == NORMAL_SPEED, f"a saved speed of 0 started the match at {status}")
        started_at = status.get("tick")
        require(isinstance(started_at, int), f"status names no tick: {status}")
        deadline = time.monotonic() + SETTLE_TIMEOUT
        while mcp.tool("game.status").get("tick", 0) <= started_at:
            require(time.monotonic() < deadline, f"no tick ran after {started_at}")
            time.sleep(0.1)
        target = 4
        changed = mcp.tool("game.speed", {"speed": target})
        applied = changed.get("applied_tick")
        require(changed.get("speed") == target, f"speed answered {changed}")
        require(isinstance(applied, int), f"speed named no tick: {changed}")
        seen = mcp.tool("game.status")
        require(seen.get("speed") == target, f"status speed is {seen}")
        require(
            isinstance(seen.get("tick"), int) and seen["tick"] >= applied,
            f"status tick is {seen.get('tick')} after {applied}",
        )

        paused = mcp.tool("game.pause", {"paused": True})
        pause_tick = paused.get("applied_tick")
        require(paused.get("paused") is True, f"pause answered {paused}")
        require(isinstance(pause_tick, int), f"pause named no tick: {paused}")
        held = mcp.tool("game.status")
        require(held.get("paused") is True, f"status pause is {held}")
        require(
            isinstance(held.get("tick"), int) and held["tick"] >= pause_tick,
            f"status tick is {held.get('tick')} after pause {pause_tick}",
        )

        resumed = mcp.tool("game.pause", {"paused": False})
        resume_tick = resumed.get("applied_tick")
        require(resumed.get("paused") is False, f"resume answered {resumed}")
        require(isinstance(resume_tick, int), f"resume named no tick: {resumed}")
        running = mcp.tool("game.status")
        require(running.get("paused") is False, f"status after resume is {running}")
        require(running.get("speed") == target, f"status speed after resume is {running}")

        logged = mcp.log_text()
        require(
            f"mcp: {applied} game.speed {target}" in logged,
            f"the log has no speed line for tick {applied}",
        )
        require(
            f"mcp: {pause_tick} game.pause paused" in logged,
            f"the log has no pause line for tick {pause_tick}",
        )
        require(
            f"mcp: {resume_tick} game.pause resumed" in logged,
            f"the log has no resume line for tick {resume_tick}",
        )
        mcp.leave()


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-play", check))
