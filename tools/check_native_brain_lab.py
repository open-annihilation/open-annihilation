#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Brain Lab matches of 2 and 10 computer seats start and play, headless and in a window.

Each headless play is Ashap Plateau for 600 ticks with a fresh preferences
file. Two seats, a brain folder against the built-in player, report the
same lines twice, and a third time with the brain log written. A brain that
draws with brain.debug reports the same lines and digest with the brain log
written as without, and the log holds its shapes. Ten built-in
seats on two teams report each seat. A time limit ends a match early, and a
missing map, a brain that cannot be seated and a setup file with a mistake
are refused with their reasons. A window started with --brain-lab starts
the match once the main menu shows. Last, --check-brain-lab starts one from
the Library's Brains tab, its map chosen in the map browser by the keys and
by the pointer, the setup's preview marking each start position and the
pointed seat's own, random starts, a seat past a map's players and an
installed pack's map, and checks the panels: the seat bar, whose rows
move the camera onto a seat, the clock, the console, the timeline and the
unit inspector, which shows a clicked unit as the match holds it and leaves
the match's digest as it was; each panel collapses to its title bar and
shows again, the dock resizes, the inspector's parts collapse, it moves,
resizes and docks again, and its orders read as words; and the
battlefield draws a brain's brain.debug shapes, which leave the digest as
it was too, and the editor edits an installed brain's Workbench copy and
marks the line of a mistake a save finds, a reload seats the edited code
mid-match with what the old code's save kept, the match played again to a
tick it passed reaches the digest it had there, a reload of a manifest that
cannot be read or lacks the seat's level leaves the old code playing while
a script that does not load stops the seat, and a click on a stop opens
its source line in the editor. A brain that calls brain.debug.pause plays
alike headless with its pauses logged and without, and in the window the
editor leaves Brain Lab's keys to the match until its lines are clicked,
folds and unfolds Lua blocks, Find shows what it finds, a replay keeps the
camera and the console's filters, and brain.debug.pause stops the match at
its calls unless Ignore pauses is ticked, with the same digests either way.
A brain that errors suspends at its line with Stop on errors: Continue,
Reload and continue and Let the engine play each do as they say, a replay
runs past the suspends with the choices made, Let the engine play reaches
the digest Stop on errors off reaches, two seats erring at once are both
listed, and an endless loop suspends too.
"""

import argparse
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import native_offline

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through; empty runs the executable directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))

MAP = "Ashap Plateau"
TICKS = "600"
RUN_TIMEOUT_SECONDS = 300

TWO_HEADING = re.compile(r"^brain lab: map Ashap Plateau seats 2 seed 4242 ticks 600$")
TEN_HEADING = re.compile(r"^brain lab: map Ashap Plateau seats 10 seed 77 ticks 600$")
STEADY = re.compile(r"^brain lab: seat 1 steady-commander 1\.2 level calm side 0 team none$")
BUILTIN = re.compile(r"^brain lab: seat (\d+) built-in level (easy|medium|hard) side (\d) team (none|\d)$")
TOTALS = re.compile(
    r"^brain lab: seat (\d+) units -?\d+ built -?\d+ lost -?\d+ kills -?\d+ "
    r"metal -?\d+ energy -?\d+ metal-produced -?\d+ energy-produced -?\d+ "
    r"instructions (-|\d+) status (playing|built-in|stopped-at \d+)$"
)
DIGEST = re.compile(r"^brain lab: digest ([0-9a-f]{16})$")

STEADY_MANIFEST = """oabrain: 1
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

# The commander walks a little every 150 ticks, from draws of its own.
STEADY_SCRIPT = """local hooks = {}
function hooks.onTick(tick)
  if tick % 150 == 0 then
    local dx = brain.random(401) - 201
    local dz = brain.random(401) - 201
    pcall(function()
      local unit = me:units()[1]
      if unit ~= nil and type(unit.move) == "function" then
        unit:move({x = unit.x + dx, z = unit.z + dz})
      end
    end)
  end
end
return hooks
"""

# Draws each shape every turn, and on tick 20 more than a turn keeps.
PAINTER_SCRIPT = """local hooks = {}
function hooks.onTick(tick)
  local lead = me:units()[1]
  if lead ~= nil then
    brain.debug.line({x = lead.x, z = lead.z}, {x = lead.x + 160, z = lead.z}, 0xff0000)
    brain.debug.circle({x = lead.x, z = lead.z}, 96)
    brain.debug.text({x = lead.x, z = lead.z + 80}, "tick " .. tick)
    brain.debug.mark(lead, "lead", 0x00ff00)
  end
  if tick == 20 then
    for index = 1, 300 do
      brain.debug.circle({x = 64 + index, z = 64}, 4)
    end
  end
end
return hooks
"""

# Pauses Brain Lab twice on tick 30 and once on tick 50; headless, nothing stops.
PAUSER_SCRIPT = """local hooks = {}
function hooks.onTick(tick)
  if tick == 30 then
    brain.debug.pause("first stop")
    brain.debug.pause()
  end
  if tick == 50 then
    brain.debug.pause("second stop " .. tick)
  end
end
return hooks
"""

TWO_SEATS = """brain-lab: 1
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


def ten_seats():
    """Ten built-in seats, alternating sides, teams 1 and 2."""
    lines = ["brain-lab: 1", "map: Ashap Plateau", "seats:"]
    for seat in range(10):
        lines.append("  - brain: builtin")
        lines.append(f"    side: {seat % 2}")
        lines.append(f"    team: {seat % 2 + 1}")
    lines.append("seed: 77")
    return "\n".join(lines) + "\n"


class ScriptFailure(Exception):
    """A play that did not do what the check asked."""


def require(condition, output, message):
    """Stops the check when a play did not do what it should."""
    if condition:
        return
    print(output, end="" if output.endswith("\n") or output == "" else "\n")
    raise ScriptFailure(message)


def launch(native, game_dir, work, name, extra):
    """Runs the game once with fresh preferences. Returns the status and the output."""
    preferences = work / f"{name}.conf"
    native_offline.ensure(preferences)
    environment = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    command = [
        *RUNNER,
        str(native),
        "--game-dir",
        str(game_dir),
        "--skip-intro",
        "--mute",
        "--preferences-file",
        str(preferences),
        "--user-folder",
        str(work / f"{name}-user"),
        "--data-dir",
        str(work / f"{name}-data"),
        *extra,
    ]
    result = subprocess.run(
        command,
        cwd=work,
        env=environment,
        timeout=RUN_TIMEOUT_SECONDS,
        check=False,
        capture_output=True,
        text=True,
        errors="replace",
    )
    return result.returncode, result.stdout + result.stderr


def headless(setup, ticks=TICKS):
    """The headless command for a setup file."""
    return ["--headless-check", "--match-ticks", ticks, "--brain-lab", str(setup)]


def report_lines(output):
    """The lines the Brain Lab report printed."""
    return [line for line in output.splitlines() if line.startswith("brain lab: ")
            and not line.startswith("brain lab: started ")]


def digest_of(lines):
    """The world digest, or None when the report has none."""
    for line in lines:
        found = DIGEST.match(line)
        if found:
            return found.group(1)
    return None


def totals(lines):
    """Each seat's instructions and status, by seat number."""
    found = {}
    for line in lines:
        matched = TOTALS.match(line)
        if matched:
            found[int(matched.group(1))] = (matched.group(2), matched.group(3))
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--scratch-root", type=Path)
    arguments = parser.parse_args()
    native = arguments.native.resolve()
    game_dir = arguments.game_dir.resolve()
    if arguments.scratch_root:
        arguments.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="brain-lab-", dir=arguments.scratch_root) as scratch:
        work = Path(scratch)
        steady = work / "packages" / "steady-commander"
        steady.mkdir(parents=True)
        (steady / "oabrain.yaml").write_text(STEADY_MANIFEST, encoding="utf-8")
        (steady / "brain.lua").write_text(STEADY_SCRIPT, encoding="utf-8")
        two = work / "two.yaml"
        two.write_text(TWO_SEATS, encoding="utf-8")
        ten = work / "ten.yaml"
        ten.write_text(ten_seats(), encoding="utf-8")

        # Two seats: a brain folder read from the setup's folder, and the built-in player.
        status, first_out = launch(native, game_dir, work, "two-first", headless(two))
        first = report_lines(first_out)
        require(status == 0, first_out, f"the two-seat match exited with {status}")
        require(TWO_HEADING.match(first[0]) is not None, first_out, f"heading was {first[0]!r}")
        require(STEADY.match(first[1]) is not None, first_out, f"seat 1 was {first[1]!r}")
        require(
            first[2] == "brain lab: seat 2 built-in level hard side 1 team none",
            first_out,
            f"seat 2 was {first[2]!r}",
        )
        require(
            first[3] == "brain lab: end tick 600 winner none reason time",
            first_out,
            f"the end was {first[3]!r}",
        )
        seats = totals(first)
        require(seats.keys() == {1, 2}, first_out, "a totals line is missing")
        require(seats[1][1] == "playing" and seats[1][0] not in ("-", "0"), first_out,
                f"seat 1 totals were {seats[1]}")
        require(seats[2] == ("-", "built-in"), first_out, f"seat 2 totals were {seats[2]}")
        require(digest_of(first) is not None, first_out, "the digest is missing")
        require(str(work) not in "\n".join(first), first_out, "the report names the scratch folder")
        status, second_out = launch(native, game_dir, work, "two-second", headless(two))
        require(status == 0, second_out, f"the second two-seat match exited with {status}")
        require(report_lines(second_out) == first, second_out, "the two reports differ")
        print("brain lab check: two seats played 600 ticks twice alike")

        # The brain log a windowed match reads for its console leaves the
        # results as they are: the same match with the log written to a file.
        trace = work / "two-trace.txt"
        status, traced_out = launch(
            native, game_dir, work, "two-traced", headless(two) + ["--brain-trace", str(trace)]
        )
        require(status == 0, traced_out, f"the traced two-seat match exited with {status}")
        require(report_lines(traced_out) == first, traced_out, "the brain log changed the report")
        require(trace.is_file() and trace.stat().st_size > 0, traced_out, "the brain log is empty")
        print("brain lab check: the brain log leaves the report and the digest alike")

        # A brain that draws plays alike with its shapes logged and without.
        painter = work / "packages" / "painter"
        painter.mkdir(parents=True)
        (painter / "oabrain.yaml").write_text(
            STEADY_MANIFEST.replace("id: steady-commander", "id: painter"), encoding="utf-8"
        )
        (painter / "brain.lua").write_text(PAINTER_SCRIPT, encoding="utf-8")
        painted = work / "painted.yaml"
        painted.write_text(TWO_SEATS.replace("steady-commander", "painter"), encoding="utf-8")
        status, plain_out = launch(native, game_dir, work, "painted", headless(painted))
        drawn = report_lines(plain_out)
        require(status == 0, plain_out, f"the drawing match exited with {status}")
        require(totals(drawn).get(1, ("-", ""))[1] == "playing", plain_out,
                "the drawing brain did not play to the end")
        require(digest_of(drawn) is not None, plain_out, "the drawing match has no digest")
        drawn_trace = work / "painted-trace.txt"
        status, traced_out = launch(
            native, game_dir, work, "painted-traced",
            headless(painted) + ["--brain-trace", str(drawn_trace)],
        )
        require(status == 0, traced_out, f"the traced drawing match exited with {status}")
        require(report_lines(traced_out) == drawn, traced_out,
                "logging the shapes changed the report or the digest")
        log = drawn_trace.read_text(encoding="utf-8")
        for shape in (
            re.compile(r"^debug line #ff0000 -?\d+ -?\d+ -?\d+ -?\d+$", re.MULTILINE),
            re.compile(r"^debug circle seat -?\d+ -?\d+ 96$", re.MULTILINE),
            re.compile(r"^debug text seat -?\d+ -?\d+ tick \d+$", re.MULTILINE),
            re.compile(r"^debug mark #00ff00 \d+ \d+ lead$", re.MULTILINE),
            re.compile(r"^tick 20 seat 0 brain\n(?:(?!tick ).*\n)*debug dropped 48$", re.MULTILINE),
        ):
            require(shape.search(log) is not None, log[-4000:], f"the brain log has no {shape.pattern!r}")
        print("brain lab check: a drawing brain reports alike with its shapes logged")

        # A brain that pauses plays alike headless with its pauses logged and
        # without: nothing stops, and the log names each call's line.
        pauser = work / "packages" / "pauser"
        pauser.mkdir(parents=True)
        (pauser / "oabrain.yaml").write_text(
            STEADY_MANIFEST.replace("id: steady-commander", "id: pauser"), encoding="utf-8"
        )
        (pauser / "brain.lua").write_text(PAUSER_SCRIPT, encoding="utf-8")
        paused = work / "paused.yaml"
        paused.write_text(TWO_SEATS.replace("steady-commander", "pauser"), encoding="utf-8")
        status, plain_out = launch(native, game_dir, work, "paused", headless(paused))
        paused_lines = report_lines(plain_out)
        require(status == 0, plain_out, f"the pausing match exited with {status}")
        require("brain lab: end tick 600 winner none reason time" in paused_lines, plain_out,
                "the pausing match did not play to its end")
        require(totals(paused_lines).get(1, ("-", ""))[1] == "playing", plain_out,
                "the pausing brain did not play to the end")
        paused_trace = work / "paused-trace.txt"
        status, traced_out = launch(
            native, game_dir, work, "paused-traced",
            headless(paused) + ["--brain-trace", str(paused_trace)],
        )
        require(status == 0, traced_out, f"the traced pausing match exited with {status}")
        require(report_lines(traced_out) == paused_lines, traced_out,
                "logging the pauses changed the report or the digest")
        log = paused_trace.read_text(encoding="utf-8")
        for call in (
            re.compile(r"^tick 30 seat 0 brain\n(?:(?!tick ).*\n)*debug pause brain\.lua:4 first stop\n"
                       r"debug pause brain\.lua:5$", re.MULTILINE),
            re.compile(r"^tick 50 seat 0 brain\n(?:(?!tick ).*\n)*debug pause brain\.lua:8 second stop 50$",
                       re.MULTILINE),
        ):
            require(call.search(log) is not None, log[-4000:], f"the brain log has no {call.pattern!r}")
        require(log.count("debug pause ") == 3, log[-4000:], "the brain log has other pauses")
        print("brain lab check: a pausing brain reports alike with its pauses logged")

        # Ten seats on two teams.
        status, ten_out = launch(native, game_dir, work, "ten", headless(ten))
        tens = report_lines(ten_out)
        require(status == 0, ten_out, f"the ten-seat match exited with {status}")
        require(TEN_HEADING.match(tens[0]) is not None, ten_out, f"heading was {tens[0]!r}")
        for seat in range(1, 11):
            line = tens[seat]
            matched = BUILTIN.match(line)
            require(
                matched is not None and int(matched.group(1)) == seat
                and matched.group(3) == str((seat - 1) % 2)
                and matched.group(4) == str((seat - 1) % 2 + 1),
                ten_out,
                f"seat {seat} was {line!r}",
            )
        require(tens[11] == "brain lab: end tick 600 winner none reason time", ten_out,
                f"the end was {tens[11]!r}")
        require(totals(tens).keys() == set(range(1, 11)), ten_out, "a totals line is missing")
        require(digest_of(tens) is not None, ten_out, "the digest is missing")
        print("brain lab check: ten seats on two teams played 600 ticks")

        # Four seats, two teams, with a record file: one result line each.
        four = work / "four.yaml"
        four.write_text(
            "\n".join(
                [
                    "brain-lab: 1",
                    "map: Ashap Plateau",
                    "seats:",
                    "  - brain: builtin",
                    "    side: 0",
                    "    team: 1",
                    "  - brain: builtin",
                    "    side: 1",
                    "    team: 2",
                    "  - brain: builtin",
                    "    side: 0",
                    "    team: 1",
                    "  - brain: builtin",
                    "    side: 1",
                    "    team: 2",
                    "seed: 4242",
                    "",
                ]
            ),
            encoding="utf-8",
        )
        record = work / "four.rec"
        status, four_out = launch(
            native, game_dir, work, "four", headless(four) + ["--brain-record", str(record)]
        )
        require(status == 0, four_out, f"the four-seat match exited with {status}")
        four_lines = report_lines(four_out)
        require(
            "brain lab: end tick 600 winner none reason time" in four_lines,
            four_out,
            "the four-seat match did not draw on time",
        )
        results = []
        for line in record.read_text(encoding="utf-8").splitlines():
            item = json.loads(line)
            if item.get("kind") == "result":
                results.append(item)
        require(len(results) == 4, four_out, f"the record has {len(results)} result lines")
        for index, item in enumerate(results, start=1):
            require(item["seat"] == index, four_out, f"result seat was {item['seat']!r}")
            require(item["team"] == (index - 1) % 2, four_out, f"seat {index} team was {item['team']!r}")
            require(item["reason"] == "time", four_out, f"seat {index} reason was {item['reason']!r}")
            require(item["tick"] == 600, four_out, f"seat {index} tick was {item['tick']!r}")
            require(isinstance(item["winner"], bool) and isinstance(item["units"], int), four_out,
                    f"seat {index} winner or units is the wrong type")
            if item["units"] > 0:
                require(item["outcome"] == "draw" and item["winner"] is False, four_out,
                        f"a live seat {index} was {item['outcome']!r}")
            else:
                require(item["outcome"] == "lost" and item["winner"] is False, four_out,
                        f"an empty seat {index} was {item['outcome']!r}")
        teams = {}
        for item in results:
            teams.setdefault(item["team"], set()).add(item["outcome"])
        require(set(teams) == {0, 1}, four_out, f"teams were {sorted(teams)}")
        print("brain lab check: four seats on two teams recorded a result each")

        # A time limit ends the match on its tick.
        limited = work / "limited.yaml"
        limited.write_text(TWO_SEATS + "time-limit: 300\n", encoding="utf-8")
        status, limited_out = launch(native, game_dir, work, "limited", headless(limited))
        require(status == 0, limited_out, f"the time-limited match exited with {status}")
        require(
            "brain lab: end tick 300 winner none reason time" in report_lines(limited_out),
            limited_out,
            "the time limit did not end the match at tick 300",
        )

        def refused(name, setup_text, phrase):
            setup = work / f"{name}.yaml"
            setup.write_text(setup_text, encoding="utf-8")
            code, output = launch(native, game_dir, work, name, headless(setup))
            require(code == 1, output, f"{name} exited with {code}")
            require(phrase in output, output, f"{name} did not say {phrase!r}")

        refused(
            "missing-map",
            TWO_SEATS.replace("Ashap Plateau", "Not A Map"),
            "brain lab: cannot start: the map Not A Map is not installed",
        )
        refused(
            "missing-brain",
            TWO_SEATS.replace("./packages/steady-commander", "ridge-raider"),
            "brain lab: seat 1 ridge-raider was not seated:",
        )
        refused(
            "bad-key",
            TWO_SEATS + "weather: rain\n",
            "line 11, column 1: a setup has no key weather",
        )
        refused(
            "one-team",
            "brain-lab: 1\nmap: Ashap Plateau\nseats:\n  - {brain: builtin, team: 1}\n"
            "  - {brain: builtin, side: 1, team: 1}\n",
            "every seat is on one team",
        )
        print("brain lab check: a missing map, a missing brain and bad setups are refused")

        # In a window, --brain-lab starts the match once the main menu shows.
        status, window_out = launch(
            native, game_dir, work, "window", ["--brain-lab", str(ten), "--frames", "180"]
        )
        require(status == 0, window_out, f"the windowed run exited with {status}")
        require(
            "brain lab: started Ashap Plateau with 10 seats, seed 77" in window_out,
            window_out,
            "the windowed run did not start the match",
        )
        require("brain lab: cannot start" not in window_out, window_out, "the window refused it")
        print("brain lab check: a window started the ten-seat match from --brain-lab")

        # From the menus: Library › Brains › Open in Brain Lab, then START.
        status, menus_out = launch(native, game_dir, work, "menus", ["--check-brain-lab"])
        require(status == 0, menus_out, f"--check-brain-lab exited with {status}")
        require("brain lab check: passed" in menus_out, menus_out, "the menus check did not pass")
        for line in (
            "brain lab check: the keys open the map browser over the setup",
            "brain lab check: the browser chose Coremageddon, and pointing at seat 2 marks its "
            "start position",
            "brain lab check: the focus marks the focused seat's start position",
            "brain lab check: random start positions say so",
            "brain lab check: a seat past the players a map takes says so",
            "brain lab check: a pack map shows its preview and start positions",
            "brain lab check: the seat bar's rows show each seat's view",
            "brain lab check: the panels fit 640x480, 1280x720, 1920x1080, 2560x1440 and 3840x2160",
            "brain lab check: each panel collapsed and showed again, and the dock resized",
            "brain lab check: the inspector showed seat 1's commander as the match holds it",
            "brain lab check: the inspector's parts collapsed, it moved, resized and docked, "
            "and its orders read as words",
            "brain lab check: the console, the seat bar and the timeline kept the brain's streams",
            "brain lab check: the console's filters show and hide kinds and seats",
            "brain lab check: the battlefield drew the brain's lines, circles, text and marks",
            "brain lab check: the editor edited the keeper's Workbench copy and marked a "
            "mistake's line",
            "brain lab check: a click on the stop opened its source line in the editor",
            "brain lab check: a replay to tick 120 reached the digest the match had there",
            "brain lab check: a reload of a manifest that cannot be read or lacks the seat's "
            "level left the old code playing; a script that did not load stopped the seat",
            "brain lab check: E and R are Brain Lab's keys until a click gives the lines the keys",
            "brain lab check: the fold keys and the fold marks fold and unfold the keeper's blocks",
            "brain lab check: the replay kept the camera, the seat's view and the console's "
            "filters, and Reload brain stayed dark",
            "brain lab check: brain.debug.pause stopped the match at ticks 30 and 50 and opened "
            "the editor at each call",
            "brain lab check: pauses ignored or stopping, played and replayed, left the digest at "
            "ticks 60 and 120 as it was",
            "brain lab check: an error suspended the brain at tick 40 with the editor at line 14, "
            "its words beside it and the gutter marked",
            "brain lab check: Continue let the brain play on until it erred again at tick 70",
            "brain lab check: a replay ran past both suspends with their choices and reached the "
            "digest the match had",
            "brain lab check: a replay to the suspend's tick stopped there again, and Continue "
            "dropped the reload made there",
            "brain lab check: Let the engine play handed the seat to the engine at tick 40",
            "brain lab check: Stop on errors off handed the seat back at once, at the digest Let "
            "the engine play reached",
            "brain lab check: two seats erring in one tick were both listed, and each took its own "
            "choice",
        ):
            require(line in menus_out, menus_out, f"the menus check did not say {line!r}")
        require(
            re.search(
                r"^brain lab check: inspecting a unit left the match's digest at tick \d+ as it was$",
                menus_out,
                re.MULTILINE,
            )
            is not None,
            menus_out,
            "the menus check did not compare the inspected match's digest",
        )
        require(
            re.search(
                r"^brain lab check: drawing left the match's digest at tick \d+ as it was$",
                menus_out,
                re.MULTILINE,
            )
            is not None,
            menus_out,
            "the menus check did not compare the drawn match's digest",
        )
        require(
            re.search(
                r"^brain lab check: a reload at tick \d+ seated the edited code and start "
                r"received the count of \d+ save kept$",
                menus_out,
                re.MULTILINE,
            )
            is not None,
            menus_out,
            "the menus check did not reload the keeper",
        )
        require(
            re.search(
                r"^brain lab: reload seat 1 at tick \d+: lab-keeper 1\.0, save stored \d+ bytes$",
                menus_out,
                re.MULTILINE,
            )
            is not None,
            menus_out,
            "the reload was not reported",
        )
        require(
            re.search(
                r"^brain lab check: Reload and continue saved the mended line and the brain played "
                r"on with the count of \d+ it kept$",
                menus_out,
                re.MULTILINE,
            )
            is not None,
            menus_out,
            "the menus check did not reload a suspended brain",
        )
        require(
            re.search(
                r"^brain lab check: an endless loop suspended at line 3: ", menus_out, re.MULTILINE
            )
            is not None,
            menus_out,
            "the menus check did not suspend an endless loop",
        )
        for line in (
            "brain lab: suspend of seat 1 at tick 40: brain.lua:14: attempt to index a nil value "
            "(upvalue 'broken')",
            "brain lab: seat 1 continues at tick 40",
            "brain lab: seat 1 reloads and continues at tick 70",
            "brain lab: ran past a suspend of seat 1 at tick 40: continue",
            "brain lab: ran past a suspend of seat 1 at tick 70: reload",
            "brain lab: the engine plays seat 1 on from tick 40",
            "brain lab: suspend of seat 2 at tick 40: brain.lua:14: attempt to index a nil value "
            "(upvalue 'broken')",
        ):
            require(line in menus_out, menus_out, f"the suspends were not reported: {line!r}")
        for line in (
            "brain lab: pause of seat 1 at tick 30: brain.lua:4 first stop",
            "brain lab: pause of seat 1 at tick 30: brain.lua:5",
            "brain lab: pause of seat 1 at tick 50: brain.lua:8 second stop 50",
            "brain lab: ran past a pause of seat 1 at tick 30: brain.lua:4 first stop",
        ):
            require(line in menus_out, menus_out, f"the pauses were not reported: {line!r}")
        require(
            re.search(
                r"^brain lab check: a press on the timeline replayed to tick \d+$",
                menus_out,
                re.MULTILINE,
            )
            is not None,
            menus_out,
            "the menus check did not replay from the timeline",
        )
        print("brain lab check: the menus started and watched a match, with its panels")
    print("brain lab check: done")


if __name__ == "__main__":
    try:
        main()
    except (ScriptFailure, subprocess.TimeoutExpired) as failure:
        print(f"brain lab check: {failure}")
        raise SystemExit(1)
