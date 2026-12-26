#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Kingdoms packs replace a menu help line. A broken pack is skipped.

The pack's word is one the installation did not ship. The pointer rests on
Play the Machine, whose help line the pack replaces, in the game's own fonts
and, for the Russian, Japanese and Bengali packs beside the language module's
tests, in the modern ones. A build that does not shape text leaves Bengali out. A pack's caption is drawn over the badge on
the network games' screen, in its own place and nowhere else. A bad manifest, a letter with no code-page form in a
pack for the game's fonts and a link that leaves the pack are reported and do
not replace that line.
"""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys


# "To the castle" in each modern pack, in letters the game's own fonts do not have.
MODERN = {
    "Russian": "\u0412 \u0437\u0430\u043c\u043e\u043a",
    "Japanese": "\u57ce\u3078",
    "Bengali": "\u09a6\u09c1\u09b0\u09cd\u0997\u09c7 \u099a\u09b2\u09cb",
}
# "Castle", drawn over the badge, whose picture covers this part of the screen.
CAPTION = "\u0417\u0430\u043c\u043e\u043a"
BADGE = (405, 20, 110, 90)
SCREEN = (640, 480)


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


def pack(home, modern):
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
    for folder in modern.iterdir():
        shutil.copytree(folder, languages / folder.name)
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
    if "--" not in args or "--home" not in args or "--packs" not in args:
        sys.exit("pass --home, --packs and the game after --")
    home = Path(args[args.index("--home") + 1])
    packs = Path(args[args.index("--packs") + 1])
    options = args[: args.index("--")]
    command = args[args.index("--") + 1 :]
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    root, script = pack(home, packs)
    environment = environment_from(options)
    # macOS finds the player's folders by the second name.
    environment["HOME"] = environment["CFFIXED_USER_HOME"] = str(home)

    def play(language, *more, events=script):
        run = subprocess.run(
            [
                *command,
                "--frames",
                "4",
                "--language",
                language,
                "--mod-dir",
                str(root),
                "--input-events",
                str(events),
                *more,
            ],
            env=environment,
            capture_output=True,
            text=True,
            encoding="utf-8",
            timeout=160,
            check=False,
        )
        if run.returncode:
            sys.exit(f"{language} exited {run.returncode}\n{run.stdout}\n{run.stderr}")
        return run

    badge = home / "badge.json"
    at = {"x": 518, "y": 300}
    press = [{"kind": kind, **at} for kind in ("pointer_move", "button_down", "button_up")]
    badge.write_text(json.dumps({"steps": [{"frame": 1, "events": press}]}), encoding="utf-8")

    def picture(name):
        shown = home / name
        play(
            "Japanese",
            "--resolution",
            "{}x{}".format(*SCREEN),
            "--snapshot",
            str(shown),
            events=badge,
        )
        pixels = shown.read_bytes()[-SCREEN[0] * SCREEN[1] * 3 :]
        return [pixels[at : at + 3] for at in range(0, len(pixels), 3)]

    plain = picture("plain.ppm")
    captions = root / "languages" / "ja" / "pictures.tdf"
    left, top, width, height = BADGE
    write(
        captions,
        f"[connectionbutton.gaf/ConnectionButton]\n{{\ntext={CAPTION};\narea=8,28,78,24;\n}}\n",
    )
    changed = [
        divmod(at, SCREEN[0])
        for at, (before, after) in enumerate(zip(plain, picture("captioned.ppm"), strict=True))
        if before != after
    ]
    if len(changed) < 100:
        sys.exit(f"the caption changed {len(changed)} pixels of the badge")
    if not all(
        top <= row < top + height and left <= column < left + width for row, column in changed
    ):
        sys.exit("the caption drew outside its place")
    for language, line in MODERN.items():
        run = play(language)
        require(run.stdout, ["The main menu is ready."], language)
        offered = language != "Bengali" or "--shaping" in options
        if ("Help line: " + line in run.stdout) != offered:
            sys.exit(f"{language} offered is not {offered}\n{run.stdout}\n{run.stderr}")
    run = play("Pseudo")
    require(run.stdout, ["The main menu is ready.", "Help line: Pack caption"], "stdout")
    require(
        run.stderr,
        [
            "was not read",
            "it is a link that leaves the pack",
            "U+4E00 has no code-page form",
        ],
        "stderr",
    )
    if "SECRET-OUTSIDE" in run.stdout or "SECRET-OUTSIDE" in run.stderr:
        sys.exit("a link outside the pack was read\n" + run.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
