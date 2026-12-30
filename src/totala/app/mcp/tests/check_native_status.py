#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A skirmish read through game.info and game.status.

The game runs on the dummy SDL drivers with --mcp --mcp-clock stepped and
--fark. Standard input and output are the MCP stream. The check reads the
engine version and the mod before the match, starts a skirmish, and checks
the unit limit, the local metal and energy, a clock that advances, and a
computer player's economy left unread.
"""
import sys

import mcp_client
from mcp_client import automation, require

SEED = 20261103
UNIT_LIMIT = 400
# Long enough for a commander's storage to be copied into the player.
FILL_TICKS = 60
# A few seconds of the simulation, under the ticks one frame of clock.step runs.
STEP_TICKS = 90
PREFERENCES = automation.PREFERENCES + f'"open-annihilation.unit-limit" "{UNIT_LIMIT}"\n'


def positive(value):
    """True when a JSON number is above zero."""
    return type(value) in (int, float) and value > 0


def local_economy(status):
    """Returns the local player's economy, or None."""
    for player in status.get("players") or []:
        if player.get("local") is True:
            return player.get("economy")
    return None


def stores_ready(economy):
    """True when metal and energy each have an amount and a storage above zero."""
    if not isinstance(economy, dict):
        return False
    for name in ("metal", "energy"):
        store = economy.get(name)
        if not isinstance(store, dict):
            return False
        if not positive(store.get("amount")) or not positive(store.get("storage")):
            return False
    return True


def check(native, game_dir, folder):
    """Starts one skirmish and reads game.info and game.status."""
    with mcp_client.start(native, game_dir, folder, "native-mcp-status", "--mcp-clock", "stepped", "--seed", str(SEED),
                          preferences=PREFERENCES, fark=True) as mcp:
        version = mcp.server.get("version")
        require(isinstance(version, str) and version != "", f"initialize named no version: {mcp.server}")
        mcp.require_tools("game.info", "game.status")
        automation.wait_screen(mcp.automation("check"), "main_menu")
        before = mcp.tool("game.info")
        require(before.get("in_match") is False, f"a match was running at the menu: {before}")
        require(
            before.get("engine") == version,
            f"engine was {before.get('engine')}, initialize {version}",
        )
        require(before.get("mod") is None, f"the base game named a mod: {before.get('mod')}")

        mcp.skirmish("check")
        status = mcp.settled()
        info = mcp.tool("game.info")
        require(info.get("in_match") is True, f"game.info left the match: {info}")
        require(info.get("engine") == version, f"engine changed to {info.get('engine')}")
        require(info.get("mod") is None, f"the skirmish named a mod: {info.get('mod')}")
        rules = info.get("rules") or {}
        require(
            rules.get("unit_limit") == UNIT_LIMIT,
            f"game.info unit limit is {rules.get('unit_limit')}",
        )
        require(
            status.get("unit_limit") == UNIT_LIMIT,
            f"game.status unit limit is {status.get('unit_limit')}",
        )

        economy = local_economy(status)
        if not stores_ready(economy):
            mcp.tool("clock.step", {"ticks": FILL_TICKS})
            status = mcp.tool("game.status")
            economy = local_economy(status)
        require(stores_ready(economy), f"the local economy is {economy}")

        held = status.get("clock") or {}
        held_tick = held.get("tick")
        require(isinstance(held_tick, int), f"the clock named no tick: {status}")
        stepped = mcp.tool("clock.step", {"ticks": STEP_TICKS})
        require(stepped.get("ran") == STEP_TICKS, f"step ran {stepped}")
        seen = mcp.tool("game.status")
        clock = seen.get("clock") or {}
        require(
            isinstance(clock.get("tick"), int) and clock["tick"] > held_tick,
            f"the clock stayed at {held_tick}: {clock}",
        )
        require(
            isinstance(clock.get("seconds"), int) and clock["seconds"] > held.get("seconds", -1),
            f"the seconds stayed: {held} then {clock}",
        )
        require(
            isinstance(clock.get("display"), str) and clock["display"] != held.get("display"),
            f"the display stayed {held.get('display')}: {clock}",
        )
        require(
            isinstance(seen.get("tick"), int) and seen["tick"] > status.get("tick"),
            f"the match tick stayed: {seen.get('tick')}",
        )

        computer = None
        for player in seen.get("players") or []:
            if player.get("computer") is True:
                computer = player
                break
        require(computer is not None, f"the match seated no computer: {seen}")
        require(computer.get("economy") is None, f"the computer's economy was read: {computer}")

        mcp.leave()


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-status", check))
