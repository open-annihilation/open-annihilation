#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A headless match's minimap movie shows the match and leaves it unchanged.

1. A brain match on Ashap Plateau, seed 4242: seat 1 is a brain that walks
   its commander toward the middle of the map every 150 ticks, then, at tick
   900, sets it to self-destruct; seat 2 is the built-in player. Played
   without and with --minimap-movie and --minimap-track (and --record-game),
   it prints the same report, digest and --trace-digest stream.
2. The movie is an animated PNG that apng_reader plays (and Pillow and
   ffprobe, where they are installed): its size and frame count are the ones
   the track and the movie's line give, a frame is taken every 15 ticks,
   seat 1's commander is drawn in its colour where the track places it as it
   walks, and its death flashes white where it died.
3. The recording of that match, played with --play-demo, gives the same
   digest with and without a movie, and the movie has frames.
4. A game saved at tick 300 and loaded gives the same digest after 300 ticks
   with and without a movie.
5. Refusals exit 1: a movie without --headless-check, a movie in a missing
   folder, and a movie of a run that plays no match.
"""

import argparse
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile

import apng_reader
import check_apng_decoders
import native_offline

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through; empty runs the executable directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))

MAP = "Ashap Plateau"
SEED = "4242"
TICKS = "1800"
TICKS_PER_FRAME = 15
SCALE = 2
STRIP_CELLS = 9
RUN_TIMEOUT_SECONDS = 300

DIGEST = re.compile(r"^brain match: digest ([0-9a-f]{16})$")
END = re.compile(r"^brain match: end tick (\d+) winner seat 2 reason last-standing$")
MOVIE_LINE = re.compile(
    r"^minimap movie: frames (\d+) stored (\d+) size (\d+)x(\d+) bytes (\d+) ticks (\d+) to (\d+)$",
    re.MULTILINE,
)
DEMO_TICK = re.compile(r"^demo tick (\d+): digest ([0-9a-f]{16}),", re.MULTILINE)
SAVELOAD = re.compile(r"^saveload: tick (\d+) units (\d+) digest ([0-9a-f]{16})$", re.MULTILINE)

MANIFEST = """oabrain: 1
id: walker
name: "Walker"
version: "1.0"
author:
  name: "Ridge Testers"
description: "Walks its commander, then sets it to self-destruct."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: walk
    name: "Walk"
    difficulty: easy
"""

SCRIPT = """local home_x
local home_z
local hooks = {}
function hooks.onTick(tick)
  if tick == 0 or tick % 150 ~= 0 then
    return
  end
  pcall(function()
    local unit = me:units()[1]
    if unit == nil then
      return
    end
    if home_x == nil then
      home_x = unit.x
      home_z = unit.z
    end
    if tick < 900 then
      local toward_x = home_x < 2048 and 1 or -1
      local toward_z = home_z < 2048 and 1 or -1
      local step = tick / 150
      unit:move({x = home_x + toward_x * step * 120, z = home_z + toward_z * step * 120})
    elseif tick == 900 then
      unit:self_destruct()
    end
  end)
end
return hooks
"""


class ScriptFailure(Exception):
    """A play that did not do what the check asked."""


def require(condition, output, message):
    """Stops the check when a play did not do what it should."""
    if condition:
        return
    print(output, end="" if output.endswith("\n") or output == "" else "\n")
    raise ScriptFailure(message)


def play(native, game_dir, work, name, arguments, headless=True):
    """One run with fresh preferences and its own user folder. Returns status and output."""
    preferences = work / f"{name}.conf"
    preferences.write_text(native_offline.preferences_text(), encoding="utf-8")
    user = work / f"user-{name}"
    user.mkdir(exist_ok=True)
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
        str(user),
        *(["--headless-check"] if headless else []),
        *arguments,
    ]
    environment = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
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


def report_lines(output):
    """The lines the brain match printed."""
    return [line for line in output.splitlines() if line.startswith("brain match: ")]


def match_arguments(package, extra):
    """The brain match, plus the files this play writes."""
    return [
        "--brain-match",
        f"{package},builtin",
        "--brain-map",
        MAP,
        "--seed",
        SEED,
        "--match-ticks",
        TICKS,
        *extra,
    ]


def read_track(path):
    """The track's header, frames and deaths."""
    lines = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
    if not lines or lines[0].get("kind") != "header" or lines[-1].get("kind") != "end":
        raise ScriptFailure("the track does not open with its header and close with its end")
    frames = [line for line in lines if line["kind"] == "frame"]
    deaths = [line for line in lines if line["kind"] == "death"]
    return lines[0], frames, deaths, lines[-1]


def stored_frame_of(movie, taken):
    """The stored frame that shows a taken frame: frames equal to the one
    before were merged into it, each taken frame one delay unit."""
    start = 0
    for index, frame in enumerate(movie.frames):
        if index == len(movie.frames) - 1 or taken < start + frame.delay_num:
            return index
        start += frame.delay_num
    return len(movie.frames) - 1


def movie_place(header, x, y):
    """Where the movie draws a track's place."""
    width = header["movie-width"]
    picture_height = header["movie-height"] - STRIP_CELLS * header["scale"]
    return x * width // header["map-width"], y * picture_height // header["map-height"]


def nearest_index(movie, colour):
    """The palette entry nearest a colour, the first of equals."""
    best = None
    for index, (r, g, b) in enumerate(movie.palette):
        distance = (r - colour[0]) ** 2 + (g - colour[1]) ** 2 + (b - colour[2]) ** 2
        if best is None or distance < best[0]:
            best = (distance, index)
    return best[1]


def count_near(movie, frame, x, y, half, index):
    """Pixels of a frame within a square around a point that hold an entry."""
    count = 0
    for row in range(max(0, y - half), min(movie.height, y + half + 1)):
        for column in range(max(0, x - half), min(movie.width, x + half + 1)):
            if movie.index(frame, column, row) == index:
                count += 1
    return count


def check_movie(path, track_path, movie_line, output):
    """The movie and the track agree, and the movie shows the walk and the death."""
    header, frames, deaths, end = read_track(track_path)
    movie = apng_reader.read_apng(path.read_bytes())
    taken, stored, width, height, size, first, last = (int(value) for value in movie_line.groups())
    require(size == path.stat().st_size, output, f"the movie's line says {size} bytes")
    require((width, height) == (movie.width, movie.height), output, "the movie's line names another size")
    require(
        (header["movie-width"], header["movie-height"]) == (movie.width, movie.height),
        output,
        f"the track says {header['movie-width']}x{header['movie-height']}, the movie is {movie.width}x{movie.height}",
    )
    require(header["scale"] == SCALE and header["speed"] == 5 and header["frames-per-second"] == 10, output,
            f"the track's header is {header!r}")
    require(header["map"] == MAP, output, f"the track names the map {header['map']!r}")
    require(stored == movie.frame_count == len(movie.frames), output,
            f"the movie stores {movie.frame_count} frames; its line says {stored}")
    require(taken == len(frames) == end["frames"], output,
            f"{taken} frames taken, {len(frames)} frame lines, the end says {end['frames']}")
    require(first == frames[0]["tick"] == 0 and last == frames[-1]["tick"] == end["tick"], output,
            "the first or last tick differs")
    for index, frame in enumerate(frames):
        require(frame["frame"] == index, output, f"frame line {index} is numbered {frame['frame']}")
        if frame["tick"] < last:
            require(frame["tick"] == index * TICKS_PER_FRAME, output,
                    f"frame {index} is at tick {frame['tick']}, not {index * TICKS_PER_FRAME}")
    require(all(frame.delay_den == 10 for frame in movie.frames), output, "a frame's delay unit is not a tenth")
    require(movie.frames[-1].delay_num == 30, output, "the last frame is not held for three seconds")
    require(movie.plays == 0, output, "the movie does not loop")

    seats = {seat["seat"]: seat for seat in header["seats"]}
    require(set(seats) == {1, 2}, output, f"the track lists the seats {sorted(seats)}")
    colour = seats[1]["colour"]
    seat_rgb = tuple(int(colour[at : at + 2], 16) for at in (1, 3, 5))
    seat_index = nearest_index(movie, seat_rgb)
    require(movie.palette[seat_index] == seat_rgb, output, f"seat 1's colour {colour} is not in the palette")

    # The walk: seat 1's commander is drawn where the track places it.
    places = []
    for frame in frames:
        for unit in frame["units"]:
            if unit[1] == 1 and unit[4] == "c":
                places.append((frame["frame"], unit[2], unit[3]))
    require(len(places) > 10, output, "the track does not follow seat 1's commander")
    moved = {(x, y) for _, x, y in places}
    require(len(moved) > 3, output, f"seat 1's commander stood still: {sorted(moved)}")
    drawn = 0
    for taken_frame, x, y in places:
        column, row = movie_place(header, x, y)
        if movie.index(stored_frame_of(movie, taken_frame), column, row) == seat_index:
            drawn += 1
    require(drawn >= len(places) - 2, output, f"the commander's dot is where the track says in {drawn} of {len(places)} frames")
    first_place = movie_place(header, places[0][1], places[0][2])
    last_place = movie_place(header, places[-1][1], places[-1][2])
    require(first_place != last_place, output, "the commander's dot did not move in the movie")

    # The death: a white flash where the commander died.
    died = [death for death in deaths if death["seat"] == 1 and death["mark"] == "c"]
    require(len(died) == 1, output, f"the track has {len(died)} deaths of seat 1's commander")
    death = died[0]
    require(death["type"] == "ARMCOM", output, f"the commander's type is {death['type']!r}")
    column, row = movie_place(header, death["x"], death["y"])
    white = nearest_index(movie, (255, 255, 255))
    flash = stored_frame_of(movie, death["frame"])
    before = stored_frame_of(movie, death["frame"] - 1)
    lit = count_near(movie, flash, column, row, 3, white)
    unlit = count_near(movie, before, column, row, 3, white)
    require(lit >= 40 and lit > unlit, output, f"the death's flash lit {lit} pixels, the frame before {unlit}")
    return movie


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
    with tempfile.TemporaryDirectory(prefix="minimap-movie-", dir=arguments.scratch_root) as scratch:
        work = Path(scratch)
        package = work / "packages" / "walker"
        package.mkdir(parents=True)
        (package / "oabrain.yaml").write_text(MANIFEST, encoding="utf-8")
        (package / "brain.lua").write_text(SCRIPT, encoding="utf-8")

        # 1. The match, without and with the movie.
        plain_trace = work / "plain.trace"
        status, plain_out = play(native, game_dir, work, "plain",
                                 match_arguments(package, ["--trace-digest", str(plain_trace)]))
        require(status == 0, plain_out, f"the match without a movie exited {status}")
        plain_lines = report_lines(plain_out)
        require(any(DIGEST.match(line) for line in plain_lines), plain_out, "the match printed no digest")
        require(any(END.match(line) for line in plain_lines), plain_out,
                "the match did not end with seat 1's commander gone")

        movie_path = work / "movie.png"
        track_path = work / "movie.jsonl"
        movie_trace = work / "movie.trace"
        recording = work / "movie.oademo"
        status, movie_out = play(native, game_dir, work, "movie", match_arguments(package, [
            "--trace-digest", str(movie_trace),
            "--minimap-movie", str(movie_path),
            "--minimap-track", str(track_path),
            "--record-game", str(recording),
        ]))
        require(status == 0, movie_out, f"the match with a movie exited {status}")
        require(report_lines(movie_out) == plain_lines, movie_out, "the report changed with a movie")
        require(movie_trace.read_bytes() == plain_trace.read_bytes(), movie_out, "the trace stream changed with a movie")
        movie_line = MOVIE_LINE.search(movie_out)
        require(movie_line is not None, movie_out, "the run printed no movie line")

        # 2. The movie.
        check_movie(movie_path, track_path, movie_line, movie_out)
        decoders = check_apng_decoders.check_movie(movie_path)

        # 3. The recording, played with and without a movie.
        require(recording.is_file(), movie_out, "the match was not recorded")
        demo_ticks = ["--play-demo", str(recording), "--match-ticks", TICKS]
        status, demo_plain = play(native, game_dir, work, "demo-plain", demo_ticks)
        require(status == 0, demo_plain, f"the replay without a movie exited {status}")
        demo_movie_path = work / "demo.png"
        status, demo_movie = play(native, game_dir, work, "demo-movie",
                                  [*demo_ticks, "--minimap-movie", str(demo_movie_path)])
        require(status == 0, demo_movie, f"the replay with a movie exited {status}")
        plain_tick = DEMO_TICK.search(demo_plain)
        movie_tick = DEMO_TICK.search(demo_movie)
        require(plain_tick is not None and movie_tick is not None, demo_movie, "a replay printed no digest")
        require(plain_tick.groups() == movie_tick.groups(), demo_movie, "the replay's digest changed with a movie")
        demo_line = MOVIE_LINE.search(demo_movie)
        require(demo_line is not None and int(demo_line.group(1)) > 10, demo_movie, "the replay's movie is short")
        require(apng_reader.read_apng(demo_movie_path.read_bytes()).frame_count == int(demo_line.group(2)),
                demo_movie, "the replay's movie holds another frame count")

        # 4. A saved game loaded, with and without a movie.
        save = work / "game.sav"
        status, saved = play(native, game_dir, work, "save", [
            "--give-orders", "--seed", SEED, "--save-after", "300", "--match-ticks", "300",
            "--save-file", str(save),
        ])
        require(status == 0 and save.is_file(), saved, f"the game to save exited {status}")
        loads = {}
        for label, extra in (("load-plain", []), ("load-movie", ["--minimap-movie", str(work / "load.png")])):
            status, loaded = play(native, game_dir, work, label,
                                  ["--load", str(save), "--match-ticks", "300", *extra])
            found = SAVELOAD.search(loaded)
            require(status == 0 and found is not None, loaded, f"the loaded game ({label}) exited {status}")
            loads[label] = (found.groups(), loaded)
        require(loads["load-plain"][0] == loads["load-movie"][0], loads["load-movie"][1],
                "the loaded game's digest changed with a movie")
        require(MOVIE_LINE.search(loads["load-movie"][1]) is not None, loads["load-movie"][1],
                "the loaded game's run printed no movie line")

        # 5. Refusals.
        status, refused = play(native, game_dir, work, "needs-headless",
                               ["--minimap-movie", str(work / "unused.png")], headless=False)
        require(status == 1 and "--minimap-movie needs --headless-check" in refused, refused,
                f"a movie without --headless-check exited {status}")
        missing = work / "missing" / "movie.png"
        status, refused = play(native, game_dir, work, "missing-folder",
                               match_arguments(package, ["--minimap-movie", str(missing)]))
        require(status == 1 and not missing.exists(), refused, f"a movie in a missing folder exited {status}")
        status, refused = play(native, game_dir, work, "no-match", ["--minimap-movie", str(work / "menu.png")])
        require(status == 1 and "minimap movie: no match was played" in refused, refused,
                f"a movie of a run with no match exited {status}")

    print(
        "minimap movie check: the match, its replay and a loaded game are unchanged, and the movie "
        f"shows the walk and the death ({', '.join(decoders)})"
    )


if __name__ == "__main__":
    try:
        main()
    except (ScriptFailure, apng_reader.ApngError, check_apng_decoders.CheckFailure) as failure:
        print(f"minimap movie check: {failure}")
        raise SystemExit(1) from None
