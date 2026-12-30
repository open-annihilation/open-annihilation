#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A skirmish's sight matches the minimap's fog, over MCP.

The game runs on the dummy SDL drivers, started with --mcp and --fark.
This client starts a skirmish the way the benchmark does, then reads
map.visibility for sight and explored and compares each grid with the
minimap field of the same answer. It also reads map.info and map.radar.
Standard input and output are the MCP stream. The automation endpoint is
the socket --fark-file names, so the two do not share a stream. Its first
frame is hello, carrying the token from the endpoint file. The log, the
preferences and the user folder go to a scratch folder that is new for
every run.
"""
import sys
import time

import mcp_client
from mcp_client import Failure, require

MATCH_TIMEOUT = 180
PNG_CELLS = 256 * 256
PNG_PREFIX = "iVBORw0KGgo"


def expand_runs(runs, width, height, label):
    """Expands run-length pairs into one 0 or 1 per cell."""
    cells = []
    require(isinstance(runs, list), f"{label} runs are {runs!r}")
    for run in runs:
        require(isinstance(run, list) and len(run) == 2, f"{label} run {run!r}")
        count, value = run
        require(isinstance(count, int) and count > 0, f"{label} run {run!r}")
        require(value in (0, 1), f"{label} run {run!r}")
        cells.extend([value] * count)
    require(
        len(cells) == width * height,
        f"{label} covers {len(cells)} cells of a {width} by {height} grid",
    )
    return cells


def first_difference(left, right):
    """The first index where two grids differ, or None."""
    for index, (one, other) in enumerate(zip(left, right)):
        if one != other:
            return index
    if len(left) != len(right):
        return min(len(left), len(right))
    return None


def wait_fog(mcp, layer):
    """Reads one layer until its grid matches the minimap and is partly on.

    A missing grid, or one that is all on or all off, is waited out: the
    match may not have a sight grid on the first frames. A grid that is
    present and differs from the minimap fails at once.
    """
    deadline = time.monotonic() + MATCH_TIMEOUT
    last = None
    while time.monotonic() < deadline:
        last = mcp.try_tool("map.visibility", {"player": "me", "layer": layer, "cell": 32, "format": "rle"})
        if "_error" in last or "rle" not in last or "minimap" not in last:
            time.sleep(0.2)
            continue
        width = last.get("w")
        height = last.get("h")
        require(
            isinstance(width, int) and isinstance(height, int) and width > 0 and height > 0,
            f"{layer} is {last}",
        )
        cells = expand_runs(last["rle"], width, height, layer)
        fog = expand_runs(last["minimap"], width, height, f"{layer} minimap")
        differ = first_difference(cells, fog)
        if differ is not None:
            raise Failure(f"{layer} differs from the minimap at cell {differ}")
        total = sum(cells)
        if 0 < total < len(cells):
            return last
        time.sleep(0.2)
    raise Failure(
        f"{layer} never matched a partial minimap fog: {last}\n{mcp.tail()}"
    )


def check(native, game_dir, folder):
    """Compares a skirmish's sight with its minimap, and reads its map and radar."""
    with mcp_client.start(native, game_dir, folder, "native-mcp-map", fark=True, timeout=180) as mcp:
        mcp.require_tools("map.info", "map.visibility", "map.radar", "game.quit")
        mcp.skirmish("native-mcp-map")
        sight = wait_fog(mcp, "sight")
        wait_fog(mcp, "explored")

        refused = mcp.try_tool("map.visibility", {"player": "1", "layer": "sight"})
        require(
            refused.get("_error") == "another player's view needs full awareness",
            f"another player's sight was {refused}",
        )
        other = mcp.tool("map.visibility", {"player": "1", "layer": "sight", "awareness": "full", "cell": 32})
        require(other.get("player") == 1, f"full awareness returned {other}")

        png_cell = 32
        if sight["w"] * sight["h"] > PNG_CELLS:
            png_cell = 128
        png = mcp.try_tool("map.visibility", {"layer": "sight", "format": "png", "cell": png_cell})
        if png.get("_error") == "png needs a coarser cell":
            png_cell = 512
            png = mcp.try_tool("map.visibility", {"layer": "sight", "format": "png", "cell": png_cell})
        require(
            isinstance(png.get("png"), str) and png["png"].startswith(PNG_PREFIX),
            f"the png is {str(png)[:200]}",
        )

        info = mcp.tool("map.info", {"cell": 128})
        heights = info.get("heights")
        require(isinstance(heights, list), f"map.info is {info}")
        require(
            len(heights) == info.get("cells_x") * info.get("cells_z"),
            f"heights cover {len(heights)} of {info.get('cells_x')} by {info.get('cells_z')}",
        )
        require(isinstance(info.get("features"), list), f"features are {info.get('features')}")
        require(isinstance(info.get("metal"), list), f"metal is {info.get('metal')}")
        require(isinstance(info.get("name"), str), f"the map name is {info.get('name')!r}")

        radar = mcp.tool("map.radar")
        require(isinstance(radar.get("kept"), bool), f"map.radar is {radar}")
        contacts = radar.get("contacts")
        require(isinstance(contacts, list), f"contacts are {contacts}")
        identity = {"id", "type", "owner"}
        position = {"x", "y", "z", "radar", "sonar"}
        for contact in contacts:
            require(isinstance(contact, dict), f"a contact is {contact}")
            require(set(contact) == position, f"a contact is {contact}")
            require(identity.isdisjoint(contact), f"a contact names itself: {contact}")
        hidden = mcp.try_tool("map.radar", {"player": "1"})
        require(
            hidden.get("_error") == "another player's view needs full awareness",
            f"another player's radar was {hidden}",
        )

        mcp.leave()


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-map", check))
