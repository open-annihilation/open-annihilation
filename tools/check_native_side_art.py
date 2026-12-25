#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that the skirmish Side button offers the sides its art has a picture of.

Two scratch mod folders over the installation, with no profile, each hold a
SIDEDATA of five sides: the installation's SIDE0 and SIDE1, then SIDE0's
section under three other names as SIDE2 to SIDE4.

- The first keeps the installation's skirmish art, whose SIDEx frames past
  CORE are WATCH and two bare faces: the Side button offers ARM and CORE
  alone, as 3.1c's does.
- The second also holds anims/SKIRMISH.GAF, the installation's with SIDEx's
  fourth frame drawn as its third, a picture over the face that stands for
  SIDE3's own and differs from ARM's and CORE's: the button offers ARM, CORE
  and SIDE3, and not SIDE2 (the WATCH frame) or SIDE4 (a bare face).

Each folder runs --check-skirmish-sides, which clicks the button through
every side it offers and checks the face each shows.
"""
import argparse
import os
from pathlib import Path
import re
import shlex
import struct
import subprocess
import sys
import tempfile
import native_offline

# A command that starts the executable under test, such as the compatibility
# layer a cross build runs its tests through; empty runs it directly.
RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))
# The heads of the sections SIDE0's keys and sections follow.
COPIED_SIDES = ("[SIDE2]\n{\nname=THIRD;\n",
                "[SIDE3]\n{\nname=FOURTH;\n",
                "[SIDE4]\n{\nname=FIFTH;\n")
# The GAF header (version, entries, reserved) and an entry's frame record.
GAF_HEADER = struct.Struct("<III")
GAF_ENTRY = struct.Struct("<HHI32s")
GAF_FRAME_RECORD = struct.Struct("<II")
# The SIDEx frame given a picture in the second folder, and the frame whose
# picture it is given.
PICTURED_SIDE = 3
PICTURE_SOURCE = 2
# What each folder's check must print.
EXPECTED = {
    "bare": "skirmish sides check: 2 sides, 2 by art",
    "pictured": "skirmish sides check: 3 sides, 3 by art",
}
RUN_TIMEOUT = 300


class ArtFailure(Exception):
    """A folder's Side button offered other sides than its art has pictures of."""


def extract(oa_tool, game_dir, archives, entry, output):
    """Writes an installation file, read in the game's mount order, to `output`."""
    result = subprocess.run([*RUNNER, str(oa_tool), "asset-extract", str(game_dir), entry,
                             str(output), *map(str, archives)],
                            check=False, capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        raise ArtFailure(f"cannot read {entry}: {result.stdout}{result.stderr}")
    return output.read_bytes()


def mount_order(game_dir):
    """The installation's archives, the first to mount first."""
    files = sorted((path for path in game_dir.iterdir() if path.is_file()),
                   key=lambda path: path.name.lower())
    groups = ([path for path in files if path.name.lower() == "rev31.gp3"],
              [path for path in files if path.suffix.lower() == ".ccx"],
              [path for path in files if path.suffix.lower() == ".ufo"],
              [path for path in files if path.suffix.lower() == ".hpi"])
    return [path for group in groups for path in group]


def section(text, name):
    """The start and end of the top-level section `name` of a TDF text."""
    header = re.search(rf"\[\s*{name}\s*\]", text, flags=re.I)
    if header is None:
        raise ArtFailure(f"SIDEDATA has no [{name}]")
    depth = 0
    for index in range(text.index("{", header.end()), len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return header.start(), index + 1
    raise ArtFailure(f"SIDEDATA's [{name}] is not closed")


def five_sides(sidedata):
    """SIDEDATA with SIDE0's section copied under other names as SIDE2 to SIDE4."""
    start, end = section(sidedata, "SIDE0")
    body = sidedata[start:end]
    body = body[body.index("{") + 1:]
    body = re.sub(r"\bname\s*=\s*[^;]*;", "", body, count=1, flags=re.I)
    return sidedata.rstrip() + "\n" + "".join(head + body + "\n" for head in COPIED_SIDES)


def picture_frame(gaf, name, frame, source):
    """The GAF bytes with entry `name`'s frame `frame` drawn as its frame `source`."""
    data = bytearray(gaf)
    _, entries, _ = GAF_HEADER.unpack_from(data, 0)
    for index in range(entries):
        entry_at = struct.unpack_from("<I", data, GAF_HEADER.size + 4 * index)[0]
        frames, _, _, raw_name = GAF_ENTRY.unpack_from(data, entry_at)
        if raw_name.split(b"\0")[0].decode("latin-1").lower() != name.lower():
            continue
        if frames <= max(frame, source):
            raise ArtFailure(f"{name} has {frames} frames")
        records = entry_at + GAF_ENTRY.size
        source_record = GAF_FRAME_RECORD.unpack_from(data, records + GAF_FRAME_RECORD.size * source)
        GAF_FRAME_RECORD.pack_into(data, records + GAF_FRAME_RECORD.size * frame, *source_record)
        return bytes(data)
    raise ArtFailure(f"the skirmish art has no {name}")


def check_folder(native, game_dir, workdir, name, mod_dir):
    """Runs --check-skirmish-sides over `mod_dir`; its line must be the expected one."""
    preferences = workdir / f"{name}.conf"
    command = [*RUNNER, str(native), "--game-dir", str(game_dir), "--skip-intro", "--mute",
               "--check-skirmish-sides", "--mod-dir", str(mod_dir),
               "--preferences-file", str(preferences)]
    environment = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                       SDL_RENDER_DRIVER="software")
    result = subprocess.run(command, cwd=workdir, env=environment, timeout=RUN_TIMEOUT,
                            check=False, capture_output=True, text=True, errors="replace")
    output = result.stdout + result.stderr
    line = next((text for text in output.splitlines()
                 if text.startswith("skirmish sides check:")), "")
    if result.returncode != 0 or not line.startswith(EXPECTED[name]):
        raise ArtFailure(f"{name}: exit {result.returncode}, wanted \"{EXPECTED[name]}\", "
                         f"got \"{line}\"\n{output[-2000:]}")
    print(f"{name}: {line}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", type=Path, required=True, help="open-annihilation")
    parser.add_argument("--oa-tool", type=Path, required=True, help="oa-tool")
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--scratch-root", type=Path, required=True)
    args = parser.parse_args()
    native = args.native.resolve()
    game_dir = args.game_dir.resolve()
    args.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="native-side-art-",
                                     dir=args.scratch_root) as scratch_text:
        scratch = Path(scratch_text)
        archives = mount_order(game_dir)
        sidedata = extract(args.oa_tool, game_dir, archives, "gamedata/sidedata.tdf",
                           scratch / "sidedata.tdf").decode("latin-1")
        gaf = extract(args.oa_tool, game_dir, archives, "anims/skirmish.gaf",
                      scratch / "skirmish.gaf")
        folders = {"bare": scratch / "bare", "pictured": scratch / "pictured"}
        for folder in folders.values():
            (folder / "gamedata").mkdir(parents=True)
            (folder / "gamedata" / "SIDEDATA.TDF").write_text(
                five_sides(sidedata), encoding="latin-1", newline="")
        (folders["pictured"] / "anims").mkdir()
        (folders["pictured"] / "anims" / "SKIRMISH.GAF").write_bytes(
            picture_frame(gaf, "SIDEx", PICTURED_SIDE, PICTURE_SOURCE))
        try:
            for name, folder in folders.items():
                check_folder(native, game_dir, scratch, name, folder)
        except ArtFailure as failure:
            print(f"FAIL {failure}")
            return 1
    print("side art check: the Side button offers the sides its art has pictures of")
    return 0


if __name__ == "__main__":
    sys.exit(main())
