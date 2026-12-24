#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A Kingdoms pack replaces a menu help line. A broken pack is skipped.

The pack's word is one the installation did not ship. The pointer rests on
Play the Machine, whose help line the pack replaces. A bad manifest, a pack
that needs modern fonts, a letter with no code-page form and a link that
leaves the pack are reported and do not replace that line.
"""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys


def environment_from(options):
    environment = dict(os.environ)
    environment.pop("XDG_CONFIG_HOME", None)
    environment.pop("XDG_DATA_HOME", None)
    for index, word in enumerate(options):
        if word == "--set" and index + 1 < len(options):
            name, _, value = options[index + 1].partition("=")
            environment[name] = value
        if word == "--unset" and index + 1 < len(options):
            environment.pop(options[index + 1], None)
    return environment


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(text.encode("utf-8"))


def pack(home):
    root = home / "mod"
    languages = root / "languages"
    good = languages / "pseudo"
    write(
        good / "language.yaml",
        "oalang: 1\n"
        "tag: qps-ploc\n"
        "name: Pseudo\n"
        "word: Pseudo\n"
        "fallbacks: [fr]\n"
        'supportedGames: ["kingdoms"]\n',
    )
    write(
        good / "wording.tdf",
        "[Play the Machine]\n{\nPseudo=Pack caption;\n}\n",
    )
    (good / "text.tdf").symlink_to("wording.tdf")
    write(languages / "broken" / "language.yaml", "this is not a manifest\n")
    write(
        languages / "modern" / "language.yaml",
        "oalang: 1\n"
        "tag: ja\n"
        "name: Japanese\n"
        "word: Japanese\n"
        'supportedGames: ["kingdoms"]\n'
        "text: {needs: modern-fonts}\n",
    )
    write(
        languages / "modern" / "text.tdf",
        "[Play the Machine]\n{\nJapanese=\u4e00;\n}\n",
    )
    write(
        languages / "unmapped" / "language.yaml",
        "oalang: 1\n"
        "tag: qps-cjk\n"
        "name: Unmapped\n"
        "word: Unmapped\n"
        'supportedGames: ["kingdoms"]\n',
    )
    write(
        languages / "unmapped" / "text.tdf",
        "[Play the Machine]\n{\nUnmapped=\u4e00;\n}\n",
    )
    secret = home / "secret.txt"
    write(secret, "SECRET-OUTSIDE\n")
    linked = languages / "linked"
    write(
        linked / "language.yaml",
        "oalang: 1\n"
        "tag: qps-link\n"
        "name: Linked\n"
        "word: Linked\n"
        'supportedGames: ["kingdoms"]\n',
    )
    (linked / "text.tdf").symlink_to(secret)
    script = home / "hover.json"
    script.write_text(
        json.dumps(
            {"steps": [{"frame": 1, "events": [{"kind": "pointer_move", "x": 121, "y": 298}]}]}
        ),
        encoding="utf-8",
    )
    return root, script


def require(text, needles, label):
    missing = [needle for needle in needles if needle not in text]
    if missing:
        sys.exit(label + " missing " + ", ".join(missing) + "\n" + text)


def main(argv):
    args = list(argv)
    if "--" not in args or "--home" not in args:
        sys.exit("pass --home and the game after --")
    home = Path(args[args.index("--home") + 1])
    options = args[: args.index("--")]
    command = args[args.index("--") + 1 :]
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    root, script = pack(home)
    environment = environment_from(options)
    # macOS finds the player's folders by the second name.
    environment["HOME"] = environment["CFFIXED_USER_HOME"] = str(home)
    run = subprocess.run(
        [
            *command,
            "--frames",
            "4",
            "--language",
            "Pseudo",
            "--mod-dir",
            str(root),
            "--input-events",
            str(script),
        ],
        env=environment,
        capture_output=True,
        text=True,
        timeout=160,
        check=False,
    )
    if run.returncode:
        sys.exit(f"language pack exited {run.returncode}\n{run.stdout}\n{run.stderr}")
    require(run.stdout, ["The main menu is ready.", "Help line: Pack caption"], "stdout")
    require(
        run.stderr,
        [
            "was not read",
            "it is a link that leaves the pack",
            "hold only the code page",
            "U+4E00 has no code-page form",
        ],
        "stderr",
    )
    if "SECRET-OUTSIDE" in run.stdout or "SECRET-OUTSIDE" in run.stderr:
        sys.exit("a link outside the pack was read\n" + run.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
