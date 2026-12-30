#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Compare Kingdoms Hardware 2D and Full 3D default-view battle frames to Software.

Each representative scene is rendered headlessly in Software, Hardware 2D and
Full 3D at its native resolution and zoom 1. The check measures the counts from
docs/kingdoms/rendering.md against the Software frame and fails if:

- Hardware 2D differs from Software by even one pixel before scaling;
- the game's own comparison finds a pixel of Full 3D's outside its blend rule,
  or more model pixels than that rule allows;
- the card drew the scene with less in it than the scene holds;
- Software's frame of a scene that pins one is another picture; or
- any measured difference count rises above the stored baseline, or luminance
  SSIM falls below the stored baseline.

Pass --write-baseline to record freshly measured baselines into the baseline
file beside this script (only after a reviewed improvement, as documented in
docs/kingdoms/rendering.md).
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import sys

from battle_steps import CARD_LADDER, check, darien_steps
from check_native_battle import circle_frame
from check_native_start import ppm_size

DEFAULT_BASELINE = Path(__file__).resolve().parent / "card_fidelity" / "baseline.json"
# The path each renderer draws by on a machine with no graphics card. A frame
# drawn by another path is not the renderer's, and would match for nothing.
BACKENDS = {
    "software": "software",
    "hardware-2d": "SDL software texture",
    "full-3d": "SDL software card executor",
}
TILE_EDGE = 32
SSIM_BLOCK = 8
SSIM_C1 = (0.01 * 255.0) ** 2
SSIM_C2 = (0.03 * 255.0) ** 2
SSIM_TOLERANCE = 1e-6

# Target thresholds for Full 3D's top-down default view at zoom 1
# (docs/kingdoms/rendering.md). The game counts the first three itself: only it
# knows which pixels a model covers and how often each pixel was blended.
TARGET_THRESHOLDS = {
    "hardware_2d_differing_pixels": 0,
    "full_3d_pixels_outside_blend_rule": 0,
    "full_3d_mesh_pct": 0.5,
    "full_3d_tile_seam_pixels": 0,
    "full_3d_luminance_ssim_min": 0.985,
    "full_3d_aa_luminance_ssim_min": 0.97,
}

COUNT_METRICS = (
    "differing_pixels",
    "hud_differing_pixels",
    "battlefield_differing_pixels",
    "within_two_levels_pixels",
    "above_two_levels_pixels",
    "above_two_levels_outside_one_px",
    "tile_seam_pixels",
    "max_channel_delta",
)

# Representative battle scenes: six base scenes plus Iron Plague Creon at 640x480,
# and one larger-resolution battle at 1024x768.
# `facts` are lines of the battle's own report that show the scene still holds
# what its description says. `drawn` is the least the card must draw of each kind
# of thing besides the ground. `software_sha256` pins Software's frame. No scene
# has a finished structure in it: Software alone smooths those (battle_steps.UNSMOOTHED).
SCENES = [
    {
        "name": "aramon-castle-640x480",
        "drawn": {"sprites": 1, "meshes": 1, "shadows": 1, "shroud_tiles": 1},
        "description": "Aramon terrain, commander with shadow, selection drag lines, fog edge and HUD",
        "facts": ["aramon palette", "Model slot 54 at "],
        "terrain": "Castle",
        "size": (640, 480),
        "ticks": 100,
        "script": {
            "random_start_locations": False,
            "sides": {"player": "aramon", "computer": "taros"},
            "show_damage": True,
        },
        "steps": [[
            {"kind": "button_down", "x": 202, "y": 119, "button": "left"},
            {"kind": "pointer_move", "x": 308, "y": 236},
        ]],
    },
    {
        "name": "veruna-construction-640x480",
        "drawn": {"sprites": 1, "meshes": 2, "shadows": 1, "shroud_tiles": 1},
        "description": "Veruna terrain, building under construction, models with shadows, health plate and fog edge",
        "facts": ["veruna palette", "Viewing seat 0, slot 131, build remaining 0.588897."],
        "terrain": "Abnar's Terrace",
        "size": (640, 480),
        "ticks": 400,
        "script": {
            "view_unit": 131,
            "show_damage": True,
            "moves": [{"tick": 1, "slot": 127, "x": 41, "z": 186, "build": "ARAAT"}],
        },
    },
    {
        "name": "taros-alkhest-640x480",
        "drawn": {"sprites": 1, "meshes": 1, "shadows": 1, "shroud_tiles": 1},
        "description": "Taros terrain, Necromancer model with shadow, fog edge and HUD",
        "facts": ["taros palette", "LIVE slot 54 TARNECRO ", "Model slot 54 at "],
        "terrain": "Alkhest Quadrille",
        "size": (640, 480),
        "ticks": 100,
        "script": {
            "random_start_locations": False,
            "sides": {"player": "taros", "computer": "aramon"},
        },
    },
    {
        "name": "water-per-mare-640x480",
        "drawn": {"sprites": 1, "meshes": 1, "shadows": 1, "shroud_tiles": 1},
        "description": "Coastal water terrain, Zhon flying commander with shadow, fog edge and HUD",
        "facts": ["veruna palette", "LIVE slot 54 ZONHUNT ", "Model slot 54 at "],
        "terrain": "Per Mare Per Terras",
        "size": (640, 480),
        "ticks": 100,
        "script": {
            "random_start_locations": False,
            "sides": {"player": "zhon", "computer": "aramon"},
        },
    },
    {
        "name": "zhon-lightning-640x480",
        "drawn": {"sprites": 1, "meshes": 2, "shadows": 1, "shroud_tiles": 1},
        "description": "Zhon terrain, monarchs in combat with spell shot in flight, models and fog edge",
        "facts": ["zhon palette"],
        "terrain": "Inner Circle",
        "size": (640, 480),
        "circle": "lightning",
    },
    {
        "name": "zhon-burst-light-640x480",
        "drawn": {"sprites": 1, "meshes": 2, "shadows": 1, "shroud_tiles": 1},
        "description": "Zhon terrain, monarchs in combat beside bursts, whose light stands on the ground and the units",
        "facts": ["zhon palette"],
        "terrain": "Inner Circle",
        "size": (640, 480),
        "circle": "burst",
    },
    {
        "name": "zhon-burning-tree-640x480",
        "drawn": {"sprites": 4, "meshes": 1, "shadows": 1, "shroud_tiles": 1},
        "description": "Zhon terrain, a tree on fire between its back and front flames, commander with shadow, fog edge and HUD",
        "facts": ["zhon palette", "Order after tick 10: LIGHT feature ZonTree04 at 15,63 cells\n",
                  "Burning feature ZonTree04 at 15,63 cells front flame 15 back flame 15\n"],
        "software_sha256": "9294a9796cd141248749d436451d60cddedd0c14d347b8c1217e8fa5f7988f04",
        "terrain": "Iapur Narrows",
        "size": (640, 480),
        "ticks": 40,
        "script": {
            "random_start_locations": False,
            "sides": {"player": "zhon", "computer": "aramon"},
            "moves": [{"tick": 10, "x": 15, "z": 63, "light": True}],
        },
    },
    {
        "name": "darien-group-640x480",
        # These units' shadows are pictures of their own, as their rings are.
        "drawn": {"sprites": 24, "meshes": 12, "shadows": 0, "shroud_tiles": 1},
        "description": "Book of Darien opening group of twelve units with shadows, selection rings, health plates and fog",
        "facts": ["Mission started. Live units: 62.", "Selected local units: 12."],
        "campaign": "darien",
        "size": (640, 480),
        "ticks": 100,
        "script": {
            "select_visible": True,
            "show_damage": True,
        },
    },
    {
        "name": "creon-keep-640x480",
        "drawn": {"sprites": 1, "meshes": 1, "shadows": 1, "shroud_tiles": 1},
        "description": "Iron Plague Creon terrain, Sage model with shadow, fog edge and HUD",
        "facts": ["creon palette", "LIVE slot 23 CRESAGE ", "Model slot 23 at "],
        "terrain": "Crusader's Keep",
        "size": (640, 480),
        "ticks": 100,
        "iron_plague": True,
        "script": {
            "random_start_locations": False,
            "sides": {"player": "creon", "computer": "aramon"},
        },
    },
    {
        "name": "veruna-construction-1024x768",
        "drawn": {"sprites": 1, "meshes": 2, "shadows": 1, "shroud_tiles": 1},
        "description": "Larger 1024x768 battle with wider play area, placed HUD, construction, models and fog edge",
        "facts": ["Play area: 896x720 pixels.", "Viewing seat 0, slot 131, build remaining 0.588897."],
        "terrain": "Abnar's Terrace",
        "size": (1024, 768),
        "ticks": 400,
        "script": {
            "view_unit": 131,
            "show_damage": True,
            "moves": [{"tick": 1, "slot": 127, "x": 41, "z": 186, "build": "ARAAT"}],
        },
    },
]


def has_distinct_pixels(body):
    """Return True when the packed RGB frame is not a single flat colour."""
    if len(body) < 6:
        return False
    first = body[:3]
    for offset in range(3, len(body), 3):
        if body[offset:offset + 3] != first:
            return True
    return False


def tile_seam_masks(play_w, play_h, view_x, view_y):
    """Mark battlefield columns and rows adjacent to 32-pixel terrain tile boundaries."""
    seam_col = bytearray(play_w)
    for x in range(1, play_w):
        if (x + view_x) % TILE_EDGE == 0:
            seam_col[x - 1] = 1
            seam_col[x] = 1
    seam_row = bytearray(play_h)
    for y in range(1, play_h):
        if (y + view_y) % TILE_EDGE == 0:
            seam_row[y - 1] = 1
            seam_row[y] = 1
    return seam_col, seam_row


def matches_within_one_pixel(soft, width, play_w, play_h, x, y, cr, cg, cb):
    """Return True if any Software battlefield pixel in the 3x3 neighbourhood is within 2 levels."""
    stride = width * 3
    y0 = max(0, y - 1)
    y1 = min(play_h - 1, y + 1)
    x0 = max(0, x - 1)
    x1 = min(play_w - 1, x + 1)
    for ny in range(y0, y1 + 1):
        row_base = ny * stride
        for nx in range(x0, x1 + 1):
            at = row_base + nx * 3
            if (abs(soft[at] - cr) <= 2 and
                    abs(soft[at + 1] - cg) <= 2 and
                    abs(soft[at + 2] - cb) <= 2):
                return True
    return False


def block_luminance_ssim(soft, cand, width, height):
    """Compute whole-frame SSIM on the ITU-R BT.601 luminance plane over 8x8 blocks."""
    if soft == cand:
        return 1.0
    blocks_x = width // SSIM_BLOCK
    blocks_y = height // SSIM_BLOCK
    if blocks_x == 0 or blocks_y == 0:
        return 1.0
    stride = width * 3
    block_bytes = SSIM_BLOCK * 3
    n = float(SSIM_BLOCK * SSIM_BLOCK)
    total = 0.0
    for by in range(blocks_y):
        y_base = by * SSIM_BLOCK
        for bx in range(blocks_x):
            x_off = bx * block_bytes
            identical = True
            for dy in range(SSIM_BLOCK):
                start = (y_base + dy) * stride + x_off
                if soft[start:start + block_bytes] != cand[start:start + block_bytes]:
                    identical = False
                    break
            if identical:
                total += 1.0
                continue
            sum_x = 0.0
            sum_y = 0.0
            sum_xx = 0.0
            sum_yy = 0.0
            sum_xy = 0.0
            for dy in range(SSIM_BLOCK):
                pos = (y_base + dy) * stride + x_off
                end = pos + block_bytes
                while pos < end:
                    lx = 0.299 * soft[pos] + 0.587 * soft[pos + 1] + 0.114 * soft[pos + 2]
                    ly = 0.299 * cand[pos] + 0.587 * cand[pos + 1] + 0.114 * cand[pos + 2]
                    sum_x += lx
                    sum_y += ly
                    sum_xx += lx * lx
                    sum_yy += ly * ly
                    sum_xy += lx * ly
                    pos += 3
            mu_x = sum_x / n
            mu_y = sum_y / n
            var_x = max(0.0, sum_xx / n - mu_x * mu_x)
            var_y = max(0.0, sum_yy / n - mu_y * mu_y)
            cov_xy = sum_xy / n - mu_x * mu_y
            num = (2.0 * mu_x * mu_y + SSIM_C1) * (2.0 * cov_xy + SSIM_C2)
            den = (mu_x * mu_x + mu_y * mu_y + SSIM_C1) * (var_x + var_y + SSIM_C2)
            total += num / den if den > 0.0 else 1.0
    return round(total / (blocks_x * blocks_y), 6)


def compare_frames(soft, cand, width, height, play_w, play_h, view_x, view_y):
    """Measure all fidelity counts and luminance SSIM of cand against soft."""
    if soft == cand:
        return {
            "differing_pixels": 0,
            "hud_differing_pixels": 0,
            "battlefield_differing_pixels": 0,
            "within_two_levels_pixels": 0,
            "above_two_levels_pixels": 0,
            "above_two_levels_pct": 0.0,
            "above_two_levels_outside_one_px": 0,
            "tile_seam_pixels": 0,
            "max_channel_delta": 0,
            "luminance_ssim": 1.0,
        }

    seam_col, seam_row = tile_seam_masks(play_w, play_h, view_x, view_y)
    stride = width * 3
    differing = 0
    hud_diff = 0
    field_diff = 0
    within_two = 0
    above_two = 0
    outside_one_px = 0
    tile_seam = 0
    max_delta = 0

    for y in range(height):
        row_start = y * stride
        row_end = row_start + stride
        if soft[row_start:row_end] == cand[row_start:row_end]:
            continue
        in_play_row = y < play_h
        row_on_seam = in_play_row and seam_row[y] != 0
        for x in range(width):
            at = row_start + x * 3
            sr, sg, sb = soft[at], soft[at + 1], soft[at + 2]
            cr, cg, cb = cand[at], cand[at + 1], cand[at + 2]
            if sr == cr and sg == cg and sb == cb:
                continue
            dr = sr - cr if sr >= cr else cr - sr
            dg = sg - cg if sg >= cg else cg - sg
            db = sb - cb if sb >= cb else cb - sb
            delta = dr if dr >= dg else dg
            if db > delta:
                delta = db
            differing += 1
            if delta > max_delta:
                max_delta = delta
            if in_play_row and x < play_w:
                field_diff += 1
                if delta <= 2:
                    within_two += 1
                else:
                    above_two += 1
                    if row_on_seam or seam_col[x]:
                        tile_seam += 1
                    if not matches_within_one_pixel(soft, width, play_w, play_h, x, y, cr, cg, cb):
                        outside_one_px += 1
            else:
                hud_diff += 1

    play_pixels = max(1, play_w * play_h)
    return {
        "differing_pixels": differing,
        "hud_differing_pixels": hud_diff,
        "battlefield_differing_pixels": field_diff,
        "within_two_levels_pixels": within_two,
        "above_two_levels_pixels": above_two,
        "above_two_levels_pct": round(100.0 * above_two / play_pixels, 6),
        "above_two_levels_outside_one_px": outside_one_px,
        "tile_seam_pixels": tile_seam,
        "max_channel_delta": max_delta,
        "luminance_ssim": block_luminance_ssim(soft, cand, width, height),
    }


def card_scene(name, scene, report):
    """Return what the card drew and how its model pixels compare, from the battle's report."""
    size = "{}x{}".format(*scene["size"])
    drawn = re.findall(r"^Card scene: (\d+x\d+), (\d+) terrain quads, (\d+) sprites, (\d+) meshes, "
                       r"(\d+) shadows, (\d+) shroud tiles\.$", report, re.M)
    rule = re.findall(r"^Blend rule: outside it 0 opaque, 0 blended and (\d+) mesh pixels of (\d+), "
                      r"0 on a seam\.$", report, re.M)
    if len(drawn) != 1 or drawn[0][0] != size or len(rule) != 1:
        sys.exit(f"{name} was not drawn as one card scene at {size}\n{report}")
    counts = dict(zip(("terrain_quads", "sprites", "meshes", "shadows", "shroud_tiles"), map(int, drawn[0][1:])))
    for kind, least in {"terrain_quads": 1, **scene["drawn"]}.items():
        if counts[kind] < least:
            sys.exit(f"{name} draws {counts[kind]} {kind}, fewer than {least}\n{report}")
    mesh, field = map(int, rule[0])
    if 100.0 * mesh > field * TARGET_THRESHOLDS["full_3d_mesh_pct"]:
        sys.exit(f"{name} has {mesh} model pixels of {field} outside the blend rule")
    return counts, mesh


def render_scene(game, setup, scene, renderer, timeout, samples=1, turned=False,
                 video_driver="dummy"):
    """Run one headless Kingdoms battle in the requested renderer and return its view and RGB bytes.

    `samples` above 1 sets Enhanced anti-aliasing to that level, and `turned` draws the battle
    from another side, with the ground's tile edges in the report. Neither picture is held to
    the blend rule, which is for the card's plain picture from above.
    """
    how = renderer + (f" at {samples}x" if samples > 1 else "") + (" turned" if turned else "")
    name = f"{scene['name']} ({how})"
    size = tuple(scene["size"])
    display = dict(scene.get("script", {}))
    facts = list(scene["facts"])
    if not turned:
        facts.insert(0, f"Renderer: {renderer} ({BACKENDS[renderer]})")
    ticks = scene.get("ticks")
    steps = scene.get("steps", [None])
    command = [game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute",
               f"--renderer={renderer}", "--seed", "7"]
    if scene.get("campaign") == "darien":
        steps = darien_steps()
    else:
        command += ["--terrain", scene["terrain"], "--resolution", f"{size[0]}x{size[1]}"]
    if "circle" in scene:
        ticks, _, display, _, _ = circle_frame(scene["circle"], setup, facts)
        display["random_start_locations"] = False
    command += ["--match-ticks", str(ticks)]
    card = renderer == "full-3d" and samples == 1 and not turned
    if card:
        command.append("--check-renderer-ladder")
        facts.append(CARD_LADDER)
    if turned:
        command.append("--check-live-renderer")
        display["tile_edges"] = True
    preferences = {"open-annihilation.anti-aliasing": samples} if samples > 1 else None
    pictures = []
    report = check(command, name, steps, None, *facts, display=display, snapshot=True,
                   size=size, timeout=timeout, pictures=pictures, preferences=preferences,
                   video_driver=video_driver)
    counts, mesh = card_scene(name, scene, report) if card else (None, None)
    play = re.search(r"^Play area: (\d+)x(\d+) pixels\.$", report, re.M)
    view = re.search(r"^Battle view: (\d+x\d+) at (-?\d+),(-?\d+) pixels, visible units: (\d+)\.$",
                     report, re.M)
    if not play or not view or view[1] != f"{size[0]}x{size[1]}" or not int(view[4]):
        sys.exit(f"{name} has no battle view with a unit in it\n{report}")
    body = pictures[0].split(b"\n", 3)[-1]
    if ppm_size(pictures[0]) != size or len(body) != size[0] * size[1] * 3:
        sys.exit(f"{name} has an incomplete snapshot")
    if not has_distinct_pixels(body):
        sys.exit(f"{name} produced a flat snapshot")
    return {
        "backend": None if turned else BACKENDS[renderer],
        "play_width": int(play[1]),
        "play_height": int(play[2]),
        "view_x": int(view[2]),
        "view_y": int(view[3]),
        "visible_units": int(view[4]),
        "card_scene": counts,
        "mesh_pixels": mesh,
        "report": report,
    }, body


def check_against_baseline(scene_name, renderer, metrics, baseline_entry):
    """Return a list of failure messages comparing measured metrics to baseline and rules."""
    failures = []
    if renderer == "hardware-2d" and metrics["differing_pixels"] != 0:
        failures.append(
            f"{scene_name} hardware-2d differs from Software before scaling: "
            f"{metrics['differing_pixels']} differing pixels (max delta {metrics['max_channel_delta']})"
        )
    if baseline_entry is None:
        failures.append(f"{scene_name} {renderer}: missing baseline entry")
        return failures
    for key in COUNT_METRICS:
        actual = metrics[key]
        allowed = baseline_entry[key]
        if actual > allowed:
            failures.append(f"{scene_name} {renderer}: {key} {actual} exceeds baseline {allowed}")
    if renderer == "full-3d":
        for text, actual, allowed in (
                ("model pixels outside the blend rule", metrics["mesh_pixels_outside_blend_rule"],
                 baseline_entry["mesh_pixels_outside_blend_rule"]),
                ("differing pixels on the HUD", metrics["hud_differing_pixels"], 0)):
            if actual > allowed:
                failures.append(f"{scene_name} full-3d: {actual} {text}, at most {allowed} allowed")
        if metrics["luminance_ssim"] < TARGET_THRESHOLDS["full_3d_luminance_ssim_min"]:
            failures.append(f"{scene_name} full-3d: luminance_ssim {metrics['luminance_ssim']:.6f} "
                            f"below {TARGET_THRESHOLDS['full_3d_luminance_ssim_min']}")
    min_ssim = baseline_entry["luminance_ssim"]
    if metrics["luminance_ssim"] + SSIM_TOLERANCE < min_ssim:
        failures.append(
            f"{scene_name} {renderer}: luminance_ssim {metrics['luminance_ssim']:.6f} "
            f"below baseline {min_ssim:.6f}"
        )
    return failures


def format_metrics_line(scene_name, renderer, backend, metrics, status):
    """Format one human-readable per-scene, per-renderer summary line."""
    return (
        f"{scene_name} {renderer} ({backend}): "
        f"diff={metrics['differing_pixels']} "
        f"hud={metrics['hud_differing_pixels']} "
        f"field={metrics['battlefield_differing_pixels']} "
        f"<=2={metrics['within_two_levels_pixels']} "
        f">2={metrics['above_two_levels_pixels']} ({metrics['above_two_levels_pct']:.4f}%) "
        f">1px={metrics['above_two_levels_outside_one_px']} "
        f"seam={metrics['tile_seam_pixels']} "
        f"max={metrics['max_channel_delta']} "
        f"ssim={metrics['luminance_ssim']:.6f} "
        f"{status}"
    )


def has_iron_plague(game_dir):
    """Return True when the Kingdoms installation includes IPData.hpi."""
    return any(entry.name.lower() == "ipdata.hpi" for entry in Path(game_dir).iterdir())


def run_check(args):
    """Render every active scene in all three renderers and check or write the baseline."""
    if args.write_baseline and args.scene:
        sys.exit("--write-baseline records every scene: leave --scene out")
    game_dir = os.environ.get("OA_KINGDOMS_GAME_DIR", "")
    if not game_dir or not Path(game_dir).is_dir():
        sys.exit("OA_KINGDOMS_GAME_DIR is not set to a Kingdoms installation")
    expansion = has_iron_plague(game_dir)

    baseline = {}
    if not args.write_baseline:
        if not args.baseline.is_file():
            sys.exit(f"missing baseline file: {args.baseline}")
        baseline = json.loads(args.baseline.read_text(encoding="utf-8"))

    recorded = {"thresholds": TARGET_THRESHOLDS, "scenes": {}}
    failures = []
    scenes_640 = 0
    scenes_1024 = 0

    for scene in SCENES:
        if args.scene and scene["name"] not in args.scene:
            continue
        if scene.get("iron_plague") and not expansion:
            print(f"{scene['name']}: skipped (Iron Plague IPData.hpi not installed)")
            continue
        width, height = scene["size"]
        if (width, height) == (640, 480):
            scenes_640 += 1
        elif (width, height) == (1024, 768):
            scenes_1024 += 1

        soft_facts, soft_body = render_scene(args.game, args.setup, scene, "software", args.timeout)
        print(
            f"{scene['name']} software ({soft_facts['backend']}): "
            f"{width}x{height} play={soft_facts['play_width']}x{soft_facts['play_height']} "
            f"view={soft_facts['view_x']},{soft_facts['view_y']} "
            f"units={soft_facts['visible_units']} sha256={hashlib.sha256(soft_body).hexdigest()[:16]}"
        )
        pinned = scene.get("software_sha256")
        drawn = hashlib.sha256(soft_body).hexdigest()
        if pinned and drawn != pinned:
            failures.append(f"{scene['name']} software: the frame is {drawn}, expected {pinned}")
        scene_record = {
            "description": scene["description"],
            "width": width,
            "height": height,
            "play_width": soft_facts["play_width"],
            "play_height": soft_facts["play_height"],
            "renderers": {},
        }
        baseline_scene = baseline.get("scenes", {}).get(scene["name"], {})
        baseline_renderers = baseline_scene.get("renderers", {})

        for renderer in ("hardware-2d", "full-3d"):
            cand_facts, cand_body = render_scene(args.game, args.setup, scene, renderer, args.timeout)
            if (cand_facts["play_width"], cand_facts["play_height"],
                    cand_facts["view_x"], cand_facts["view_y"]) != (
                        soft_facts["play_width"], soft_facts["play_height"],
                        soft_facts["view_x"], soft_facts["view_y"]):
                failures.append(
                    f"{scene['name']} {renderer}: viewport or camera origin differs from Software"
                )
            metrics = compare_frames(
                soft_body,
                cand_body,
                width,
                height,
                soft_facts["play_width"],
                soft_facts["play_height"],
                soft_facts["view_x"],
                soft_facts["view_y"],
            )
            if renderer == "full-3d":
                metrics["mesh_pixels_outside_blend_rule"] = cand_facts["mesh_pixels"]
                print(f"{scene['name']} card scene: "
                      + ", ".join(f"{count} {kind}" for kind, count in cand_facts["card_scene"].items())
                      + f"; {cand_facts['mesh_pixels']} model pixels outside the blend rule")
            scene_record["renderers"][renderer] = metrics
            if args.write_baseline:
                # The counts are their own baseline; the thresholds still hold.
                row_failures = check_against_baseline(scene["name"], renderer, metrics, metrics)
                status = "RECORDED" if not row_failures else "FAIL"
            else:
                row_failures = check_against_baseline(
                    scene["name"], renderer, metrics, baseline_renderers.get(renderer)
                )
                status = "PASS" if not row_failures else "FAIL"
            print(format_metrics_line(scene["name"], renderer, cand_facts["backend"], metrics, status))
            failures.extend(row_failures)

        recorded["scenes"][scene["name"]] = scene_record

    if not args.scene and (scenes_640 < 6 or scenes_1024 < 1):
        failures.append(
            f"scene coverage too small: {scenes_640} at 640x480 (need >=6), "
            f"{scenes_1024} at 1024x768 (need >=1)"
        )

    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(recorded, indent=2) + "\n", encoding="utf-8")

    if args.write_baseline:
        if failures:
            for item in failures:
                print(f"FAIL: {item}", file=sys.stderr)
            return 1
        args.baseline.parent.mkdir(parents=True, exist_ok=True)
        args.baseline.write_text(json.dumps(recorded, indent=2) + "\n", encoding="utf-8")
        print(f"Wrote baseline to {args.baseline}")
        return 0

    if failures:
        for item in failures:
            print(f"FAIL: {item}", file=sys.stderr)
        return 1

    print(
        f"kingdoms-card-fidelity: PASS ({len(recorded['scenes'])} scenes: "
        f"{scenes_640} at 640x480, {scenes_1024} at 1024x768)"
    )
    return 0


def main(argv=None):
    """Parse arguments and run the Kingdoms card fidelity check."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("game", help="path to the open-annihilation executable")
    parser.add_argument("setup", help="path prefix of the shared skirmish order scripts")
    parser.add_argument(
        "--baseline",
        type=Path,
        default=DEFAULT_BASELINE,
        help="path to the stored baseline JSON (default: %(default)s)",
    )
    parser.add_argument(
        "--write-baseline",
        action="store_true",
        help="write freshly measured counts to --baseline",
    )
    parser.add_argument(
        "--report",
        type=Path,
        help="optional path to write the full JSON report of this run",
    )
    parser.add_argument(
        "--scene",
        action="append",
        default=[],
        help="run only the named scene (may be repeated)",
    )
    parser.add_argument(
        "--timeout",
        type=int,
        default=120,
        help="per-render timeout in seconds (default: %(default)s)",
    )
    return run_check(parser.parse_args(argv))


if __name__ == "__main__":
    sys.exit(main())
