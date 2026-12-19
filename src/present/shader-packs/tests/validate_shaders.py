#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check again, with the reference tools, every shader text the shader-packs
test compiled.

The test writes, for each reference shader, the text checked against the
standard's interface (ID.interface.frag), the text compiled for the
renderer (ID.stage.frag) and the SPIR-V the engine made of it (ID.spv).
Each text is compiled with glslangValidator for Vulkan 1.0, every SPIR-V
module, the engine's own included, is validated with spirv-val, and the
renderer's is written as Metal shading language 2.1 by spirv-cross.

Exit status: 0 when every check passed; 1 when one failed; 77 (skipped)
when a tool is missing or the folder holds no texts.
"""
import pathlib
import shutil
import subprocess
import sys
import tempfile

TOOLS = ("glslangValidator", "spirv-val", "spirv-cross")
SKIPPED = 77


def run(command):
    """Runs a tool; returns its output when it fails, else None."""
    done = subprocess.run(command, capture_output=True, text=True, check=False)
    if done.returncode != 0:
        return " ".join(command) + "\n" + done.stdout + done.stderr
    return None


def main():
    if len(sys.argv) != 2:
        print("usage: validate_shaders.py FOLDER", file=sys.stderr)
        return 1
    folder = pathlib.Path(sys.argv[1])
    missing = [tool for tool in TOOLS if shutil.which(tool) is None]
    if missing:
        print("skipped: " + ", ".join(missing) + " not installed")
        return SKIPPED
    texts = sorted(folder.glob("*.frag")) if folder.is_dir() else []
    if not texts:
        print("skipped: the shader-packs test wrote no texts to " + str(folder))
        return SKIPPED
    failures = []
    checked = 0
    with tempfile.TemporaryDirectory() as scratch:
        for text in texts:
            spirv = pathlib.Path(scratch) / (text.stem + ".spv")
            for command in (
                ["glslangValidator", "-V", "--target-env", "vulkan1.0", "-S", "frag", "-o",
                 str(spirv), str(text)],
                ["spirv-val", "--target-env", "vulkan1.0", str(spirv)],
            ):
                failure = run(command)
                if failure:
                    failures.append(failure)
                    break
            else:
                checked += 1
                if text.name.endswith(".stage.frag"):
                    failure = run(["spirv-cross", str(spirv), "--msl", "--msl-version", "20100",
                                   "--msl-decoration-binding",
                                   "--output", str(pathlib.Path(scratch) / (text.stem + ".metal"))])
                    if failure:
                        failures.append(failure)
        for made in sorted(folder.glob("*.spv")):
            failure = run(["spirv-val", "--target-env", "vulkan1.0", str(made)])
            if failure:
                failures.append(failure)
            else:
                checked += 1
    for failure in failures:
        print(failure)
    print(f"{checked} checked, {len(failures)} failed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
