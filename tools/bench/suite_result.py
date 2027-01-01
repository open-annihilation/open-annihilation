#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Read a Benchmark Suite result file (schema 1) and print its scenes as tables.

    tools/bench/suite_result.py RESULT.json
    tools/bench/suite_result.py BEFORE.json AFTER.json
    tools/bench/suite_result.py --check RESULT.json
    tools/bench/suite_result.py --metrics fps,frame_p99_ms --runs RESULT.json
    tools/bench/suite_result.py --matrix [--labels A,B,...] RESULT.json RESULT.json ...

`open-annihilation --benchmark-suite quick|battle|full|SCENE,... --benchmark-out FILE`
writes the file (docs/command-line.md#--benchmark-suite). One file prints the machine, the
engine and a Markdown table of each scene's medians, with the spread of its
runs; with --runs, each run's numbers too. Two files print each scene both
have side by side, and the change from the first to the second: for a rate
(fps, low1_fps, ticks_per_second) higher is better, for a time lower is
better. It says so when the two were not played alike: one offscreen, at
another window size, on another machine, or while the machine was busy. A file with battle scenes prints them a second time with
each camera's renderers side by side. --check only checks that every file is a well-formed result of
schema 1 and prints nothing else; any other run checks the same first.
--matrix takes any number of files, one a machine, and prints one table: a
row for each machine with its processor, cores, memory, graphics card and
the video memory the game may use (the turned view's card; "unified" where
it shares the computer's memory), then each drawn scene's slowest whole
second, mean and fastest whole second in frames a second (fps_min, fps,
fps_max). --labels names the rows, in the files' order; else each row is
named by its machine's model. Files played at different window sizes are
named under the table, since their frame rates do not compare.
The exit status is 0, or 2 for a file that is not such a result.
"""
import argparse
import json
import math
import sys

SCHEMA = 1
KIND = "open-annihilation-benchmark-suite"
# The metrics a table shows unless --metrics names others, by kind of scene.
DRAWN = ("fps_min", "fps", "fps_max", "low1_fps", "frame_p50_ms", "frame_p99_ms", "work_p50_ms",
         "draw_p50_ms", "tick_ms")
# The metrics that set a battle's renderers side by side, unless --metrics names others.
RENDERERS = ("fps", "low1_fps", "frame_p50_ms", "frame_p99_ms", "work_p50_ms", "sim_mean_ms",
             "draw_p50_ms", "present_p50_ms", "upload_mb", "readback_mb", "battle_shots",
             "battle_damage", "battle_deaths")
TICKS = ("tick_p50_ms", "tick_p99_ms", "over_budget_ticks", "ticks_per_second")
# Metrics where a larger number is better.
RATES = {"fps", "fps_min", "fps_max", "low1_fps", "ticks_per_second"}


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
              f"{graphics.get('refresh', '-')} Hz; {result.get('game', 'totala')} suite {result['suite']}, "
              f"{result['runs']} run(s) a scene{', a check' if result['check'] else ''}"
              f"{', offscreen' if result.get('offscreen') else ''}; "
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


def renderers(result, names):
    """Prints each battle camera's renderers side by side, the first as the
    measure of the others."""
    cameras = {}
    for scene in result["scenes"]:
        renderer = scene.get("renderer", "")
        if scene["kind"] == "battle" and renderer and scene["measured"]:
            camera = scene["name"].removesuffix("-" + renderer)
            cameras.setdefault(camera, []).append((renderer, scene["median"]))
    for camera, played in cameras.items():
        print()
        print(f"| {camera} | " + " | ".join(renderer for renderer, _ in played) + " |")
        print("|---|" + "---|" * len(played))
        for metric in names or RENDERERS:
            values = [median.get(metric) for _, median in played]
            if all(value is None for value in values):
                continue
            cells = []
            for index, value in enumerate(values):
                cell = shown(value)
                if metric == "fps" and index and value is not None and values[0]:
                    cell += f" ({value / values[0]:.2f}x)"
                cells.append(cell)
            print(f"| {metric} | " + " | ".join(cells) + " |")


def unlike(before, after):
    """Says what makes two results' numbers no measure of their builds."""
    if before.get("game", "totala") != after.get("game", "totala"):
        raise Refused("the two files played different games")
    for name, words in (("offscreen", "was presented offscreen"), ("check", "was a check")):
        if before.get(name, False) != after.get(name, False):
            print(f"Only the {'first' if before.get(name, False) else 'second'} {words}, so "
                  f"their times do not compare.")
    sizes = [result["settings"].get("resolution", "-") for result in (before, after)]
    if sizes[0] != sizes[1]:
        print(f"The files were played at {sizes[0]} and {sizes[1]}, so their times do not compare.")
    if before["machine"] != after["machine"]:
        print("The files come from different machines or systems.")
    for label, result in (("first", before), ("second", after)):
        busy = [scene["name"] for scene in result["scenes"]
                if any(run["preflight"]["checked"] and not run["preflight"]["quiet"]
                       for run in scene["runs"])]
        if busy:
            print(f"The {label}'s machine was busy for {', '.join(busy)}.")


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


def hardware(result):
    """Returns a machine's processor, cores, memory, graphics card and video
    memory as the matrix shows them."""
    machine, graphics = result["machine"], result["graphics"]
    cores = f"{machine['physical_cores']} cores, {machine['logical_cores']} threads"
    if machine["performance_cores"]:
        cores = (f"{machine['physical_cores']} cores ({machine['performance_cores']}P+"
                 f"{machine['efficiency_cores']}E)")
    memory = f"{machine['memory_bytes'] / 2 ** 30:.0f} GB"
    card = graphics.get("turned_adapter") or graphics.get("adapter") or "-"
    if card == "-":
        card = graphics.get("adapter", "-")
    budget = graphics.get("turned_vram_mb") or graphics.get("vram_mb") or "0"
    try:
        megabytes = int(budget)
    except ValueError:
        megabytes = 0
    vram = "-" if megabytes == 0 else (f"{megabytes / 1024:.1f} GB" if megabytes >= 1024
                                        else f"{megabytes} MB")
    if graphics.get("unified") == "1" and vram != "-":
        vram = f"unified, {vram}"
    return machine["cpu"] or "-", cores, memory, card, vram


def matrix(results, labels):
    """Prints a row for each machine: its hardware, then each drawn scene's
    slowest second, mean and fastest second in frames a second."""
    scenes = []
    for result in results:
        for scene in result["scenes"]:
            if scene["kind"] != "ticks" and scene["name"] not in scenes:
                scenes.append(scene["name"])
    print("| machine | CPU | cores | memory | GPU | VRAM | " +
          " | ".join(f"{name} FPS min / avg / max" for name in scenes) + " |")
    print("|---|---|---|---|---|---|" + "---|" * len(scenes))
    for index, result in enumerate(results):
        label = labels[index] if index < len(labels) else (
            result["machine"]["model"] or result["machine"]["platform"])
        cells = []
        played = {scene["name"]: scene for scene in result["scenes"]}
        for name in scenes:
            scene = played.get(name)
            if scene is None:
                cells.append("-")
            elif not scene["measured"]:
                cells.append("not measured")
            else:
                median = scene["median"]
                cells.append(" / ".join(f"{median[metric]:.0f}" if metric in median else "-"
                                        for metric in ("fps_min", "fps", "fps_max")))
        print(f"| {label} | " + " | ".join(hardware(result)) + " | " + " | ".join(cells) + " |")
    sizes = {result["settings"].get("resolution", "-") for result in results}
    pixels = {result["graphics"].get("pixels", "-") for result in results}
    print()
    print(f"Window {', '.join(sorted(sizes))}; drawn at {', '.join(sorted(pixels))} pixels; "
          f"FPS min and max are the slowest and fastest whole second of each scene's span, "
          f"avg its mean, each the median of the scene's runs.")
    if len(sizes) > 1:
        print("The files were played at different window sizes, so their frame rates do not "
              "compare.")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("results", nargs="+",
                        help="one result file, two to compare, or any number with --matrix")
    parser.add_argument("--check", action="store_true", help="only check the files")
    parser.add_argument("--metrics", help="the metrics to show, separated by commas")
    parser.add_argument("--runs", action="store_true", help="show each run and segment too")
    parser.add_argument("--matrix", action="store_true",
                        help="a row for each file's machine: its hardware and frame rates")
    parser.add_argument("--labels", help="with --matrix, the rows' names separated by commas")
    arguments = parser.parse_args()
    if len(arguments.results) > 2 and not arguments.matrix:
        parser.error("give one result, or two to compare, or --matrix")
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
    if arguments.matrix:
        matrix(results, arguments.labels.split(",") if arguments.labels else [])
    elif len(results) == 1:
        describe(results[0])
        table(results[0], names, arguments.runs)
        renderers(results[0], names)
    else:
        describe(results[0], "before: ")
        describe(results[1], "after:  ")
        try:
            unlike(results[0], results[1])
        except Refused as error:
            print(f"suite_result: {error}", file=sys.stderr)
            return 2
        compare(results[0], results[1], names)
    return 0


if __name__ == "__main__":
    sys.exit(main())
