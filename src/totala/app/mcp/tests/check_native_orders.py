#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A skirmish orders its own units over MCP, and refuses an enemy's.

The game runs on the dummy SDL drivers, started with --mcp and --fark, and
without --give-orders, so the commander's queue starts empty. This client
starts a skirmish the way the benchmark does, then selects the commander,
sets its fire order, builds a solar collector, moves, attacks, and reads
the queues back. An order for the enemy commander is refused. Standard
input and output are the MCP stream. The automation endpoint is the socket
--fark-file names, so the two do not share a stream. Its first frame is
hello, carrying the token from the endpoint file. The log, the preferences
and the user folder go to a scratch folder that is new for every run.
"""
import sys
import time

import mcp_client
from mcp_client import commander_of, require

MATCH_TIMEOUT = 180


def queued(result):
    """The primary and secondary orders of an orders.issue or orders.state result."""
    found = []
    for unit in result.get("units") or []:
        found.extend(unit.get("primary") or [])
        found.extend(unit.get("secondary") or [])
    return found


def view_queued(result):
    """The primary and secondary orders of a units.orders result."""
    return (result.get("primary") or []) + (result.get("secondary") or [])


def solar_name(catalog):
    """A build whose unit name ends in SOLAR (ARMSOLAR, CORSOLAR), ARMSOLAR first."""
    types = catalog.get("types") or []
    if len(types) != 1:
        return None
    builds = [str(name).upper() for name in types[0].get("builds") or []]
    for name in builds:
        if name == "ARMSOLAR":
            return name
    for name in builds:
        if name.endswith("SOLAR"):
            return name
    return None


def has_build(orders, name):
    """A mobile build of name."""
    for item in orders:
        kind = str(item.get("kind") or "")
        if str(item.get("build") or "").upper() == name and kind in ("MobileBuild", "VTOL_MobileBuild"):
            return True
    return False


def has_move(orders, x_pixel, z_pixel):
    """A move whose point is the asked x and z."""
    for item in orders:
        kind = str(item.get("kind") or "")
        if kind not in ("Move_Ground", "VTOL_Move", "QMove"):
            continue
        point = item.get("point") or []
        if len(point) >= 3 and point[0] == x_pixel and point[2] == z_pixel:
            return True
    return False


def has_attack(orders, target):
    """An attack whose target is the enemy, or a Suppress order on it."""
    for item in orders:
        kind = str(item.get("kind") or "")
        if item.get("target") != target:
            continue
        if "Attack" in kind or kind == "Suppress":
            return True
    return False


def check(native, game_dir, folder):
    """Orders the commander about, and tries the enemy's."""
    with mcp_client.start(native, game_dir, folder, "native-mcp-orders", fark=True, timeout=180) as mcp:
        mcp.require_tools("orders.issue", "orders.state", "units.select")
        mcp.skirmish("native-mcp-orders")
        mcp.settled(MATCH_TIMEOUT)

        commander = enemy = None
        deadline = time.monotonic() + MATCH_TIMEOUT
        while commander is None or enemy is None:
            mine = mcp.try_tool("units.list", {"owner": "me"})
            full = mcp.try_tool("units.list", {"awareness": "full"})
            commander = commander_of(mine.get("units") or [])
            if commander is not None:
                enemy = commander_of(full.get("units") or [], other_than=commander.get("owner"))
            require(time.monotonic() < deadline, f"the commanders did not appear: {mine} {full}\n{mcp.tail()}")
            time.sleep(0.2)
        commander_id = commander.get("id")
        enemy_id = enemy.get("id")
        position = commander.get("position") or []
        require(
            isinstance(commander_id, int) and isinstance(enemy_id, int) and len(position) >= 3,
            f"the commanders are {commander} and {enemy}",
        )
        origin_x, origin_y, origin_z = position[0], position[1], position[2]

        paused = mcp.tool("game.pause", {"paused": True})
        require(paused.get("paused") is True, f"pause answered {paused}")

        selected = mcp.tool("units.select", {"units": [commander_id]})
        require(commander_id in (selected.get("selected") or []), f"selected is {selected}")
        got = mcp.tool("units.get", {"id": commander_id})
        require(
            ((got.get("unit") or {}).get("flags") or {}).get("selected") is True,
            f"the commander is not selected: {got}",
        )

        refused_select = mcp.try_tool("units.select", {"units": [enemy_id]})
        require(
            "not this machine's" in refused_select.get("_error", ""),
            f"selecting the enemy answered {refused_select}",
        )
        still = mcp.tool("units.get", {"id": commander_id})
        require(
            ((still.get("unit") or {}).get("flags") or {}).get("selected") is True,
            f"the selection changed: {still}",
        )

        standing = mcp.tool("orders.state", {"units": [commander_id], "state": "fire", "value": 1})
        require(
            any(str(item.get("kind") or "") == "Standing_FireOrder" for item in queued(standing)),
            f"the fire order is {standing}",
        )

        catalog = mcp.tool("units.types", {"type": commander.get("type")})
        solar = solar_name(catalog)
        require(solar is not None, f"the commander builds no solar: {catalog}")

        built = mcp.tool("orders.issue", {
            "units": [commander_id], "kind": "build", "type": solar,
            "point": [origin_x + 64, origin_y, origin_z + 32], "append": False})
        require(isinstance(built.get("applied_tick"), int), f"the build named no tick: {built}")
        require(has_build(queued(built), solar), f"the build queue is {built}")
        confirmed = mcp.tool("units.orders", {"id": commander_id})
        require(has_build(view_queued(confirmed), solar), f"units.orders is {confirmed}")

        move_x = origin_x + 48
        move_z = origin_z
        moved = mcp.tool("orders.issue", {
            "units": [commander_id], "kind": "move", "point": [move_x, origin_y, move_z], "append": True})
        require(has_build(queued(moved), solar), f"the build left the queue: {moved}")
        require(has_move(queued(moved), move_x, move_z), f"the move queue is {moved}")

        enemy_before = mcp.tool("units.get", {"id": enemy_id, "awareness": "full"})
        enemy_order = (enemy_before.get("unit") or {}).get("order")

        attacked = mcp.tool("orders.issue", {
            "units": [commander_id], "kind": "attack", "target": enemy_id, "append": False})
        require(has_attack(queued(attacked), enemy_id), f"the attack queue is {attacked}")

        refused = mcp.try_tool("orders.issue", {"units": [enemy_id], "kind": "move", "point": [move_x, move_z]})
        require(
            "not this machine's" in refused.get("_error", ""),
            f"ordering the enemy answered {refused}",
        )
        enemy_after = mcp.tool("units.get", {"id": enemy_id, "awareness": "full"})
        require(
            (enemy_after.get("unit") or {}).get("order") == enemy_order,
            f"the enemy's order changed from {enemy_order!r} to {enemy_after}",
        )

        logged = mcp.log_text()
        for detail in (
            "orders.state fire",
            "orders.issue build",
            "orders.issue move",
            "orders.issue attack",
            "units.select",
        ):
            require(detail in logged, f"the log has no {detail!r} line\n{mcp.tail()}")

        mcp.leave()


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-orders", check))
