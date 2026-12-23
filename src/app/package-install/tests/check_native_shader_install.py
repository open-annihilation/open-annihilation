#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Open both example shader packages in the game and compare Full 3D frames across restarts."""

import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline

EXAMPLES = {"cloak": "predator-cloak", "flash": "damage-flash"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", required=True)
    parser.add_argument("--game-dir", required=True)
    parser.add_argument("--examples", required=True, type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="oa-shaders-") as scratch:
        work = Path(scratch)
        player = work / "player"
        player.mkdir()
        packages = {}
        for stem, shader in EXAMPLES.items():
            with zipfile.ZipFile(player / f"{stem}.oashader", "w", zipfile.ZIP_DEFLATED) as archive:
                for name in ("oashader.yaml", f"{shader}.glsl"):
                    data = (args.examples / shader / name).read_bytes()
                    if stem == "flash" and name == "oashader.yaml":
                        data += b"requiredExpansions: [core-contingency]\n"
                    packages[shader, name] = data
                    archive.writestr(name, data)
        game = shlex.split(os.environ.get("OA_TEST_RUNNER", "")) + [
            args.native, "--skip-intro", "--mute", "--game-dir", args.game_dir,
            "--user-folder", str(player), "--check-shader-install",
        ]
        command = game + native_offline.flags(work / "prefs.conf", work / "data")

        def draw(label, expected):
            """Draw the same skirmish in a fresh process, with fresh preferences."""
            pictures = work / label
            pictures.mkdir()
            run = subprocess.run(
                game + ["--snapshot", str(pictures),
                        *native_offline.flags(work / f"{label}.conf", work / "data")],
                cwd=work, timeout=240, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                env=dict(os.environ, SDL_VIDEO_DRIVER="offscreen" if sys.platform == "linux"
                         else "dummy", SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software"),
            )
            if run.returncode:
                print(run.stdout.decode(errors="replace"))
                run.check_returncode()
            bound = []
            for line in run.stdout.splitlines():
                if line.startswith(b"Bound unit shader: "):
                    bound.append(line.split()[-1].decode())
                if b"graphics pack " in line or b"Shader check:" in line:
                    print(line.decode(errors="replace"))
            print(f"{label}: bound {bound}")
            if sorted(bound) != sorted(expected):
                raise RuntimeError(f"{label}: expected shaders {list(expected)}, got {bound}")
            names = ["software", "hardware"]
            if b"Shader check: no device or shader compiler" not in run.stdout:
                names.extend(["solid", "cloaked", "damaged", "legacy"])
            return {name: (pictures / f"{name}.ppm").read_bytes() for name in names}

        plain = draw("plain", [])
        subprocess.run(command, cwd=work, check=True, timeout=240,
                       env=dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                                SDL_RENDER_DRIVER="software"))
        for shader in EXAMPLES.values():
            installed = player / "Shaders" / shader
            for name in ("oashader.yaml", f"{shader}.glsl"):
                if (installed / name).read_bytes() != packages[shader, name]:
                    raise RuntimeError(f"{shader}: installed {name} differs from the package")
            if "origin: file" not in (installed / ".oa-origin.yaml").read_text(encoding="utf-8"):
                raise RuntimeError(f"{shader}: missing file origin")
            print(f"Installed Shaders/{shader}")

        installed = draw("installed", EXAMPLES.values())
        if "cloaked" not in plain:
            if installed != plain:
                raise RuntimeError("A shader package changed a classic frame")
            print("Software and Hardware 2D unchanged. No device or compiler for Full 3D.")
            return
        for name in ("cloaked", "damaged"):
            if installed[name] == plain[name]:
                raise RuntimeError(f"The shader did not change the {name} commander")
        for name in ("solid", "software", "hardware", "legacy"):
            if installed[name] != plain[name]:
                raise RuntimeError(f"The shader changed the {name} frame")
        print("Only the cloaked and damaged Full 3D frames changed")
        shutil.rmtree(player / "Shaders" / EXAMPLES["cloak"])
        if draw("removed", [EXAMPLES["flash"]]) != dict(plain, damaged=installed["damaged"]):
            raise RuntimeError("Removing Predator Cloak did not restore the original cloak")
        print("Restart without Predator Cloak restored the cloak and kept Damage Flash")


if __name__ == "__main__":
    main()
