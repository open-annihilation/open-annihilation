#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that --benchmark-suite plays its scenes and writes a valid result file.

The Quick suite is played with --benchmark-check, its runs short and a
tenth of their units, on the dummy video and sound drivers: the overview
and the fly-over at 2,000 and 5,000 units, Revision 1. Each run is a child
process of the game playing --bench in its own folder. The result file must
be result schema 1 (tools/bench/suite_result.py --check reads it), name the
engine and the machine, and hold the four scenes in order, each with one
run whose bench finished: its frame rate, its frame times and, for a
fly-over, the tour's seven segments. The dummy driver draws on the
processor, so each run must be either measured or not measured because the
Full tier's card path did not draw its frames; never anything else. With
--benchmark-shots each drawn run leaves the frame it presented once its
span ended, a PNG of the window's size, as SCENE-1.png. A second suite plays a ticks scene with Enhanced Mode Off, through the suite's
unit-limit profile and the battle report, and the frame bench's turning
view, built into the game. A suite without --benchmark-out, or naming a
scene it does not know, is refused before it plays anything.
"""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile
import native_offline

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through (tools/build_windows.sh --run-tests
# sets it); empty runs the executable directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))
HERE = Path(__file__).resolve().parent
QUICK = ["overview-2000-r1", "overview-5000-r1", "flyover-2000-r1", "flyover-5000-r1"]
FALLBACK = "the Full tier's card path did not draw"


def suite(native, game_dir, workdir, name, scenes, *more):
    out = workdir / f"{name}.json"
    result = subprocess.run(
        [*RUNNER, str(native), "--game-dir", str(game_dir), "--benchmark-suite", scenes,
         "--benchmark-out", str(out), *more],
        cwd=workdir, env=dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
        timeout=1500, check=False, capture_output=True, text=True, errors="replace")
    return out, result


def fail(result, message):
    print(result.stdout[-6000:] + result.stderr[-6000:], end="")
    raise SystemExit(message)


def read(out, result):
    if result.returncode != 0 or not out.exists():
        fail(result, f"the suite exited with {result.returncode} and wrote "
             f"{'a' if out.exists() else 'no'} result")
    checked = subprocess.run([sys.executable, str(HERE / "bench" / "suite_result.py"), "--check",
                              str(out)], check=False, capture_output=True, text=True)
    if checked.returncode != 0:
        fail(result, f"suite_result.py refused the result: {checked.stderr.strip()}")
    table = subprocess.run([sys.executable, str(HERE / "bench" / "suite_result.py"), "--runs",
                            str(out)], check=False, capture_output=True, text=True)
    if table.returncode != 0 or "| scene | measured |" not in table.stdout:
        fail(result, "suite_result.py did not print the result's table")
    matrix = subprocess.run([sys.executable, str(HERE / "bench" / "suite_result.py"), "--matrix",
                             "--labels", "check", str(out)], check=False, capture_output=True,
                            text=True)
    if matrix.returncode != 0 or "| check |" not in matrix.stdout:
        fail(result, "suite_result.py did not print the result's matrix")
    return json.loads(out.read_text(encoding="utf-8"))


def check_run(result, scene, run, drawn):
    """A run finished its bench or battle report: measured, or not only
    because the dummy driver drew on the processor."""
    if not run["measured"] and not (drawn and FALLBACK in run["reason"]):
        fail(result, f"{scene['name']} was not measured: {run['reason']}")
    if run["preflight"]["checked"]:
        fail(result, "a check's run looked for a quiet machine")
    metrics = run["metrics"]
    if drawn:
        if not metrics.get("fps", 0) > 0 or not metrics.get("frames", 0) >= 1 or \
                not 0 < metrics.get("frame_p50_ms", 0) <= metrics.get("frame_p99_ms", 0):
            fail(result, f"{scene['name']} measured {metrics}")
        if not run["device"].get("output"):
            fail(result, f"{scene['name']} did not say what drew it")
    elif not 0 < metrics.get("tick_p50_ms", 0) <= metrics.get("tick_p99_ms", 0) or \
            metrics.get("ticks") != 30:
        fail(result, f"{scene['name']} measured {metrics}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--scratch-root", type=Path)
    arguments = parser.parse_args()
    arguments.native = arguments.native.absolute()
    arguments.game_dir = arguments.game_dir.absolute()
    if arguments.scratch_root:
        arguments.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=arguments.scratch_root) as scratch:
        workdir = Path(scratch)
        shots = workdir / "shots"
        out, played = suite(arguments.native, arguments.game_dir, workdir, "quick", "quick",
                            "--benchmark-check", "--benchmark-shots", str(shots))
        result = read(out, played)
        if result["suite"] != "quick" or not result["check"] or result["runs"] != 1 or \
                not result["finished"] or not result["engine"]["version_line"] or \
                not result["machine"]["cpu"] or result["machine"]["logical_cores"] < 1:
            fail(played, "the result does not name the suite, the engine or the machine")
        if [scene["name"] for scene in result["scenes"]] != QUICK:
            fail(played, f"the result holds {[scene['name'] for scene in result['scenes']]}")
        for scene in result["scenes"]:
            if len(scene["runs"]) != 1:
                fail(played, f"{scene['name']} played {len(scene['runs'])} runs")
            if scene["pinned"].get("Total Annihilation|SkirmishMap") != \
                    "Core Prime Industrial Area" or \
                    scene["pinned"].get("open-annihilation.vertical-sync") != "0":
                fail(played, f"{scene['name']} did not pin its map and vertical sync")
            run = scene["runs"][0]
            check_run(played, scene, run, True)
            shot = shots / f"{scene['name']}-1.png"
            if not shot.is_file() or shot.read_bytes()[:8] != b"\x89PNG\r\n\x1a\n":
                fail(played, f"{scene['name']} left no screenshot at {shot}")
            if scene["name"].startswith("flyover") and \
                    [(part["from_tick"], part["to_tick"]) for part in run["segments"]] != \
                    [(0, 15), (15, 20), (20, 27), (27, 35), (35, 45), (45, 55), (55, 60)]:
                fail(played, f"{scene['name']} toured {run['segments']}")
        out, played = suite(arguments.native, arguments.game_dir, workdir, "mixed",
                            "ticks-2000-off,classic-turning", "--benchmark-check")
        result = read(out, played)
        names = [scene["name"] for scene in result["scenes"]]
        if names != ["ticks-2000-off", "classic-turning"]:
            fail(played, f"the result holds {names}")
        check_run(played, result["scenes"][0], result["scenes"][0]["runs"][0], False)
        check_run(played, result["scenes"][1], result["scenes"][1]["runs"][0], True)
        if result["scenes"][1]["pinned"].get("Total Annihilation|SkirmishMap") != \
                "Lava Highground":
            fail(played, "the classic view did not play the frame bench's preferences")
        for line, expected in ((["--benchmark-suite", "quick"], "--benchmark-suite needs "
                                 "--benchmark-out FILE"),
                               (["--benchmark-suite", "overview-3000-r1", "--benchmark-out",
                                 str(workdir / "none.json")], "not overview-3000-r1")):
            refused = subprocess.run([*RUNNER, str(arguments.native), *line], cwd=workdir,
                                     timeout=120, check=False, capture_output=True, text=True,
                                     errors="replace")
            if refused.returncode == 0 or expected not in refused.stdout + refused.stderr or \
                    (workdir / "none.json").exists():
                fail(refused, f"{' '.join(line)} was not refused")
    print(f"benchmark suite check: Quick wrote result schema 1 with its {len(QUICK)} scenes, "
          f"and a ticks scene and the classic view played")


if __name__ == "__main__":
    main()
