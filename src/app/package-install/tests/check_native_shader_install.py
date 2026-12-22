#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Open both example shader packages in the game and check the installed files."""

import argparse
import os
from pathlib import Path
import shlex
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
        command = shlex.split(os.environ.get("OA_TEST_RUNNER", "")) + [
            args.native, "--skip-intro", "--mute", "--game-dir", args.game_dir,
            "--user-folder", str(player), "--check-shader-install",
            *native_offline.flags(work / "prefs.conf", work / "data"),
        ]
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


if __name__ == "__main__":
    main()
