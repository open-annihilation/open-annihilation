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
from pathlib import Path
import re
import struct
import tempfile

import native_check
from native_offline import Failure
from native_sides import extract, mount_order, section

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
            raise Failure(f"{name} has {frames} frames")
        records = entry_at + GAF_ENTRY.size
        source_record = GAF_FRAME_RECORD.unpack_from(data, records + GAF_FRAME_RECORD.size * source)
        GAF_FRAME_RECORD.pack_into(data, records + GAF_FRAME_RECORD.size * frame, *source_record)
        return bytes(data)
    raise Failure(f"the skirmish art has no {name}")


def check_folder(native, game_dir, workdir, name, mod_dir):
    """Runs --check-skirmish-sides over `mod_dir`; its line must be the expected one."""
    result = native_check.play(native, game_dir, workdir, name, "--check-skirmish-sides",
                               mod_dir=mod_dir, status=None, timeout=RUN_TIMEOUT)
    output = result.stdout + result.stderr
    line = next((text for text in output.splitlines()
                 if text.startswith("skirmish sides check:")), "")
    if result.returncode != 0 or not line.startswith(EXPECTED[name]):
        raise Failure(f"{name}: exit {result.returncode}, wanted \"{EXPECTED[name]}\", "
                      f"got \"{line}\"\n{output[-2000:]}")
    print(f"{name}: {line}")


def main():
    args = native_check.arguments(__doc__, oa_tool={"type": Path, "required": True, "help": "oa-tool"})
    native = args.native
    game_dir = args.game_dir
    with tempfile.TemporaryDirectory(prefix="native-side-art-", dir=args.scratch_root) as scratch_text:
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
        for name, folder in folders.items():
            check_folder(native, game_dir, scratch, name, folder)
    print("side art check: the Side button offers the sides its art has pictures of")


if __name__ == "__main__":
    native_check.run(main, "side art")
