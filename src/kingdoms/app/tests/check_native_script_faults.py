#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""No unit script of a mod ends a Kingdoms battle or holds it up.

Each battle plays with a mod whose ARAKING script runs added words, first when the unit is
placed and once more after a short sleep, or in place of every one of its functions. In one
more battle the file is not a script at all, so ARAKING plays without one. In the last the
mod has no model for ARAKING, whose own script then names pieces it does not have.
"""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

from check_native_mod_unit import extract, native_offline

TICKS = 150
WORD = 0xFFFFFFFF
PUSH, PUSH_STATIC, POP, ADD, DIVIDE = 0x10021001, 0x10021004, 0x10024000, 0x10031000, 0x10034000
LOCAL, POP_LOCAL = 0x10022000, 0x10023002
SLEEP, JUMP, RETURN = 0x10013000, 0x10064000, 0x10065000
START, CALL = 0x10061000, 0x10062000
GET, SET = 0x10043000, 0x10082000
EMIT, EXPLODE, SOUND, MISSION = 0x1000F000, 0x10071000, 0x10072000, 0x10073000
ATTACH, DROP, SHADOW, CARRIES = 0x10083000, 0x10084000, 0x10009000, 0x10044000
NUMBERS = (0, 1, -1, 5000, 0x7FFFFFFF, -0x80000000)

# The contents of a file no script can be read from.
NO_SCRIPT = b"not a script"
OBJECT = re.compile(rb"(?im)^(\s*objectname\s*=)[^;\r\n]*;")


def push(*values):
    """Words that put the values on the stack."""
    return [word for value in values for word in (PUSH, value & WORD)]


def values():
    """Every unit value read and written with numbers no installed script gives."""
    words = []
    for number in NUMBERS:
        for selector in (*range(-1, 60), 0x7FFFFFFF):
            words += [*push(selector, number, number, number, number), GET, POP]
        for selector in range(60):
            words += [*push(selector, number), SET]
        words += [*push(number), CARRIES, POP]
    return words


def effects():
    """Effects and flying pieces of every kind, on the first piece and on one past the last."""
    words = []
    for piece in (0, 9999):
        for kind in (*range(-1, 24), *range(255, 280), 0x7FFFFFFF):
            words += [*push(kind), EMIT, piece]
        for flags in (0, *(1 << bit for bit in range(32)), -1):
            words += [*push(flags), EXPLODE, piece]
    return words


def passengers():
    """Units picked up and dropped: itself, other units, empty slots and no slot at all."""
    words = []
    for slot in (*range(-1, 12), 0x7FFFFFFF):
        for piece in (-1, 0, 9999):
            for mode in (0, 1, -1):
                words += [*push(slot, piece, mode), ATTACH]
        words += [*push(slot), DROP]
    return words


# The words each battle's script runs. None in place of a target stands for the first of them.
CASES = {
    "passengers": passengers(),
    "shadow": [SHADOW, 9999],
    "sound": [*push(0), SOUND, 9999, POP],
    "values": values(),
    "effects": effects(),
    "pieces": [LOCAL, *push(9999), POP_LOCAL, 0],
    "scripts": [START, 9999, 0],
    "endless": [JUMP, None],
    "divide": [*push(1, 0), DIVIDE],
    "underflow": [ADD],
    "overflow": [PUSH, 1, JUMP, None],
    "static": [PUSH_STATIC, 60000],
    "arguments": [START, 0, 30],
    "mission": [MISSION, 0, 0],
}


def changed_script(script, added, everywhere):
    """The script with words added after its code, run by Create or by every function."""
    head = list(struct.unpack_from("<13I", script))
    functions, pieces, length, code_at = head[1], head[2], head[3], head[9]
    entries, names, piece_names, strings, string_count = *head[6:9], head[11], head[12]
    end = code_at + 4 * length
    table = [struct.unpack_from("<I", script, entries + 4 * at)[0] for at in range(functions)]
    labels = []
    for at in range(functions):
        start = struct.unpack_from("<I", script, names + 4 * at)[0]
        labels.append(script[start:script.index(b"\0", start)])
    create = labels.index(b"Create")

    def placed(at):
        return [length + at if word is None else word for word in added]

    words = placed(0)
    if everywhere:
        table = [length] * functions
        words += [RETURN]
    else:
        words += [*push(400), SLEEP]
        words += [*placed(len(words)), JUMP, table[create]]
        table[create] = length
    grown = 4 * len(words)
    rest = bytearray(script[end:])
    struct.pack_into(f"<{functions}I", rest, entries - end, *table)
    for base, count in ((names, functions), (piece_names, pieces), (strings, string_count)):
        for at in range(count):
            place = base - end + 4 * at
            struct.pack_into("<I", rest, place, struct.unpack_from("<I", rest, place)[0] + grown)
    head[3] += len(words)
    for field in (6, 7, 8, 10, 11):
        head[field] += grown
    return (struct.pack("<13I", *head) + script[52:end] + struct.pack(f"<{len(words)}I", *words)
            + bytes(rest))


def battle(game, files):
    """Plays one battle with a mod's files and returns what is wrong with it, or nothing."""
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-script-") as folder:
        root = Path(folder)
        for name, contents in files.items():
            path = root / "mod" / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(contents)
        try:
            result = subprocess.run(
                [game, "--game", "kingdoms", "--mod-dir", str(root / "mod"), "--terrain",
                 "Abnar's Terrace", "--match-ticks", str(TICKS), "--seed", "7", "--headless-check",
                 "--skip-intro", "--mute", "--preferences-file",
                 native_offline.ensure(root / "preferences.conf")],
                env=dict(os.environ, HOME=folder, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                         SDL_RENDER_DRIVER="software"),
                capture_output=True, encoding="cp1252", errors="replace", timeout=240, check=False)
        except subprocess.TimeoutExpired:
            return "the battle was held up"
    played = f"Ticks run: {TICKS} of {TICKS}." in result.stdout
    if result.returncode or "not implemented" in result.stderr or not played:
        return f"exit {result.returncode}\n{result.stdout[-1500:]}\n{result.stderr[-1500:]}"
    return ""


def main():
    """Plays every case both ways."""
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_script_faults.py OA-TOOL GAME")
    tool, game = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-script-") as folder:
        stock = {}
        for name in ("scripts/ARAKING.cob", "units/ARAKING.fbi"):
            path = Path(folder) / Path(name).name
            extract(tool, Path(os.environ["OA_KINGDOMS_GAME_DIR"]), name, path)
            stock[name] = path.read_bytes()
    script, unit = stock.values()
    modelless, count = OBJECT.subn(rb"\g<1>NOMODEL;", unit, count=1)
    if count != 1:
        sys.exit("ARAKING.fbi names no model")
    runs = {"no script": {"scripts/ARAKING.cob": NO_SCRIPT},
            "no model": {"units/ARAKING.fbi": modelless}}
    for name, words in CASES.items():
        for where in ("Create", "every function"):
            changed = changed_script(script, words, where != "Create")
            runs[f"{name} in {where}"] = {"scripts/ARAKING.cob": changed}
    with ThreadPoolExecutor(4) as pool:
        found = list(pool.map(lambda files: battle(game, files), runs.values()))
    failed = 0
    for name, problem in zip(runs, found):
        print(f"{name}: {problem or 'played on'}")
        failed += bool(problem)
    if failed:
        sys.exit(f"{failed} of {len(runs)} scripts ended the battle or held it up")


if __name__ == "__main__":
    main()
