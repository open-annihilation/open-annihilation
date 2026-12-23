#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Play a battle on the smallest machine's settings with a graphics pack installed and turned off.

Usage: check_native_low_memory.py CEILING_KIB MODEL GAME [ARGUMENT...]

GAME and its arguments play a battle headlessly to a tick. MODEL is the
object, objects3d/MODEL.3do, that the pack replaces. The battle is played
three times in Software, the renderer the smallest machines draw with, every
other enhancement at Off:

- with nothing installed;
- with a graphics pack and a shader package installed and their settings off;
- with the same pack turned on.

The pack's model names three pictures of 16 MiB each, so a game that read
them would hold 48 MiB more. With the settings off the battle must draw the
picture it draws with nothing installed, must say nothing of the pack, and
must stay within CEILING_KIB and within NOISE_KIB of the run with nothing
installed. The run with the pack on must say it holds the 48 MiB and must
show most of them in its peak, or the comparison would prove nothing.
"""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

PACK = "low-memory-check"
EDGE = 2048
PICTURES = 3
PICTURE_BYTES = EDGE * EDGE * 4
PACK_KIB = PICTURES * PICTURE_BYTES // 1024
# How far two runs of one battle may differ: the peak counts the pages of the
# game's file that happen to be mapped.
NOISE_KIB = 8192
SHADER = (Path(__file__).resolve().parent.parent /
          "src/formats/graphics-pack/examples/example-units/shaders/damage-flash")
HELD = "graphics packs for software: 1 models of "
OFF = {
    "open-annihilation.renderer": "software",
    "open-annihilation.anti-aliasing": "1",
    "open-annihilation.sun-shadows": "0",
    "open-annihilation.shader-packages": "0",
    f"open-annihilation.graphics-pack.{PACK}": "0",
    "open-annihilation.update-check": "never",
    "open-annihilation.content-updates": "never",
}


def install(user, model):
    """Write the pack and the shader package into a player's folder."""
    pack = user / "Graphics" / PACK
    pack.mkdir(parents=True)
    surfaces = "".join(f"      - material: part{n}\n        texture: {PACK}/{n}\n" for n in range(PICTURES))
    pictures = "".join(f"  - original: {PACK}/{n}\n    file: {n}.rgba\n    role: texture\n    format: rgba8\n"
                       f"    width: {EDGE}\n    height: {EDGE}\n" for n in range(PICTURES))
    (pack / "oagfx.yaml").write_text(
        f"oagfx: 1\nid: {PACK}\nname: Low memory check\nversion: \"1.0\"\nauthor:\n"
        "  name: The Open Annihilation Authors\nlicence: Original work.\n"
        f"supportedGames: [totala, kingdoms]\nassets:\n  - original: objects3d/{model}.3do\n"
        f"    file: model.glb\n    role: model\n    surfaces:\n{surfaces}{pictures}", encoding="utf-8")
    # The model is no glTF file, so the game's own is drawn and the pictures'
    # memory is all the pack changes.
    (pack / "model.glb").write_bytes(b"not a model")
    for n in range(PICTURES):
        (pack / f"{n}.rgba").write_bytes(bytes([n + 1]) * PICTURE_BYTES)
    shutil.copytree(SHADER, user / "Shaders" / "damage-flash")


def play(command, model, folder, installed, settings):
    """Play the battle; return its picture, what it said and its peak in KiB."""
    user = folder / "player"
    user.mkdir(parents=True)
    if installed:
        install(user, model)
    preferences = folder / "preferences.conf"
    preferences.write_text("open-annihilation-preferences 1\n" +
                           "".join(f'"{key}" "{value}"\n' for key, value in settings.items()),
                           encoding="utf-8")
    picture, said = folder / "picture.ppm", folder / "said.txt"
    with said.open("wb") as output:
        child = subprocess.Popen(
            [*command, "--snapshot", picture, "--preferences-file", preferences, "--user-folder", user],
            env=dict(os.environ, HOME=os.fspath(folder), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            stdin=subprocess.DEVNULL, stdout=output, stderr=subprocess.STDOUT)
        _, status, usage = os.wait4(child.pid, 0)
    child.returncode = os.waitstatus_to_exitcode(status)
    text = said.read_bytes().decode("cp1252", errors="replace")
    if child.returncode or not picture.exists():
        sys.exit(f"{folder.name}: the game exited {child.returncode}\n{text}")
    return picture.read_bytes(), text, usage.ru_maxrss


def main(arguments):
    ceiling, model, command = int(arguments[0]), arguments[1], arguments[2:]
    turned_on = {**OFF, f"open-annihilation.graphics-pack.{PACK}": "1"}
    with tempfile.TemporaryDirectory() as scratch:
        root = Path(scratch)
        with ThreadPoolExecutor(max_workers=3) as pool:
            runs = [pool.submit(play, command, model, root / name, installed, settings)
                    for name, installed, settings in (("nothing", False, OFF), ("off", True, OFF),
                                                      ("on", True, turned_on))]
            nothing, off, on = (run.result() for run in runs)
    print(f"peak with nothing installed {nothing[2]} KiB, with the pack off {off[2]} KiB of {ceiling}, "
          f"with the pack on {on[2]} KiB")
    if off[0] != nothing[0]:
        sys.exit("the pack is off, and the picture is not the one drawn with nothing installed")
    if PACK in off[1] or "graphics packs for" in off[1]:
        sys.exit(f"the pack is off, and the game read it\n{off[1]}")
    if off[2] > ceiling or off[2] > nothing[2] + NOISE_KIB:
        sys.exit("the pack is off, and the battle took more memory than it may")
    if HELD not in on[1] or f"pictures of {PICTURES * PICTURE_BYTES} bytes" not in on[1]:
        sys.exit(f"the pack is on, and the game did not say it holds it\n{on[1]}")
    if on[2] < off[2] + PACK_KIB // 2:
        sys.exit("the pack is on, and the peak does not show it: the check measures nothing")


if __name__ == "__main__":
    main(sys.argv[1:])
