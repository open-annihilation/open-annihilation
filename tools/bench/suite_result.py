#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Read a Benchmark Suite result file (schema 1) and print its scenes as tables.

    tools/bench/suite_result.py RESULT.json
    tools/bench/suite_result.py BEFORE.json AFTER.json
    tools/bench/suite_result.py --check RESULT.json
    tools/bench/suite_result.py --metrics fps,frame_p99_ms --runs RESULT.json

`open-annihilation --benchmark-suite quick|full|SCENE,... --benchmark-out FILE`
writes the file (docs/command-line.md#--benchmark-suite). One file prints the machine, the
engine and a Markdown table of each scene's medians, with the spread of its
runs; with --runs, each run's numbers too. Two files print each scene both
have side by side, and the change from the first to the second: for a rate
(fps, low1_fps, ticks_per_second) higher is better, for a time lower is
better. --check only checks that every file is a well-formed result of
schema 1 and prints nothing else; any other run checks the same first.
The exit status is 0, or 2 for a file that is not such a result.
"""
import argparse
import json
import math
import sys

SCHEMA = 1
KIND = "open-annihilation-benchmark-suite"
# The metrics a table shows unless --metrics names others, by kind of scene.
DRAWN = ("fps", "low1_fps", "frame_p50_ms", "frame_p99_ms", "work_p50_ms", "draw_p50_ms",
         "tick_ms")
TICKS = ("tick_p50_ms", "tick_p99_ms", "over_budget_ticks", "ticks_per_second")
# Metrics where a larger number is better.
RATES = {"fps", "low1_fps", "ticks_per_second"}


class Refused(Exception):
    """A file that is not a result of schema 1."""


def need(container, name, kind, where):
    """Returns a member of a kind, or refuses the file."""
    if not isinstance(container, dict) or name not in container:
        raise Refused(f"{where}{name} is missing")
    value = container[name]
    kinds = {"text": str, "number": (int, float), "bool": bool, "object": dict, "list": list}
    if kind == "number" and isinstance(value, bool) or not isinstance(value, kinds[kind]):
        raise Refused(f"{where}{name} is not {kind}")
    return value


def check(result):
    """Refuses a result that is not of schema 1, member by member."""
    if not isinstance(result, dict):
        raise Refused("the file is not a JSON object")
    if result.get("schema") != SCHEMA:
        raise Refused(f"the file is not of schema {SCHEMA}")
    if result.get("kind") != KIND:
        raise Refused("the file is not a Benchmark Suite result")
    for name, kind in (("suite", "text"), ("check", "bool"), ("runs", "number"),
                       ("started", "text"), ("finished", "text"), ("engine", "object"),
                       ("machine", "object"), ("graphics", "object"), ("settings", "object"),
                       ("scenes", "list")):
        need(result, name, kind, "")
    for name in ("version", "build", "version_line"):
        need(result["engine"], name, "text", "engine.")
    for name, kind in (("platform", "text"), ("os", "text"), ("architecture", "text"),
                       ("model", "text"), ("cpu", "text"), ("logical_cores", "number"),
                       ("physical_cores", "number"), ("performance_cores", "number"),
                       ("efficiency_cores", "number"), ("memory_bytes", "number")):
        need(result["machine"], name, kind, "machine.")
    for index, scene in enumerate(result["scenes"]):
        where = f"scenes[{index}]."
        for name, kind in (("name", "text"), ("kind", "text"), ("units", "number"),
                           ("rules", "text"), ("measured", "bool"), ("reason", "text"),
                           ("pinned", "object"), ("median", "object"), ("spread", "object"),
                           ("runs", "list")):
            need(scene, name, kind, where)
        if scene["measured"] == bool(scene["reason"]):
            raise Refused(f"{where}reason must be given when, and only when, it was not measured")
        for metric, value in scene["median"].items():
            spread = scene["spread"].get(metric)
            if not isinstance(value, (int, float)) or not isinstance(spread, list) or \
                    len(spread) != 2 or not spread[0] <= value <= spread[1]:
                raise Refused(f"{where}median {metric} lies outside its spread")
        for number, run in enumerate(scene["runs"]):
            at = f"{where}runs[{number}]."
            for name, kind in (("measured", "bool"), ("reason", "text"), ("seconds", "number"),
                               ("preflight", "object"), ("metrics", "object"),
                               ("segments", "list"), ("device", "object")):
                need(run, name, kind, at)
            for name, kind in (("checked", "bool"), ("quiet", "bool"),
                               ("waited_seconds", "number"), ("busy", "list"),
                               ("power", "text"), ("thermal", "text")):
                need(run["preflight"], name, kind, at + "preflight.")
            for segment in run["segments"]:
                for name, kind in (("from_tick", "number"), ("to_tick", "number"),
                                   ("metrics", "object")):
                    need(segment, name, kind, at + "segments.")


def read(path):
    with open(path, encoding="utf-8") as file:
        try:
            result = json.load(file)
        except json.JSONDecodeError as error:
            raise Refused(f"the file is not JSON: {error}") from error
    check(result)
    return result


def shown(value):
    if value is None:
        return "-"
    if isinstance(value, float) and not value.is_integer():
        return f"{value:.2f}"
    return f"{value:,.0f}" if abs(value) >= 1000 else f"{value:g}"


def metrics_of(scene, names):
    """Returns the metrics shown for a scene: those named, or its kind's."""
    if names:
        return names
    return TICKS if scene["kind"] == "ticks" else DRAWN


def describe(result, label=""):
    machine, engine = result["machine"], result["engine"]
    cores = f"{machine['logical_cores']} threads"
    if machine["performance_cores"]:
        cores += f", {machine['performance_cores']}P+{machine['efficiency_cores']}E cores"
    graphics = result["graphics"]
    print(f"{label}{engine['version_line'] or engine['version']} on {machine['cpu']} "
          f"({machine['model'] or machine['platform']}, {cores}, "
          f"{machine['memory_bytes'] / 2 ** 30:.0f} GiB), {machine['os']}")
    if graphics:
        print(f"{' ' * len(label)}graphics: {graphics.get('adapter', '-')} "
              f"({graphics.get('driver', '-')}), {graphics.get('output', '-')} at "
              f"{graphics.get('refresh', '-')} Hz; suite {result['suite']}, "
              f"{result['runs']} run(s) a scene{', a check' if result['check'] else ''}; "
              f"{result['started']} to {result['finished'] or '(unfinished)'}")


def table(result, names, runs):
    """Prints a table of the drawn scenes and one of the ticks scenes, each
    metric's median with its runs' spread in brackets."""
    for ticks in (False, True):
        scenes = [scene for scene in result["scenes"] if (scene["kind"] == "ticks") == ticks]
        if not scenes:
            continue
        chosen = names or (TICKS if ticks else DRAWN)
        print()
        print("| scene | measured | " + " | ".join(chosen) + " |")
        print("|---|---|" + "---|" * len(chosen))
        for scene in scenes:
            if scene["measured"]:
                cells = []
                for metric in chosen:
                    median = scene["median"].get(metric)
                    least, most = scene["spread"].get(metric, (None, None))
                    cell = shown(median)
                    if median is not None and least != most:
                        cell += f" ({shown(least)}–{shown(most)})"
                    cells.append(cell)
                print(f"| {scene['name']} | yes | " + " | ".join(cells) + " |")
            else:
                print(f"| {scene['name']} | no: {scene['reason']} |" + " |" * len(chosen))
            if not runs:
                continue
            for number, run in enumerate(scene["runs"], 1):
                quiet = run["preflight"]
                state = "yes" if run["measured"] else "no: " + run["reason"]
                if quiet["checked"]:
                    state += "; " + ("quiet" if quiet["quiet"] else "busy") + \
                        f", power {quiet['power']}, thermal {quiet['thermal']}"
                print(f"| run {number} | {state} | " +
                      " | ".join(shown(run["metrics"].get(metric)) for metric in chosen) + " |")
                for segment in run["segments"]:
                    print(f"| ticks {segment['from_tick']}–{segment['to_tick']} | | " +
                          " | ".join(shown(segment["metrics"].get(metric)) for metric in chosen)
                          + " |")


def compare(before, after, names):
    print()
    print("| scene | metric | before | after | change |")
    print("|---|---|---|---|---|")
    later = {scene["name"]: scene for scene in after["scenes"]}
    for scene in before["scenes"]:
        other = later.get(scene["name"])
        if other is None:
            continue
        if not scene["measured"] or not other["measured"]:
            print(f"| {scene['name']} | | "
                  f"{'-' if scene['measured'] else 'not measured'} | "
                  f"{'-' if other['measured'] else 'not measured'} | |")
            continue
        for metric in metrics_of(scene, names):
            first, second = scene["median"].get(metric), other["median"].get(metric)
            if first is None or second is None:
                continue
            if first == 0:
                change = "-"
            else:
                percent = (second - first) / first * 100
                better = percent > 0 if metric in RATES else percent < 0
                change = f"{percent:+.1f}%" + ("" if math.isclose(percent, 0, abs_tol=0.05)
                                               else (" better" if better else " worse"))
            print(f"| {scene['name']} | {metric} | {shown(first)} | {shown(second)} | {change} |")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("results", nargs="+", help="one result file, or two to compare")
    parser.add_argument("--check", action="store_true", help="only check the files")
    parser.add_argument("--metrics", help="the metrics to show, separated by commas")
    parser.add_argument("--runs", action="store_true", help="show each run and segment too")
    arguments = parser.parse_args()
    if len(arguments.results) > 2:
        parser.error("give one result, or two to compare")
    results = []
    for path in arguments.results:
        try:
            results.append(read(path))
        except (OSError, Refused) as error:
            print(f"suite_result: {path}: {error}", file=sys.stderr)
            return 2
    if arguments.check:
        return 0
    names = tuple(arguments.metrics.split(",")) if arguments.metrics else ()
    if len(results) == 1:
        describe(results[0])
        table(results[0], names, arguments.runs)
    else:
        describe(results[0], "before: ")
        describe(results[1], "after:  ")
        compare(results[0], results[1], names)
    return 0


if __name__ == "__main__":
    sys.exit(main())
