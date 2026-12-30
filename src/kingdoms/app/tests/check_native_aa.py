#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Hold a Kingdoms battle drawn with Enhanced anti-aliasing to its plain pictures.

Two scenes are drawn headlessly in Full 3D at Enhanced anti-aliasing 2x and 4x, from above
and from another side, and a third battle zoomed out. The card draws the battlefield with that
many samples along each axis of a pixel and reduces them, each pixel the mean of its samples.
The check fails if:

- a picture's report does not say it was drawn with the level's samples;
- the picture from above has a luminance SSIM under 0.97 against Software's
  (docs/kingdoms/rendering.md), or differs from it anywhere outside the battlefield;
- the zoomed-out or the turned picture has a luminance SSIM under 0.97 against the same
  view at 8x, or the zoomed-out one differs from its plain picture outside the battlefield;
- the turned picture has a luminance SSIM under 0.92 against the turned picture drawn with
  one sample a pixel;
- more than 16 of a picture's pixels over two levels from its reference lie beside a tile's
  edge, and they are more than half of all that differ so: a seam; or
- a level's picture is the same as the plain one, or as the level's below it: nothing was
  smoothed.

Software draws neither a zoomed nor a turned view, so those have no frame of its to be held
to. Their plain pictures read one texel of the ground a pixel, and there no texel lies on a
pixel, so more samples change the ground under every pixel. The view at 8x is what the levels
come nearer to. The looser bound against the plain turned picture is for a fault every level
shares: a picture that shows another place or size.

From above at zoom 1 a seam is looked for against the card's plain picture:
check_native_card_fidelity.py holds that to Software with no seam, while the many blended
pixels in which it may differ from Software would hide one. In the other two views it is
looked for against the view at 8x. The game's report says where the tiles meet in the turned
view, by the ground its projection puts under each pixel.

The processor draws the turned view on SDL's dummy display. --video-driver names a display
that reaches a graphics card, which must then have drawn it.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import sys

from battle_steps import check
from check_native_camera import FIELD, SETTLE, fixed_start, turn, views
from check_native_card_fidelity import (BACKENDS, SCENES, TARGET_THRESHOLDS, TILE_EDGE,
                                        block_luminance_ssim, compare_frames, has_distinct_pixels,
                                        ppm_size, render_scene)

# Scenes of the card fidelity check with a model, its shadow, the shroud's edge and the
# panels: a commander on Aramon ground, and a building going up among Veruna's units.
CHECKED = ("aramon-castle-640x480", "veruna-construction-640x480")
# The zoomed-out battle is one the menus start, where a script's wheel reaches the camera: a
# monarch on Abnar's Terrace, at about three quarters of the map's scale.
SIZE = (640, 480)
NOTCHES = -2
LEVELS = (2, 4)
# The level the others are held to where Software draws no picture.
REFERENCE = 8
SSIM_MIN = TARGET_THRESHOLDS["full_3d_aa_luminance_ssim_min"]
# The seam rule of the tiled photos (docs/development/testing.md): a line along a
# tile's edge shows as most of the differing pixels, a model's edge that crosses one
# touches a few.
SEAM_PIXELS = 16
# The turned picture against its plain one.
TURNED_SSIM_MIN = 0.92
BY_PROCESSOR = "CPU depth fallback"
BY_CARD = "live GPU"


def differing(first, second):
    """Count the pixels two packed RGB pictures of one size differ in."""
    return sum(first[at:at + 3] != second[at:at + 3] for at in range(0, len(first), 3))


def is_seam(seam, over):
    """Return True where most of the pixels over two levels apart lie beside a tile's edge."""
    return seam > SEAM_PIXELS and 2 * seam > over


def seam_pixels(reference, body, width, edges):
    """Count a battlefield's pixels over two levels from the reference, beside a tile's edge and in all.

    `edges` is the battlefield, a row of flags for each of its rows: beside a tile's edge or not.
    """
    seam = over = 0
    for y, row in enumerate(edges):
        for x, beside in enumerate(row):
            at = 3 * (y * width + x)
            if any(abs(a - b) > 2 for a, b in zip(reference[at:at + 3], body[at:at + 3])):
                over += 1
                seam += beside
    return seam, over


def zoomed_edges(play, camera):
    """Mark a zoomed view's pixels beside a tile's edge, which lies on the nearest whole pixel."""
    left, top, zoom = camera

    def beside(length, origin):
        flags = [False] * length
        for tile in range(origin // TILE_EDGE, int((origin + length / zoom) // TILE_EDGE) + 2):
            edge = round((tile * TILE_EDGE - origin) * zoom)
            for pixel in (edge - 1, edge):
                if 0 < edge < length:
                    flags[pixel] = True
        return flags

    across, down = beside(play[0], left), beside(play[1], top)
    return [[row or column for column in across] for row in down]


def turned_edges(name, report, play):
    """Read which pixels of a turned view lie beside a tile's edge from the battle's report."""
    rows = re.findall(r"^Tile edges: ([0-9a-f]+)$", report, re.M)
    if len(rows) != play[1] or any(len(row) != (play[0] + 3) // 4 for row in rows):
        sys.exit(f"{name} names the tile edges of {len(rows)} rows, not of {play[0]}x{play[1]} pixels")
    edges = [[bit == "1" for digit in row for bit in f"{int(digit, 16):04b}"][:play[0]] for row in rows]
    marked = sum(map(sum, edges))
    # Seen from above, two pixels in 32 lie beside an edge along each axis.
    if not 0.05 < marked / (play[0] * play[1]) < 0.25:
        sys.exit(f"{name} has {marked} pixels beside a tile's edge")
    return edges


def outside(body, width, play):
    """Return the pixels right of the battlefield and below it."""
    stride = 3 * width
    return [body[y * stride + 3 * play[0]:(y + 1) * stride] for y in range(play[1])] + [body[play[1] * stride:]]


def sampled(name, report, line, level):
    """Fail unless the report's picture line says it was drawn with the level's samples."""
    found = re.findall(rf"^{line} [^\n]*, (\d+)x(\d+) samples a pixel[,.]", report, re.M)
    if found != [(str(level), str(level))]:
        sys.exit(f"{name} was not drawn with {level}x{level} samples a pixel\n{report}")


def check_above(args, scene):
    """Draw one scene from above, plain and at each level, and hold it to Software's."""
    name = scene["name"]
    width, height = scene["size"]
    failures = []
    soft_facts, soft = render_scene(args.game, args.setup, scene, "software", args.timeout)
    play = (soft_facts["play_width"], soft_facts["play_height"])
    origin = (soft_facts["view_x"], soft_facts["view_y"])
    _, plain = render_scene(args.game, args.setup, scene, "full-3d", args.timeout)
    below = plain
    for level in LEVELS:
        facts, body = render_scene(args.game, args.setup, scene, "full-3d", args.timeout,
                                   samples=level)
        sampled(f"{name} at {level}x", facts["report"], "Card scene:", level)
        if (facts["play_width"], facts["play_height"]) != play or (
                facts["view_x"], facts["view_y"]) != origin:
            failures.append(f"{name} at {level}x: the view differs from Software's")
        metrics = compare_frames(soft, body, width, height, *play, *origin)
        smoothing = compare_frames(plain, body, width, height, *play, *origin)
        smoothed = smoothing["differing_pixels"]
        seam = smoothing["tile_seam_pixels"]
        over = smoothing["above_two_levels_pixels"]
        print(f"{name} at {level}x: ssim={metrics['luminance_ssim']:.6f} "
              f"outside-the-battlefield={metrics['hud_differing_pixels']} "
              f"differs-from-plain={smoothed} over-two-levels={over} beside-a-tile-edge={seam}")
        if metrics["luminance_ssim"] < SSIM_MIN:
            failures.append(f"{name} at {level}x: luminance SSIM {metrics['luminance_ssim']:.6f} "
                            f"against Software is under {SSIM_MIN}")
        if metrics["hud_differing_pixels"]:
            failures.append(f"{name} at {level}x: {metrics['hud_differing_pixels']} pixels "
                            "outside the battlefield differ from Software's")
        if is_seam(seam, over):
            failures.append(f"{name} at {level}x: a seam, {seam} of the {over} pixels over two "
                            "levels from the plain picture's lie beside a tile's edge")
        if not smoothed or body == below:
            failures.append(f"{name} at {level}x: the picture is the one drawn with fewer samples")
        below = body
    return failures


def check_to_reference(size, name, line, draw, edges_of, plain_min):
    """Hold a view Software does not draw, at each level, to the same view at 8x.

    `draw` draws it with a number of samples, `line` begins what the report says of it,
    `edges_of` finds its tile edges in the facts of a picture, and `plain_min` is the least
    SSIM against the plain picture, or None.
    """
    width, height = size
    failures = []
    plain_facts, plain = draw(1)
    if "samples a pixel" in plain_facts["report"]:
        sys.exit(f"{name} was smoothed with anti-aliasing off\n{plain_facts['report']}")
    play = (plain_facts["play_width"], plain_facts["play_height"])
    facts, finest = draw(REFERENCE)
    sampled(f"{name} at {REFERENCE}x", facts["report"], line, REFERENCE)
    edges = edges_of(facts, play)
    print(f"{name} plain: ssim-against-{REFERENCE}x="
          f"{block_luminance_ssim(finest, plain, width, height):.6f}")
    below = plain
    for level in LEVELS:
        facts, body = draw(level)
        sampled(f"{name} at {level}x", facts["report"], line, level)
        ssim = block_luminance_ssim(finest, body, width, height)
        to_plain = block_luminance_ssim(plain, body, width, height)
        seam, over = seam_pixels(finest, body, width, edges)
        smoothed = differing(plain, body)
        print(f"{name} at {level}x: ssim-against-{REFERENCE}x={ssim:.6f} "
              f"ssim-against-plain={to_plain:.6f} differs-from-plain={smoothed} "
              f"over-two-levels-from-{REFERENCE}x={over} beside-a-tile-edge={seam}")
        if ssim < SSIM_MIN:
            failures.append(f"{name} at {level}x: luminance SSIM {ssim:.6f} against {REFERENCE}x "
                            f"is under {SSIM_MIN}")
        if plain_min is not None and to_plain < plain_min:
            failures.append(f"{name} at {level}x: luminance SSIM {to_plain:.6f} against the plain "
                            f"picture is under {plain_min}")
        if outside(body, width, play) != outside(plain, width, play):
            failures.append(f"{name} at {level}x: pixels outside the battlefield changed")
        if is_seam(seam, over):
            failures.append(f"{name} at {level}x: a seam, {seam} of the {over} pixels over two "
                            f"levels from {REFERENCE}x's lie beside a tile's edge")
        if not smoothed or body == below:
            failures.append(f"{name} at {level}x: the picture is the one drawn with fewer samples")
        below = body
    return failures


def check_zoomed(args):
    """Zoom a battle out by the wheel and hold it to 8x."""
    name = "abnars-terrace-640x480 zoomed out"
    command = [args.game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute",
               "--renderer=full-3d", "--seed", "7"]

    def draw(samples):
        pictures = []
        preferences = {"open-annihilation.anti-aliasing": samples} if samples > 1 else None
        report = check(command, f"{name} at {samples}x", [*fixed_start(), turn(NOTCHES), *SETTLE],
                       None, f"Renderer: full-3d ({BACKENDS['full-3d']})",
                       "Play area: {}x{} pixels.".format(*FIELD), snapshot=True, size=SIZE,
                       timeout=args.timeout, pictures=pictures, preferences=preferences)
        zoom = re.findall(r"^Card scene: \d+x\d+ at zoom ([\d.]+),", report, re.M)
        if len(zoom) != 1 or not 0.5 < float(zoom[0]) < 0.9:
            sys.exit(f"{name} was drawn at zoom {zoom}\n{report}")
        body = pictures[0].split(b"\n", 3)[-1]
        if ppm_size(pictures[0]) != SIZE or not has_distinct_pixels(body):
            sys.exit(f"{name} has no picture")
        return {"report": report, "play_width": FIELD[0], "play_height": FIELD[1]}, body

    return check_to_reference(SIZE, name, "Card scene: \\S+ at zoom", draw,
                              lambda facts, play: zoomed_edges(play, views(facts["report"])[-1]), None)


def check_turned(args, scene):
    """Turn one scene and hold it to 8x and to its plain picture."""
    backend = BY_PROCESSOR if args.video_driver == "dummy" else BY_CARD
    name = f"{scene['name']} turned ({backend})"

    def draw(samples):
        facts, body = render_scene(args.game, args.setup, scene, "full-3d", args.timeout,
                                   samples=samples, turned=True, video_driver=args.video_driver)
        drawn_by = re.findall(r"^Renderer: full-3d \((.*)\)$", facts["report"], re.M)
        if drawn_by != [backend]:
            sys.exit(f"{name} was drawn by {drawn_by}")
        return facts, body

    return check_to_reference(scene["size"], name, "Turned view:", draw,
                              lambda facts, play: turned_edges(name, facts["report"], play),
                              TURNED_SSIM_MIN)


def main(argv=None):
    """Parse arguments and run the Kingdoms anti-aliasing check."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("game", help="path to the open-annihilation executable")
    parser.add_argument("setup", help="path prefix of the shared skirmish order scripts")
    parser.add_argument("--timeout", type=int, default=120,
                        help="per-render timeout in seconds (default: %(default)s)")
    parser.add_argument("--video-driver", default="dummy",
                        help="SDL's video driver for the turned view; any but dummy must reach a "
                             "graphics card (default: %(default)s)")
    args = parser.parse_args(argv)
    game_dir = os.environ.get("OA_KINGDOMS_GAME_DIR", "")
    if not game_dir or not Path(game_dir).is_dir():
        sys.exit("OA_KINGDOMS_GAME_DIR is not set to a Kingdoms installation")
    drawn = [(part, args, scene) for scene in SCENES if scene["name"] in CHECKED
             for part in (check_above, check_turned)] + [(check_zoomed, args)]
    with ThreadPoolExecutor(max_workers=len(drawn)) as pool:
        parts = [pool.submit(*words) for words in drawn]
    failures = [failure for part in parts for failure in part.result()]
    for item in failures:
        print(f"FAIL: {item}", file=sys.stderr)
    if failures:
        return 1
    print(f"kingdoms-aa: PASS ({len(CHECKED)} scenes from above and turned, one zoomed out, "
          f"at {' and '.join(f'{n}x' for n in LEVELS)})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
