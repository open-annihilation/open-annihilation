#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Hold a Kingdoms battle drawn with Enhanced anti-aliasing to its plain pictures.

Each scene is drawn headlessly in Full 3D at Enhanced anti-aliasing 2x and 4x, from above
and from another side. The card draws the battlefield with that many samples along each
axis of a pixel and reduces them, each pixel the mean of its samples. The check fails if:

- a picture's report does not say it was drawn with the level's samples;
- the picture from above has a luminance SSIM under 0.97 against Software's
  (docs/kingdoms/rendering.md), or differs from it anywhere outside the battlefield;
- more than 16 of its pixels that differ from the card's plain picture by more than two
  levels lie beside a tile's edge, and they are more than half of all that differ so: a
  seam. The plain picture is the one to look for a seam against, since
  check_native_card_fidelity.py holds it to Software with no seam, while the many blended
  pixels in which it may differ from Software would hide one;
- the turned picture has a luminance SSIM under 0.92 against the turned picture drawn
  with one sample a pixel, which is the plain picture of that view, or the 4x one
  under 0.97 against the 2x one; or
- a level's picture is the same as the plain one, or as the level's below it: nothing
  was smoothed.

Software does not turn the view, so the turned picture has no Software frame to be held
to. Its plain picture reads the nearest texel of the ground once a pixel, and seen at an
angle no texel lies on a pixel, so more samples change the ground under every pixel: the
smoothed picture measures 0.93 to 0.95 against the plain one, not the 0.97 of the view
from above, where each texel is a pixel. The bound here catches a picture that shows
another place or size, and the levels are held to each other. No rule for a seam is
applied to the turned picture: the check has no map of the tiles' edges in that view.
"""

import argparse
import os
from pathlib import Path
import re
import sys

from check_native_card_fidelity import (SCENES, TARGET_THRESHOLDS, block_luminance_ssim,
                                        compare_frames, render_scene)

# Scenes of the card fidelity check with a model, its shadow, the shroud's edge and the
# panels: a commander on Aramon ground, and a building going up among Veruna's units.
CHECKED = ("aramon-castle-640x480", "veruna-construction-640x480")
LEVELS = (2, 4)
SSIM_MIN = TARGET_THRESHOLDS["full_3d_aa_luminance_ssim_min"]
# The seam rule of the tiled photos (docs/development/testing.md): a line along a
# tile's edge shows as most of the differing pixels, a model's edge that crosses one
# touches a few.
SEAM_PIXELS = 16
# The turned picture against its plain one, and a level against the level below it.
TURNED_SSIM_MIN = 0.92
TURNED_LEVELS_SSIM_MIN = SSIM_MIN
TURNED_BACKENDS = ("CPU depth fallback", "live GPU")


def differing(first, second):
    """Count the pixels two packed RGB pictures of one size differ in."""
    return sum(first[at:at + 3] != second[at:at + 3] for at in range(0, len(first), 3))


def is_seam(metrics):
    """Return True where most of the pixels over two levels apart lie beside a tile's edge."""
    seam = metrics["tile_seam_pixels"]
    return seam > SEAM_PIXELS and 2 * seam > metrics["above_two_levels_pixels"]


def sampled(name, report, line, level):
    """Fail unless the report's picture line says it was drawn with the level's samples."""
    found = re.findall(rf"^{line}: [^\n]*, (\d+)x(\d+) samples a pixel[,.]", report, re.M)
    if found != [(str(level), str(level))]:
        sys.exit(f"{name} was not drawn with {level}x{level} samples a pixel\n{report}")


def check_scene(args, scene):
    """Draw one scene plain and at each level, from above and turned, and compare."""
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
        sampled(f"{name} at {level}x", facts["report"], "Card scene", level)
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
        if is_seam(smoothing):
            failures.append(f"{name} at {level}x: a seam, {seam} of the {over} pixels over two "
                            "levels from the plain picture's lie beside a tile's edge")
        if not smoothed or body == below:
            failures.append(f"{name} at {level}x: the picture is the one drawn with fewer samples")
        below = body

    turned_facts, turned = render_scene(args.game, args.setup, scene, "full-3d", args.timeout,
                                        turned=True)
    backend = re.findall(r"^Renderer: full-3d \((.*)\)$", turned_facts["report"], re.M)
    if len(backend) != 1 or backend[0] not in TURNED_BACKENDS:
        sys.exit(f"{name} turned was drawn by {backend}\n{turned_facts['report']}")
    if "samples a pixel" in turned_facts["report"]:
        sys.exit(f"{name} turned was smoothed with anti-aliasing off\n{turned_facts['report']}")
    below = turned
    for level in LEVELS:
        facts, body = render_scene(args.game, args.setup, scene, "full-3d", args.timeout,
                                   samples=level, turned=True)
        sampled(f"{name} turned at {level}x", facts["report"], "Turned view", level)
        ssim = block_luminance_ssim(turned, body, width, height)
        stepped = block_luminance_ssim(below, body, width, height)
        smoothed = differing(turned, body)
        print(f"{name} turned at {level}x ({backend[0]}): ssim={ssim:.6f} "
              f"ssim-against-the-level-below={stepped:.6f} differs-from-plain={smoothed}")
        if ssim < TURNED_SSIM_MIN:
            failures.append(f"{name} turned at {level}x: luminance SSIM {ssim:.6f} against the "
                            f"plain turned picture is under {TURNED_SSIM_MIN}")
        if below is not turned and stepped < TURNED_LEVELS_SSIM_MIN:
            failures.append(f"{name} turned at {level}x: luminance SSIM {stepped:.6f} against "
                            f"the level below is under {TURNED_LEVELS_SSIM_MIN}")
        if not smoothed or body == below:
            failures.append(f"{name} turned at {level}x: the picture is the one drawn with "
                            "fewer samples")
        below = body
    return failures


def main(argv=None):
    """Parse arguments and run the Kingdoms anti-aliasing check."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("game", help="path to the open-annihilation executable")
    parser.add_argument("setup", help="path prefix of the shared skirmish order scripts")
    parser.add_argument("--timeout", type=int, default=120,
                        help="per-render timeout in seconds (default: %(default)s)")
    args = parser.parse_args(argv)
    game_dir = os.environ.get("OA_KINGDOMS_GAME_DIR", "")
    if not game_dir or not Path(game_dir).is_dir():
        sys.exit("OA_KINGDOMS_GAME_DIR is not set to a Kingdoms installation")
    failures = []
    for scene in SCENES:
        if scene["name"] in CHECKED:
            failures.extend(check_scene(args, scene))
    for item in failures:
        print(f"FAIL: {item}", file=sys.stderr)
    if failures:
        return 1
    print(f"kingdoms-aa: PASS ({len(CHECKED)} scenes at {', '.join(f'{n}x' for n in LEVELS)}, "
          "from above and turned)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
