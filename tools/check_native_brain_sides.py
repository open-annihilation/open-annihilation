#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A headless brain match seats each player on the side --brain-sides names.

Each play is the built-in player against itself on Ashap Plateau at seed
4242 for 900 ticks, with a match export. The first names no sides: seat 1
plays side 0 and seat 2 side 1. Naming those sides, `0,1`, must print the
same report and write the same export, byte for byte. `1,0` swaps the
sides: the report and the export's header must say so, each seat must
start with the units the other seat started with, and the digest must be
another. `1,1` puts both seats on the second side. A side the game does
not have is refused with its sentence and status 1, and plays no match;
the sentence keeps the report's English under a German interface.

With --sides-fixture, the folder of a mod with seven sides, seat 1 plays
that mod's third side, side 2: the match must play to its end with the
report and the export's header naming that side, and side 7 must be
refused by the count of the mod's sides.
"""

import argparse
import json
from pathlib import Path
import tempfile

import check_native_brain_match as brain_match

TICKS = 900
SEATS = "builtin,builtin"
LEVELS = "hard,hard"
# The sides of the mod --sides-fixture names, and the first of them that
# the game itself does not have.
FIXTURE_SIDES = 7
FIXTURE_THIRD_SIDE = 2


def sides_command(export, extra):
    """The match every play of this check runs, with its export and more options."""
    return (
        brain_match.match_command(SEATS, LEVELS, str(TICKS))
        + ["--match-export", str(export)]
        + extra
    )


def seat_sides(lines):
    """The side each seat's line names, seat 1 first."""
    sides = []
    for seat in (1, 2):
        prefix = f"brain match: seat {seat} built-in level hard side "
        named = [line[len(prefix):] for line in lines if line.startswith(prefix)]
        sides.append(named[0] if len(named) == 1 else None)
    return sides


def export_records(export):
    """Every line of a match export."""
    return [json.loads(line) for line in export.read_text(encoding="utf-8").splitlines()]


def header_sides(records):
    """The side the export's header gives each player, by slot."""
    players = sorted(records[0]["players"], key=lambda player: player["slot"])
    return [player["side"] for player in players]


def first_units(records, slot):
    """The types of the units a slot held when the match began."""
    return sorted(
        record["type"]
        for record in records
        if record.get("kind") == "created" and record["slot"] == slot and record["tick"] <= 1
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--sides-fixture", type=Path)
    parser.add_argument("--scratch-root", type=Path)
    arguments = parser.parse_args()
    native = arguments.native.resolve()
    game_dir = arguments.game_dir.resolve()
    require = brain_match.require
    if arguments.scratch_root:
        arguments.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="brain-sides-", dir=arguments.scratch_root) as scratch:
        work = Path(scratch)
        user = work / "user"
        user.mkdir()

        def played(name, extra, sides, header):
            """Plays a match to its end. Returns its report, its export's lines and its output."""
            export = work / f"{name}.jsonl"
            status, output = brain_match.play(
                native, game_dir, work, user, name, sides_command(export, extra)
            )
            lines = brain_match.report_lines(output)
            require(status == 0, output, f"{name} exited with {status}")
            require(
                f"brain match: end tick {TICKS} winner none reason time" in lines,
                output,
                f"{name} did not play its {TICKS} ticks",
            )
            require(brain_match.digest_of(lines) is not None, output, f"{name} printed no digest")
            require(
                seat_sides(lines) == sides,
                output,
                f"{name}'s report names the sides {seat_sides(lines)}, not {sides}",
            )
            records = export_records(export)
            require(
                header_sides(records) == header,
                output,
                f"{name}'s export names the sides {header_sides(records)}, not {header}",
            )
            return lines, records, output

        def refused(name, extra, sentence):
            """A play that must stop before its match, with one sentence and status 1."""
            status, output = brain_match.play(
                native, game_dir, work, user, name, sides_command(work / f"{name}.jsonl", extra)
            )
            lines = brain_match.report_lines(output)
            require(status == 1, output, f"{name} exited with {status}, not 1")
            require(lines == [sentence], output, f"{name} printed {lines}, not {[sentence]}")

        plain_lines, plain_records, plain_out = played("plain", [], ["0", "1"], ["arm", "core"])
        named_lines, _, named_out = played(
            "named", ["--brain-sides", "0,1"], ["0", "1"], ["arm", "core"]
        )
        require(
            named_lines == plain_lines,
            named_out,
            "--brain-sides 0,1 printed another report than no --brain-sides",
        )
        require(
            (work / "named.jsonl").read_bytes() == (work / "plain.jsonl").read_bytes(),
            named_out,
            "--brain-sides 0,1 wrote another match export than no --brain-sides",
        )

        swapped_lines, swapped_records, swapped_out = played(
            "swapped", ["--brain-sides", "1,0"], ["1", "0"], ["core", "arm"]
        )
        require(
            first_units(plain_records, 0) != first_units(plain_records, 1)
            and first_units(plain_records, 0),
            plain_out,
            "the two sides start with the same units, so a swap cannot be seen",
        )
        require(
            first_units(swapped_records, 0) == first_units(plain_records, 1)
            and first_units(swapped_records, 1) == first_units(plain_records, 0),
            swapped_out,
            "the swapped seats did not start with each other's units",
        )
        require(
            brain_match.digest_of(swapped_lines) != brain_match.digest_of(plain_lines),
            swapped_out,
            "the swapped sides played to the digest of the sides left as they were",
        )

        _, same_records, same_out = played(
            "one-side", ["--brain-sides", "1,1"], ["1", "1"], ["core", "core"]
        )
        require(
            first_units(same_records, 0) == first_units(plain_records, 1)
            and first_units(same_records, 1) == first_units(plain_records, 1),
            same_out,
            "two seats on the second side did not both start with its units",
        )

        refused(
            "past-the-game",
            ["--brain-sides", "0,2"],
            "brain match: seat 2: side 2 is not one of this game's 2 sides",
        )
        refused(
            "past-the-game-german",
            ["--brain-sides", "0,2", "german"],
            "brain match: seat 2: side 2 is not one of this game's 2 sides",
        )

        if arguments.sides_fixture:
            fixture = arguments.sides_fixture.resolve()
            if not fixture.is_dir():
                raise brain_match.ScriptFailure(f"{fixture} is not a mod's folder")
            mod = ["--mod-dir", str(fixture)]
            third = str(FIXTURE_THIRD_SIDE)
            _, third_records, third_out = played(
                "third-side", mod + ["--brain-sides", f"{third},0"], [third, "0"], [third, "arm"]
            )
            require(
                first_units(third_records, 0)
                and first_units(third_records, 0) != first_units(plain_records, 0),
                third_out,
                "the seat on the mod's third side started with the first side's units",
            )
            refused(
                "past-the-mod",
                mod + ["--brain-sides", f"0,{FIXTURE_SIDES}"],
                f"brain match: seat 2: side {FIXTURE_SIDES} is not one of this game's "
                f"{FIXTURE_SIDES} sides",
            )
    print(
        "brain sides check: the sides left out are 0 and 1, swapped and shared sides play, "
        "and a side the game lacks is refused"
        + (", under a mod with seven sides too" if arguments.sides_fixture else "")
    )


if __name__ == "__main__":
    main()
