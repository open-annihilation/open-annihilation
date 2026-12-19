#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Hold Shift in a battle while the king has queued moves, and see their marks drawn."""

import sys

from battle_steps import check, click, key, ppm_pixel
from check_native_skirmish import fixed_start

SHIFT = key(1073742049, 225)
# Where the king stands when selected.
KING = (256, 185)
# Two points on open ground, the second queued behind the first.
FIRST = (320, 185)
SECOND = (380, 240)


def steps(held_at_end):
    """Select the king, queue two moves with Shift, then keep or let go of Shift."""
    down, up = SHIFT
    king = fixed_start() + [click(*KING), None]
    queue = [[down], click(*FIRST), None, click(*SECOND), None]
    # Let a few frames pass so the king sets off and the pips slide.
    settle = [None] * 4
    end = [None, None] if held_at_end else [[up], None]
    return king + queue + settle + end


def changed_pixels(first, second, near, radius):
    """Count the pixels the two snapshots disagree on within `radius` of `near`."""
    x0, y0 = near
    count = 0
    for y in range(y0 - radius, y0 + radius + 1):
        for x in range(x0 - radius, x0 + radius + 1):
            if ppm_pixel(first, x, y) != ppm_pixel(second, x, y):
                count += 1
    return count


def distance_to_segment(point, start, end):
    """Distance in pixels from `point` to the segment from `start` to `end`."""
    (px, py), (ax, ay), (bx, by) = point, start, end
    dx, dy = bx - ax, by - ay
    length = dx * dx + dy * dy
    share = 0.0 if length == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / length))
    nx, ny = ax + share * dx - px, ay + share * dy - py
    return (nx * nx + ny * ny) ** 0.5


def stray_pixels(first, second, path, reach):
    """Return the pixels the two snapshots disagree on farther than `reach` from `path`."""
    parts = first.split(b"\n", 3)
    width, height = (int(word) for word in parts[1].split())
    body, other = parts[3], second.split(b"\n", 3)[3]
    stray = []
    for y in range(height):
        for x in range(width):
            index = (y * width + x) * 3
            if body[index:index + 3] == other[index:index + 3]:
                continue
            if all(distance_to_segment((x, y), a, b) > reach for a, b in zip(path, path[1:])):
                stray.append((x, y))
    return stray


def run(command, name, held):
    """Run the battle and return its report and snapshot."""
    pictures = []
    report = check(command, name, steps(held), None, "Selected local units: 1.",
                   snapshot=True, pictures=pictures)
    return report, pictures[0]


def main(command):
    """With Shift held the cursor and pips are drawn at both targets; without, they are not."""
    held_report, held = run(command, "order marks held", True)
    free_report, free = run(command, "order marks released", False)
    for report in (held_report, free_report):
        if report.count("Move_Ground target") != 2:
            sys.exit(f"Expected two queued moves\n{report}")
    for target in (FIRST, SECOND):
        if changed_pixels(held, free, target, 12) == 0:
            sys.exit(f"No order mark drawn near {target} while Shift is held")
    # Away from the king's path through both targets the two pictures agree.
    stray = stray_pixels(held, free, [KING, FIRST, SECOND], 24)
    if stray:
        sys.exit(f"Holding Shift changed {len(stray)} pixels away from the queued moves, "
                 f"first at {stray[0]}")
    print("order marks drawn at both targets")


if __name__ == "__main__":
    main(sys.argv[1:])
