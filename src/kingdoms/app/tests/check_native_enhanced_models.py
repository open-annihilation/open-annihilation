#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The enhanced Kingdoms models in a running battle.

OA_KINGDOMS_ENHANCED_MODELS names the graphics pack file. The pack is not in
this repository, and without it every part skips and says so. If a shared
installation names 0.1.0, the checks use the published 1.0.0 beside it.
--record always uses the file named. Each run has a player's folder of its
own, with the pack installed in its Graphics folder, with the pack there and
switched off, or without it.

- pictures: each unit of the pack stands in a seeded battle, drawn by
  Software, Hardware 2D and Full 3D in the default view and by Full 3D in one
  turned view. With the pack the game names it for the unit, each frame is the
  recorded one, Hardware 2D's is Software's, the parts the pack marks for the
  owner show the owner's colour in every view, and Full 3D's default view
  keeps to the limit below against Software. Switched off and not installed give the
  same frames, others than the pack's, and there the default view keeps to the
  card's blend rule against Software.
- match: one seeded skirmish builds a Sacred Fire and a Death Totem, lets the
  computer build its lodestone, shoots that lodestone down and destroys the
  fire. Its whole trace, the state and both random streams at every tick, is
  the same with the pack, with it switched off and without it.
- saved: a battle saved with the pack installed, the computer's lodestone
  begun in it, loads with that lodestone once the pack is gone.

Which pixels a renderer covers with a unit's model is read from two more
frames, drawn from copies of the pack that paint its every face black and
white: the pixels that differ between them are the model's. A scene outside
the limit all the same is listed in data/enhanced-models.json with its
figures, says so in each run, and fails when they grow.

Which pixels show the owner's colour is read from one more frame in each view,
drawn from a copy of the pack that marks no part of the model for its owner:
the pixels that differ are the owner's. A view that hides them all the same is
listed in data/enhanced-models.json, says so in each run, and fails once the
colour shows.

The frames are held as SHA-256 values in the same file, with the pack file they
were drawn from and whether a review has approved each one. A frame that waits
for approval passes as recorded, and every run says that it waits. --record
writes the frames and the figures of this run: a frame that changed waits for
approval again. --keep writes the frames, with the pack and without it, to look
at.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

from battle_steps import CARD_LADDER, UNSMOOTHED, beside_software, check, click, darien_steps, key

VARIABLE = "OA_KINGDOMS_ENHANCED_MODELS"
PACK = "kingdoms-enhanced-models"
RECORD = Path(__file__).resolve().parent / "data" / "enhanced-models.json"
SKIPPED = 77
TERRAIN = "Mud Fern Lakes"
SIZE = (640, 480)
FIELD = (512, 432)  # the part of the frame that shows the battlefield

# Each view: the renderer asked for, and the path it draws by on a machine
# with no graphics card. The recorded frames were drawn by these.
VIEWS = {
    "software": ("software", "software"),
    "hardware-2d": ("hardware-2d", "SDL software texture"),
    "full-3d": ("full-3d", "SDL software card executor"),
    "turned": ("full-3d", "CPU depth fallback"),
}
# A battle entered from the menu is drawn on the packed desktop by both.
MENU_PATHS = {"software": "packed desktop", "hardware-2d": "packed desktop"}
# Hardware 2D's frame is held to Software's, so it has no recorded one.
RECORDED_VIEWS = ("software", "full-3d", "turned")

# How the pack stands in the player's folder for a run.
ON, OFF, ABSENT = "with the pack", "with the pack switched off", "without the pack"
STATES = (ON, OFF, ABSENT)
SWITCHED_OFF = {f"open-annihilation.graphics-pack.{PACK}": 0}
# Copies of the pack with one colour on every face of the scene's model.
FLAT = {"painted black": 0, "painted white": 255}
# A copy of the pack that gives no part of the scene's model its owner's colour.
UNOWNED = "without its owner's colour"
# The fewest pixels of a frame that must show the owner's colour. The least any
# view of these models shows is 90, of the Death Totem turned.
OWNER_PIXELS = 50

DRAWN = re.compile(rf"^open-annihilation: graphics pack {PACK}: objects3d/([a-z0-9]+)\.3do: "
                   r"drawn from the pack's model, [1-9]\d* points$")
HELD = re.compile(r"^open-annihilation: graphics packs for (software|hardware-2d|full-3d): "
                  r"(\d+) models of \d+ bytes, ")

# The most Full 3D's default view may differ from Software where both cover a
# pixel with the pack's model, away from its outline: the largest difference
# of a channel, over all those pixels and at two shares of them. Software
# lights by the game's shade table and the card by a multiplier.
MEAN_LEVELS = 16
# One step of a channel in Software's 16-bit frame. Where smoke or fire lets
# less of the model through than this, Software may not show it at all.
CHANNEL_STEP = 8
SHARE_LEVELS = ((0.95, 32), (0.99, 48))

# With fixed starts the local monarch is slot 54 at cell 199,89. A lodestone
# stands only on a sacred site, and the nearest one is at 200,106.
MONARCH = 54
SACRED_SITE = (200, 106)
FIRE = dict(tick=1, slot=MONARCH, x=206, z=89, build="zonfire")
TOTEM = dict(tick=600, slot=MONARCH, x=196, z=92, build="ZONGLYPH")


def lodestone(player, computer, unit, slot, ticks=3000, granted=False):
    """A scene of the monarch's first order: a lodestone on the sacred site."""
    return dict(model=unit.lower(), sides=dict(player=player, computer=computer), unit=unit,
                slot=slot, ticks=ticks, granted=granted,
                moves=[dict(tick=1, slot=MONARCH, x=SACRED_SITE[0], z=SACRED_SITE[1], build=unit)])


def shrine(unit, slot):
    """A scene of the two shrines Zhon's monarch builds."""
    return dict(model=unit.lower(), sides=dict(player="zhon", computer="aramon"), unit=unit,
                slot=slot, ticks=3000, granted=False, moves=[FIRE, TOTEM])


# Each scene: the pack's model, the two sides, the monarch's orders, the
# unit's name and slot, and a tick by which it is finished. No monarch's menu
# has the divine lodestones, so a mutator grants them. The Heart of Thesh
# belongs to no side and no skirmish has one: it stands in chapter 38 of the
# Book of Darien, in view as the chapter opens.
SCENES = {
    "aramon-lodestone": lodestone("aramon", "taros", "ARALODE", 22),
    "taros-lodestone": lodestone("taros", "aramon", "tarlode", 123),
    "veruna-lodestone": lodestone("veruna", "aramon", "verlode", 22),
    "zhon-lodestone": lodestone("zhon", "aramon", "zonlode", 22),
    "aramon-divine-lodestone": lodestone("aramon", "taros", "ARAMANA", 22, 12000, True),
    "taros-divine-lodestone": lodestone("taros", "aramon", "TARMANA", 123, 9000, True),
    "veruna-divine-lodestone": lodestone("veruna", "aramon", "VERMANA", 22, 9000, True),
    "zhon-divine-lodestone": lodestone("zhon", "aramon", "ZONMANA", 22, 5000, True),
    "sacred-fire": shrine("zonfire", 22),
    "death-totem": shrine("ZONGLYPH", 79),
    "heart-of-thesh": dict(model="npcthesh", unit="NPCTHESH", slot=169, chapter=38),
}
MONARCHS = ("ARAKING", "TARNECRO", "VERMAGE", "ZONHUNT")
GRANTS = "enhanced-model-builders"

CONTROL = [{"kind": kind, "keycode": 1073742048, "scancode": 224} for kind in ("key_down", "key_up")]
LOAD = [[CONTROL[0], *key(108, 15), CONTROL[1]], key(13, 40)]
# Hold Alt and drag: the camera turns.
ALT = [{"kind": kind, "keycode": 1073742050, "scancode": 226} for kind in ("key_down", "key_up")]
TURN = [[{"kind": "pointer_move", "x": 200, "y": 200}], [ALT[0]], [{"kind": "button_down"}],
        [{"kind": "pointer_move", "x": 240, "y": 270}], [{"kind": "button_up"}], [ALT[1]]]
TURNED_BY = "Camera yaw 10 pitch 17.5"


def install(pack, user):
    """Unpack the pack where the game looks for a player's graphics packs."""
    folder = user / "Graphics" / PACK
    with zipfile.ZipFile(pack) as archive:
        for name in archive.namelist():
            if name.startswith("/") or ".." in Path(name).parts:
                sys.exit(f"{pack} holds the unsafe name {name}")
        archive.extractall(folder)
    manifest = (folder / "oagfx.yaml").read_text(encoding="utf-8")
    if not re.search(rf"^id:\s*{PACK}\s*$", manifest, re.M):
        sys.exit(f"{pack} is not the pack {PACK}")
    return folder


def entry_of(entries, model):
    """The place among a manifest's entries of the one that replaces a model."""
    own = [at for at, entry in enumerate(entries) if entry.startswith(f"  - original: objects3d/{model}.3do\n")]
    if len(own) != 1:
        sys.exit(f"the pack lists objects3d/{model}.3do {len(own)} times")
    return own[0]


def entries_of(manifest):
    """A manifest's text in parts: what comes before its entries, then each entry."""
    return re.split(r"(?m)^(?=  - original: )", manifest)


def has_owner_parts(pack, model):
    """Tell whether the pack marks a part of a model for its owner's colour."""
    with zipfile.ZipFile(pack) as archive:
        entries = entries_of(archive.read("oagfx.yaml").decode("utf-8"))
    return "owner-colour: true" in entries[entry_of(entries, model)]


def disown(folder, model):
    """Leave every part of one model in an installed pack its own picture's colours."""
    manifest = folder / "oagfx.yaml"
    entries = entries_of(manifest.read_text(encoding="utf-8"))
    own = entry_of(entries, model)
    entries[own] = re.sub(r"(?m)^\s*owner-colour: true\n", "", entries[own])
    manifest.write_text("".join(entries), encoding="utf-8")


def paint(folder, model, level):
    """Give every face of one model in an installed pack one grey, its owner's parts too."""
    disown(folder, model)
    picture = folder / "textures" / f"{model}.rgba"
    texels = bytearray(picture.read_bytes())
    for channel in range(3):
        texels[channel::4] = bytes([level]) * (len(texels) // 4)
    picture.write_bytes(texels)


def grant(user):
    """Install a mutator that puts the divine lodestones on every monarch's menu."""
    package = user / "Mutators" / GRANTS
    units = [scene["unit"] for scene in SCENES.values() if scene.get("granted")]
    for monarch in MONARCHS:
        menu = package / "files" / "canbuild" / monarch
        menu.mkdir(parents=True)
        for unit in units:
            (menu / f"{unit}.tdf").write_text("[Menu]\n{\nPriority=1;\n}\n", encoding="utf-8")
    (package / "oamut.yaml").write_text(
        f'oamut: 1\nid: {GRANTS}\nname: "Enhanced model builders"\nversion: "1.0"\n'
        'author:\n  name: "Open Annihilation"\ntags: ["gameplay"]\nworks-with: ["*"]\n'
        'layers: ["files"]\n', encoding="utf-8")
    (package / "mutator.lua").write_text(
        'function mutate(ctx)\n  return { files = { add = { "files" } } }\nend\n', encoding="utf-8")


class Homes:
    """Player's folders to copy for each run: one with the pack and one without it."""

    def __init__(self, pack):
        self.folder = Path(tempfile.mkdtemp(prefix="oa-enhanced-models-"))
        install(pack, self.folder / ON)
        (self.folder / ABSENT).mkdir()
        for state in (ON, ABSENT):
            grant(self.folder / state)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        shutil.rmtree(self.folder, ignore_errors=True)

    def new(self, state, model=None):
        """A fresh player's folder in the state named, one model of the pack changed as it says."""
        user = Path(tempfile.mkdtemp(prefix="run-", dir=self.folder))
        shutil.copytree(self.folder / (ABSENT if state == ABSENT else ON), user, dirs_exist_ok=True)
        if state in FLAT:
            paint(user / "Graphics" / PACK, model, FLAT[state])
        elif state == UNOWNED:
            disown(user / "Graphics" / PACK, model)
        return user


def named(notes, name):
    """The models the game said it drew from the pack. Any other line fails the run."""
    models = []
    for line in notes:
        found = DRAWN.match(line)
        if found:
            models.append(found[1])
        elif not HELD.match(line):
            sys.exit(f"{name}: the game said of the pack: {line}")
    return models


def pixels(picture):
    """The frame's pixels, without the PPM header."""
    return picture.split(b"\n", 3)[-1]


def differing(one, other):
    """The places, row by row, at which two frames of one size differ."""
    left, right = pixels(one), pixels(other)
    if len(left) != len(right):
        sys.exit("two frames of one scene have different sizes")
    return {at // 3 for at in range(0, len(left), 3) if left[at:at + 3] != right[at:at + 3]}


def covered(dark, light):
    """Where a model painted black and then white shows in a renderer's frames.

    Returns the places it shows at all, and those it shows plainly.
    """
    left, right = pixels(dark), pixels(light)
    faint = differing(dark, light)
    return faint, {place for place in faint
                   if max(abs(left[place * 3 + channel] - right[place * 3 + channel])
                          for channel in range(3)) >= CHANNEL_STEP}


def around(place):
    """A pixel's place and those of the pixels beside it on the battlefield."""
    row, column = divmod(place, SIZE[0])
    return [down * SIZE[0] + across
            for down in range(max(row - 1, 0), min(row + 2, FIELD[1]))
            for across in range(max(column - 1, 0), min(column + 2, FIELD[0]))]


def near_software(name, software, card, shown_by_software, shown_by_card):
    """Hold Full 3D's default view of the pack's model to Software's.

    Pixels covered by one alone are astray when they lie further than a pixel
    from the outline; the limit allows none. Returns what keeps the two from
    being compared, and the figures when they are outside the limit.
    """
    (faint_in_software, covered_by_software), (faint_in_card, covered_by_card) = (
        shown_by_software, shown_by_card)
    if not covered_by_software or not covered_by_card:
        return [f"{name}: the pack's model covers {len(covered_by_software)} pixels in Software "
                f"and {len(covered_by_card)} in Full 3D"], None
    # A pixel is at the outline when one beside it is covered and another is not.
    only_one = (covered_by_software - faint_in_card) | (covered_by_card - faint_in_software)
    astray = [place for place in only_one
              if len({beside in covered_by_software for beside in around(place)}) == 1]
    both = covered_by_software & covered_by_card
    left, right = pixels(software), pixels(card)
    gaps = sorted(max(abs(left[place * 3 + channel] - right[place * 3 + channel]) for channel in range(3))
                  for place in both if all(beside in both for beside in around(place)))
    if not gaps:
        return [f"{name}: the pack's model has no pixel inside its outline"], None
    figures = dict(astray=len(astray), mean=round(sum(gaps) / len(gaps), 1))
    figures.update({f"{share:.0%}": gaps[min(int(share * len(gaps)), len(gaps) - 1)]
                    for share, _ in SHARE_LEVELS})
    limits = dict(astray=0, mean=MEAN_LEVELS, **{f"{share:.0%}": level for share, level in SHARE_LEVELS})
    outside = any(figures[what] > limits[what] for what in limits)
    print(f"{name}: Software covers {len(covered_by_software)} pixels and Full 3D "
          f"{len(covered_by_card)}, {len(only_one)} of them covered by one alone, {len(astray)} astray" +
          (f" at {min(astray) % SIZE[0]},{min(astray) // SIZE[0]}" if astray else "") + "; "
          f"inside the outline {len(gaps)} pixels differ by " +
          ", ".join(f"{what} {figures[what]} of {limits[what]}" for what in limits if what != "astray") +
          (" levels: OUTSIDE THE LIMIT" if outside else " levels: within the limit"))
    return [], figures if outside else None


def skirmish(game, renderer, ticks):
    """One seeded skirmish on the scenes' map, run for a count of ticks."""
    return [game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute",
            f"--renderer={renderer}", "--seed", "7", "--terrain", TERRAIN,
            "--resolution", f"{SIZE[0]}x{SIZE[1]}", "--match-ticks", str(ticks)]


def save_chapter(args, scene, folder):
    """Open a chapter as a player who has reached it, and save it. Returns the file."""
    folder.mkdir()
    steps = [*darien_steps(), key(13, 40), *[None] * 30, key(1073741882, 58), click(424, 204),
             key(102, 9), key(13, 40), key(27, 41), None, None, [{"kind": "pointer_move", "x": 300, "y": 300}]]
    inputs = folder / "events.json"
    inputs.write_text(json.dumps(dict(steps=[dict(frame=frame, events=events)
                                             for frame, events in enumerate(steps, 1)
                                             if events])), encoding="utf-8")
    result = subprocess.run(
        [args.chapters, "--chapter", "book of darien.tdf", str(scene["chapter"]), inputs, "live", "-",
         "--skip-intro", "--mute"], cwd=folder, capture_output=True, timeout=args.timeout, check=False,
        env=dict(os.environ, HOME=os.fspath(folder), CFFIXED_USER_HOME=os.fspath(folder),
                 SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"))
    report = result.stdout.decode("cp1252", errors="replace")
    found = re.search(r"^Saved chapter to (.+)$", report, re.M)
    if result.returncode or not found or not Path(found[1].strip()).is_file():
        sys.exit(f"chapter {scene['chapter']} was not saved\n{report}\n{result.stderr!r}")
    return Path(found[1].strip())


def draw(args, homes, title, view, state, saved_chapter):
    """Draw one scene in one view and one state of the pack. Returns the frame and the game's notes."""
    scene = SCENES[title]
    renderer, path = VIEWS[view]
    slot, unit = scene["slot"], scene["unit"]
    user = homes.new(state, scene["model"])
    facts, without, notes, frames = [], [], [], []
    extra = ["--user-folder", user]
    steps, display = [None], None
    turned = view == "turned"
    if saved_chapter:
        command = [args.game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute",
                   f"--renderer={renderer}", "--seed", "7"]
        folder = user / "Saves" / saved_chapter.parent.name
        folder.mkdir(parents=True)
        shutil.copy(saved_chapter, folder)
        # A profile opens on its first chapter; the saved one is loaded from there.
        # The second Enter starts the loaded chapter, which waits under its aims.
        steps = [*darien_steps(), key(13, 40), *[None] * 4, *LOAD, key(13, 40), *[None] * 4,
                 *(TURN if turned else [None] * len(TURN)), None, None]
        facts += ["Restored chapter at tick ", f"LIVE slot {slot} {unit} "]
        path = MENU_PATHS.get(view, path)
    else:
        ticks = scene["ticks"]
        command = skirmish(args.game, renderer, ticks)
        display = dict(random_start_locations=False, sides=scene["sides"], view_unit=slot,
                       moves=scene["moves"])
        if turned:
            display["steps"] = [dict(frame=ticks - 20 + at, events=events)
                                for at, events in enumerate(TURN)]
        if scene["granted"]:
            extra += ["--mutator", GRANTS]
        facts += [f"Ticks run: {ticks} of {ticks}.", f"FINAL slot {slot} {unit} ",
                  f"Viewing seat 0, slot {slot}, build remaining 0.", f"Model slot {slot} at "]
    if turned:
        facts += [TURNED_BY, "Turned view: "]
        without.append("Left out of the turned view")
    elif view == "full-3d" and state in (OFF, ABSENT) and not saved_chapter:
        # The card's frame of the game's own model is held to Software's by the game itself.
        command.append("--check-renderer-ladder")
        facts.append(CARD_LADDER)
    facts.append(f"Renderer: {renderer} ({path})")
    check(command, f"{title} {view} {state}", steps, None, *facts, display=display, snapshot=True,
          size=SIZE, timeout=args.timeout, pictures=frames, without=without, extra=extra, notes=notes,
          preferences={**UNSMOOTHED, **(SWITCHED_OFF if state == OFF else {})})
    shutil.rmtree(user, ignore_errors=True)
    return frames[0], notes


def owner_failures(title, drawn, hidden):
    """Require the owner's colour in every view of a model that has parts for it.

    `hidden` names the views known to hide it.
    """
    failures, counts = [], {}
    for view in VIEWS:
        counts[view] = len(differing(drawn[title, view, ON][0], drawn[title, view, UNOWNED][0]))
        shows = counts[view] >= OWNER_PIXELS
        if not shows and view not in hidden:
            failures.append(f"{title} {view}: {counts[view]} pixels show the owner's colour, "
                            f"fewer than {OWNER_PIXELS}")
        if shows and view in hidden:
            failures.append(f"{title} {view}: the owner's colour shows now: take the view out of the record")
    print(f"{title}: pixels that show the owner's colour: " +
          ", ".join(f"{view} {count}" + (" (HIDDEN, a known fault)" if view in hidden else "")
                    for view, count in counts.items()))
    return failures


def scene_failures(args, title, drawn, record):
    """Hold one scene's frames to every rule.

    Returns what is wrong, the frames to record, and the figures of a scene
    whose colours are outside the limit.
    """
    model = SCENES[title]["model"]
    failures = []
    frames = {}
    for view, (_, path) in VIEWS.items():
        name = f"{title} {view}"
        (packed, notes), (off, off_notes), (own, own_notes) = (drawn[title, view, state] for state in STATES)
        models = named(notes, name)
        if model not in models:
            failures.append(f"{name}: the game did not name the pack for objects3d/{model}.3do")
        for state, said in ((OFF, off_notes), (ABSENT, own_notes)):
            if named(said, f"{name} {state}"):
                failures.append(f"{name}: {state} the game named the pack: {said}")
        apart = len(differing(off, own))
        if off != own:
            failures.append(f"{name}: the frames with the pack switched off and without it differ at "
                            f"{apart} pixels")
        changed = differing(packed, own)
        if not changed:
            failures.append(f"{name}: the frame with the pack is the frame without it")
        if args.keep:
            args.keep.mkdir(parents=True, exist_ok=True)
            (args.keep / f"{title}-{view}-with-the-pack.ppm").write_bytes(packed)
            (args.keep / f"{title}-{view}-without-the-pack.ppm").write_bytes(own)
        state = "equal to Software's"
        digest = hashlib.sha256(packed).hexdigest()
        if view in RECORDED_VIEWS:
            known = record["frames"].get(title, {}).get(view, {})
            same = (known.get("drawn_by"), known.get("sha256")) == (path, digest)
            frames[view] = dict(drawn_by=path, sha256=digest, approved=same and known["approved"])
            state = "approved" if frames[view]["approved"] else "as recorded, WAITS FOR APPROVAL"
            if not same and not args.record:
                state = "not the recorded one"
                failures.append(f"{name}: frame {digest} by {path} is not the recorded {known}")
        elif packed != drawn[title, "software", ON][0]:
            state = "not Software's"
            failures.append(f"{name}: {len(differing(packed, drawn[title, 'software', ON][0]))} pixels "
                            "differ from Software's")
        print(f"{name}: pack {PACK} named for {', '.join(models) or 'no model'}; {len(changed)} pixels "
              f"differ from the game's own model, {apart} between switched off and not installed; "
              f"frame {digest[:16]} {state}")
    shown = {view: covered(*(drawn[title, view, state][0] for state in FLAT))
             for view in ("software", "full-3d")}
    wrong, outside = near_software(
        title, drawn[title, "software", ON][0], drawn[title, "full-3d", ON][0], shown["software"],
        shown["full-3d"])
    failures += wrong
    if (title, "software", UNOWNED) in drawn:
        failures += owner_failures(title, drawn, record["owner_colour_hidden"].get(title, []))
    known = record["outside_the_limit"].get(title)
    if not args.record:
        if outside and (known is None or any(outside[what] > known[what] for what in outside)):
            failures.append(f"{title}: Full 3D is further from Software than the limit and than recorded: "
                            f"{outside}, recorded {known}")
        if known is not None and not outside:
            failures.append(f"{title}: Full 3D is within the limit now: take its figures out of the record")
    if "chapter" in SCENES[title]:
        # The game holds no loaded battle's frames to each other itself.
        beside_software(f"{title} full-3d {ABSENT}", drawn[title, "full-3d", ABSENT][0],
                        drawn[title, "software", ABSENT][0])
    return failures, frames, outside


def pictures(args, homes, record):
    """Each unit of the pack in every renderer, with the pack on, off and not installed."""
    titles = args.scene or list(SCENES)
    chapters = {title: save_chapter(args, SCENES[title], homes.folder / f"{title} chapter")
                for title in titles if "chapter" in SCENES[title]}
    runs = [(title, view, state) for title in titles for view in VIEWS for state in STATES]
    runs += [(title, view, state) for title in titles for view in ("software", "full-3d") for state in FLAT]
    runs += [(title, view, UNOWNED) for title in titles for view in VIEWS
             if has_owner_parts(args.pack, SCENES[title]["model"])]
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        drawn = dict(zip(runs, pool.map(lambda run: draw(args, homes, *run, chapters.get(run[0])), runs)))
    failures, frames = [], {}
    for title in titles:
        wrong, frames[title], outside = scene_failures(args, title, drawn, record)
        failures += wrong
        if args.record:
            record["outside_the_limit"].pop(title, None)
            if outside:
                record["outside_the_limit"][title] = outside
    return failures, frames


# The match: Zhon against Taros. The monarch raises a Sacred Fire and a Death
# Totem, the computer its lodestone (slot 296, whole by tick 1200). From tick
# 2500 the monarch flies there and shoots the lodestone down: it is damaged at
# tick 3600 and gone by tick 3900. The fire destroys itself after tick 3700.
MATCH_SIDES = dict(player="zhon", computer="taros")
RAID = dict(tick=2500, slot=MONARCH, target=296)
END = dict(tick=3700, slot=22, self_destruct=True)
MATCH_TICKS = 4200
DAMAGED_AT = 3600
LODESTONE_HEALTH = 5680

# Each run of the match: the ticks it plays, the renderer, and the pack's state.
MATCH_RUNS = [(DAMAGED_AT, "full-3d", state) for state in STATES]
MATCH_RUNS += [(MATCH_TICKS, "full-3d", state) for state in STATES]
MATCH_RUNS += [(MATCH_TICKS, "software", state) for state in (ON, ABSENT)]


def play(args, homes, ticks, renderer, state):
    """Play the match to a tick. Returns its report, its whole trace and the game's notes."""
    moves = [FIRE, TOTEM, RAID]
    if ticks == DAMAGED_AT:
        # The computer's lodestone is in view, as its owner sees it.
        slot = 296
        facts = ["Order after tick 2500: ATTACK slot 54 AirToGroundHover target slot 296",
                 "FINAL slot 22 zonfire ", "FINAL slot 144 ZONGLYPH ", "FINAL slot 296 tarlode "]
        without = []
    else:
        slot = 144
        moves = [*moves, END]
        facts = ["Order after tick 3700: SelfDestruct slot 22", "FINAL slot 144 ZONGLYPH "]
        without = ["FINAL slot 22 ", "FINAL slot 296 "]
    user, notes = homes.new(state), []
    trace = user / "match.oat"
    display = dict(random_start_locations=False, sides=MATCH_SIDES, view_unit=slot, moves=moves)
    report = check(skirmish(args.game, renderer, ticks), f"match to tick {ticks} in {renderer} {state}",
                   [None], None, f"Ticks run: {ticks} of {ticks}.", *facts, display=display, snapshot=True,
                   size=SIZE, timeout=args.timeout, without=without, notes=notes,
                   preferences=SWITCHED_OFF if state == OFF else None,
                   extra=["--user-folder", user, "--trace-digest", trace])
    return report, trace.read_bytes(), notes


def match(args, homes, _record):
    """One skirmish that builds, damages and destroys replaced units, in each state of the pack."""
    failures = []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        played = dict(zip(MATCH_RUNS, pool.map(lambda run: play(args, homes, *run), MATCH_RUNS)))
    health = int(re.search(r"^FINAL slot 296 tarlode .* health (\d+)$",
                           played[DAMAGED_AT, "full-3d", ON][0], re.M)[1])
    if not 0 < health < LODESTONE_HEALTH:
        failures.append(f"the lodestone's health at tick {DAMAGED_AT} is {health}: it is not damaged")
    for (ticks, renderer, state), (_, trace, notes) in played.items():
        name = f"match to tick {ticks} in {renderer} {state}"
        models = named(notes, name)
        if state != ON and models:
            failures.append(f"{name}: the game named the pack: {notes}")
        shown = "tarlode" if ticks == DAMAGED_AT else "zonglyph"
        if state == ON and shown not in models:
            failures.append(f"{name}: the game did not name the pack for objects3d/{shown}.3do")
        if trace != played[ticks, "full-3d", ABSENT][1]:
            failures.append(f"{name}: the trace is not that of the match without the pack")
        print(f"{name}: trace {hashlib.sha256(trace).hexdigest()[:16]} of {len(trace)} bytes, "
              f"pack named for {', '.join(models) or 'no model'}")
    print(f"the match: the lodestone at health {health} of {LODESTONE_HEALTH} at tick {DAMAGED_AT}, then "
          f"fire and lodestone gone and the totem standing at tick {MATCH_TICKS}")
    return failures, None


def saved(args, homes, _record):
    """A battle saved with the pack installed loads without it."""
    # The skirmish screen's fixed starts, then Play: Aramon on the first map,
    # where the computer's lodestone (slot 172) is begun before tick 300.
    start = [None, click(121, 298), click(564, 137), click(563, 432), None]
    save = [[CONTROL[0], *key(115, 22), CONTROL[1]], key(102, 9), key(13, 40)]
    user = homes.new(ON)

    def menu_battle(name, steps, notes, *facts, **more):
        command = [args.game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute",
                   "--renderer=full-3d", "--seed", "7"]
        return check(command, name, steps, None, *facts, snapshot=True, size=SIZE,
                     timeout=args.timeout, notes=notes, extra=["--user-folder", user], **more)

    begun = "Construction slot 172 tarlode "
    notes = []
    kept = menu_battle("save with the pack", [*start, *[None] * 200, *save, None], notes,
                       begun, "OA screen savegame", "Saved battle to ")
    named(notes, "save with the pack")
    path = Path(re.search(r"^Saved battle to (.+)$", kept, re.M)[1].strip())
    if not path.is_file() or user not in path.parents:
        sys.exit(f"the saved battle {path} is not in the player's folder\n{kept}")
    shutil.rmtree(user / "Graphics")
    # The loaded battle holds the lodestone the saved one had begun.
    notes = []
    back = menu_battle("load without the pack", [*start, *LOAD, *[None] * 4], notes,
                       "OA screen loadgame", without=[begun],
                       ordered=["Restored chapter at tick ", "LIVE slot 172 tarlode "])
    if named(notes, "load without the pack"):
        sys.exit(f"the pack is gone and the game named it: {notes}")
    tick = re.search(r"^Restored chapter at tick (\d+)\.$", back, re.M)[1]
    health = re.search(r"^LIVE slot 172 tarlode .* health (\d+)$", back, re.M)[1]
    print(f"saved: {path.name} of {path.stat().st_size} bytes, saved with pack {PACK} installed; "
          f"restored at tick {tick} without the pack, the lodestone at health {health}")
    return [], None


PARTS = {"pictures": pictures, "match": match, "saved": saved}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("part", choices=sorted(PARTS))
    parser.add_argument("game", help="path to the open-annihilation executable")
    parser.add_argument("--chapters", help="path to the program that opens a campaign chapter for a "
                        "player who has reached it, for the scenes set in one")
    parser.add_argument("--scene", action="append", default=[], choices=sorted(SCENES),
                        help="draw only the named scene")
    parser.add_argument("--jobs", type=int, default=4, help="runs of the game at once")
    parser.add_argument("--keep", type=Path, help="a folder to write each frame into, for review")
    parser.add_argument("--record", action="store_true",
                        help="record the frames of this run, for a review to approve")
    parser.add_argument("--timeout", type=int, default=240, help="seconds allowed for each run")
    args = parser.parse_args(argv)
    pack = os.environ.get(VARIABLE, "")
    if not pack:
        print(f"skipped the enhanced Kingdoms models: {VARIABLE} names no graphics pack")
        return SKIPPED
    args.pack = Path(pack)
    if not args.record and args.pack.name == f"{PACK}-0.1.0.oagfx":
        published = args.pack.with_name(f"{PACK}-1.0.0.oagfx")
        if published.is_file():
            args.pack = published
    if not args.pack.is_file():
        sys.exit(f"{VARIABLE} names {pack}, which is not a file")
    if args.part == "pictures" and not args.chapters and any(
            "chapter" in SCENES[title] for title in args.scene or SCENES):
        parser.error("a scene set in a campaign chapter needs --chapters")
    record = json.loads(RECORD.read_text(encoding="utf-8"))
    digest = hashlib.sha256(args.pack.read_bytes()).hexdigest()
    print(f"pack {args.pack}: SHA-256 {digest}")
    if not (args.record and args.part == "pictures") and digest != record["pack"]["sha256"]:
        sys.exit(f"expected the pack with SHA-256 {record['pack']['sha256']}")
    with Homes(args.pack) as homes:
        failures, drawn = PARTS[args.part](args, homes, record)
    if args.record and drawn is not None and not failures:
        record["pack"]["sha256"] = digest
        record["frames"].update(drawn)
        RECORD.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
        print(f"recorded {sum(map(len, drawn.values()))} frames in {RECORD}")
    for failure in failures:
        print(f"FAILED: {failure}")
    if failures:
        return 1
    if drawn is None:
        print(f"enhanced Kingdoms models, {args.part}: passed")
        return 0
    waiting = [f"{title} {view}" for title, views in drawn.items()
               for view, frame in views.items() if not frame["approved"]]
    print(f"enhanced Kingdoms models, {args.part}: {sum(map(len, drawn.values()))} frames as recorded; " +
          (f"these wait for approval: {', '.join(waiting)}" if waiting else "a review has approved them all"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
