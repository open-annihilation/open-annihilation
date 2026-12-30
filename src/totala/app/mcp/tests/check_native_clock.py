#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A stepped skirmish run twice, with the same saved-state hash.

Each run sets the speed and steps the same number of ticks. The game runs on the dummy SDL drivers with
--mcp --mcp-clock stepped and --fark. Standard input and output are the
MCP stream. The check clicks through the menus on the automation endpoint,
waits while the tick is held, steps, and reads the match's state hash.
The two runs must name the same tick and the same hash. The hash is read
twice in a run, a moment apart, and those two must match as well: the
clock stays held after the step.
"""
import sys
import time

import mcp_client
from mcp_client import Failure, require

SEED = 20261103
# Long enough for the view to finish moving while the tick is held. The
# state hash includes the camera.
HOLD_SECONDS = 1.0
# Under the ticks one frame of clock.step runs, so the call finishes in that frame.
STEP_TICKS = 40
SPEED = 4


def state_hash(client):
    """Returns the match's saved-state hash."""
    answer = client.request("match", state_hash=True)
    if answer.get("ok") is False:
        raise Failure(f"match was refused: {answer}")
    digest = answer.get("state_hash")
    if not isinstance(digest, str) or len(digest) != 16:
        raise Failure(f"match named no state hash: {answer}")
    try:
        int(digest, 16)
    except ValueError as error:
        raise Failure(f"state hash was {digest!r}") from error
    return digest


def one_run(native, game_dir, folder):
    """Plays one stepped skirmish and returns its tick and state hash."""
    folder.mkdir()
    # The skirmish draws its random seed from the time unless given one.
    with mcp_client.start(native, game_dir, folder, "native-mcp-clock", "--mcp-clock", "stepped", "--seed", str(SEED),
                          fark=True) as mcp:
        mcp.require_tools("clock.mode", "clock.step", "clock.run", "game.speed", "game.status")
        client = mcp.skirmish("check")
        status = mcp.settled()
        held_tick = status.get("tick")
        time.sleep(HOLD_SECONDS)
        still = mcp.tool("game.status")
        require(
            still.get("tick") == held_tick and still.get("paused") is False,
            f"the clock moved while held: {held_tick} then {still}",
        )

        # A speed the match already has is refused, so pick the other one the
        # play check uses. Both runs start from the same preferences, so they
        # pick the same speed and the hashes still match.
        current = status.get("speed")
        target = 12 if current == SPEED else SPEED
        changed = mcp.tool("game.speed", {"speed": target})
        require(changed.get("speed") == target, f"speed answered {changed}")
        require(changed.get("applied_tick") == held_tick, f"speed moved the tick: {changed}")

        stepped = mcp.tool("clock.step", {"ticks": STEP_TICKS})
        require(stepped.get("ran") == STEP_TICKS, f"step ran {stepped}")
        require(stepped.get("events") == [], f"step reported events {stepped}")
        reached = stepped.get("tick")
        require(reached == held_tick + STEP_TICKS, f"step reached {stepped} from {held_tick}")
        seen = mcp.tool("game.status")
        require(seen.get("tick") == reached, f"status tick is {seen.get('tick')} after {reached}")

        digest = state_hash(client)
        time.sleep(0.5)
        again = state_hash(client)
        require(again == digest, f"the hash moved while held: {digest} then {again}")
        require(
            mcp.tool("game.status").get("tick") == reached,
            "the tick moved after the step",
        )
        logged = mcp.log_text()
        require(
            f"mcp: {reached} clock.step {STEP_TICKS}" in logged,
            f"the log has no clock.step line for tick {reached}",
        )
        mcp.leave()
        return {"tick": reached, "state_hash": digest}


def check(native, game_dir, folder):
    """Plays the skirmish twice and compares the hashes."""
    first = one_run(native, game_dir, folder / "run-a")
    second = one_run(native, game_dir, folder / "run-b")
    require(first == second, f"the two runs differ: {first} and {second}")
    return f"tick {first['tick']} hash {first['state_hash']}"


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-clock", check))
