#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A Brain Lab record names a built-in seat's own level, and turn times.

A built-in seat set to hard is level hard in the record header. With
--brain-turn-times the record holds one turn line per seat per turn. The
same match without that flag has the same digest and the same record with
those lines left out.
"""

import json
from pathlib import Path
import re
import tempfile

import native_check
from native_check import require


TICKS = "30"
RUN_TIMEOUT_SECONDS = 300
DIGEST = re.compile(r"^brain lab: digest ([0-9a-f]{16})$")
TURN = re.compile(r'^\{"kind":"turn","tick":(\d+),"seat":(\d+),"micros":(\d+),"charge":(\d+)\}$')

MANIFEST = """oabrain: 1
id: steady-commander
name: "Steady Commander"
version: "1.2"
author:
  name: "Ridge Testers"
description: "Holds the line."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: calm
    name: "Calm"
    difficulty: easy
"""

SCRIPT = """local hooks = {}
function hooks.onTick(tick)
  local total = 0
  for step = 1, 64 do
    total = total + step
  end
end
return hooks
"""

SETUP = """brain-lab: 1
map: Ashap Plateau
seats:
  - brain: ./packages/steady-commander
    level: calm
    side: 0
  - brain: builtin
    level: hard
    side: 1
seed: 4242
"""


def launch(native, game_dir, work, name, extra):
    """Runs the game once with fresh preferences. Returns the status and the output."""
    return native_check.launch(native, game_dir, work, name, *extra, user_folder=work / f"{name}-user",
                               timeout=RUN_TIMEOUT_SECONDS)


def digest_of(output):
    """The world digest, or None when the report has none."""
    for line in output.splitlines():
        found = DIGEST.match(line)
        if found:
            return found.group(1)
    return None


def without_turns(text):
    """The record with its turn lines removed."""
    kept = []
    for line in text.splitlines(keepends=True):
        if line.startswith('{"kind":"turn"'):
            continue
        kept.append(line)
    return "".join(kept)


def main():
    arguments = native_check.arguments(__doc__)
    native = arguments.native
    game_dir = arguments.game_dir
    with tempfile.TemporaryDirectory(prefix="brain-turns-", dir=arguments.scratch_root) as scratch:
        work = Path(scratch)
        steady = work / "packages" / "steady-commander"
        steady.mkdir(parents=True)
        (steady / "oabrain.yaml").write_text(MANIFEST, encoding="utf-8")
        (steady / "brain.lua").write_text(SCRIPT, encoding="utf-8")
        setup = work / "lab.yaml"
        setup.write_text(SETUP, encoding="utf-8")
        timed_path = work / "timed.jsonl"
        plain_path = work / "plain.jsonl"
        common = [
            "--headless-check",
            "--match-ticks",
            TICKS,
            "--brain-lab",
            str(setup),
            "--brain-record",
        ]
        status, timed_out = launch(
            native, game_dir, work, "timed", [*common, str(timed_path), "--brain-turn-times"]
        )
        require(status == 0, timed_out, f"the timed match exited with {status}")
        status, plain_out = launch(
            native, game_dir, work, "plain", [*common, str(plain_path)]
        )
        require(status == 0, plain_out, f"the plain match exited with {status}")
        timed_digest = digest_of(timed_out)
        plain_digest = digest_of(plain_out)
        require(timed_digest is not None, timed_out, "the timed match printed no digest")
        require(
            timed_digest == plain_digest,
            timed_out + plain_out,
            f"digests differ: {timed_digest} and {plain_digest}",
        )
        timed = timed_path.read_text(encoding="utf-8")
        plain = plain_path.read_text(encoding="utf-8")
        require(without_turns(timed) == plain, timed + "\n---\n" + plain, "the records differ beyond turn lines")
        header = json.loads(timed.splitlines()[0])
        seats = header["seats"]
        require(
            seats[1]["brain"] == "builtin" and seats[1]["level"] == "hard",
            timed,
            f"the built-in header level was {seats[1]!r}",
        )
        require(seats[0]["level"] == "calm", timed, f"the brain's level was {seats[0]!r}")
        by_tick = {}
        turn_count = 0
        for line in timed.splitlines():
            matched = TURN.match(line)
            if not matched:
                require(not line.startswith('{"kind":"turn"'), timed, f"a turn line was malformed: {line}")
                continue
            turn_count += 1
            tick = int(matched.group(1))
            seat = int(matched.group(2))
            charge = int(matched.group(4))
            by_tick.setdefault(tick, []).append((seat, charge))
        require(turn_count > 0, timed, "the record has no turn line")
        for tick, rows in by_tick.items():
            require(
                sorted(seat for seat, _charge in rows) == [1, 2],
                timed,
                f"tick {tick} did not name both seats once: {rows}",
            )
            for seat, charge in rows:
                if seat == 2:
                    require(charge == 0, timed, f"the built-in seat was charged {charge} at tick {tick}")
        end = None
        for line in timed_out.splitlines():
            if line.startswith("brain lab: end tick "):
                end = int(line.split()[4])
        require(end is not None, timed_out, "the report has no end tick")
        require(
            sorted(by_tick) == list(range(end + 1)),
            timed,
            f"turn ticks {sorted(by_tick)} are not 0 through {end}",
        )
        charged = 0
        for rows in by_tick.values():
            for seat, charge in rows:
                if seat == 1:
                    charged += charge
        instruction_total = None
        for line in timed_out.splitlines():
            if line.startswith("brain lab: seat 1 ") and " instructions " in line:
                instruction_total = int(line.split(" instructions ", 1)[1].split()[0])
        require(instruction_total is not None, timed_out, "the report has no instruction total")
        require(charged > 0, timed, "seat 1 was charged nothing")
        require(
            charged <= instruction_total,
            timed_out,
            f"seat 1 charges {charged} pass the instruction total {instruction_total}",
        )

        stage = work / "local.stage"
        stage.write_text("unit 1 CORAK 400 400 0\n", encoding="utf-8")
        staged_path = work / "staged.jsonl"
        status, staged_out = launch(
            native,
            game_dir,
            work,
            "staged",
            [
                "--headless-check",
                "--seed",
                "4242",
                "--match-ticks",
                TICKS,
                "--stage",
                str(stage),
                "--brain-record",
                str(staged_path),
                "--brain-turn-times",
            ],
        )
        require(status == 0, staged_out, f"the staged match exited with {status}")
        staged = staged_path.read_text(encoding="utf-8")
        staged_header = json.loads(staged.splitlines()[0])
        header_seats = {seat["seat"] for seat in staged_header["seats"]}
        require(1 not in header_seats, staged, "the local seat is in the header")
        staged_turns = 0
        for line in staged.splitlines():
            matched = TURN.match(line)
            if not matched:
                continue
            seat = int(matched.group(2))
            require(
                seat in header_seats,
                staged,
                f"a turn line names seat {seat}, which the header omits",
            )
            require(seat != 1, staged, "a turn line names seat 1")
            staged_turns += 1
        require(
            staged_turns == int(TICKS) + 1,
            staged,
            f"the computer seat has {staged_turns} turn lines, not one a tick for ticks 0 to {TICKS}",
        )


if __name__ == "__main__":
    native_check.run(main, "brain turn times")
