#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A host's console line and a name it gives arrive at the other player of a network battle."""

import json
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import kingdoms_lan

TICKS = "200"
# Letters of one to three bytes, which arrive whole.
LINE = "hello \u0419\u043e\u0440\u0434 \u57ce \u09a6\u09c1\u09b0\u09cd\u0997"


def click(x, y):
    return [dict(kind=kind, x=x, y=y) for kind in ("pointer_move", "button_down", "button_up")]


def key(code, scan):
    return [dict(kind=kind, keycode=code, scancode=scan) for kind in ("key_down", "key_up")]


def inputs(folder, role, battle):
    """Play an Opponent, then Host Game and Play, or Update, Join and the lamp; then battle steps."""
    buttons = [(518, 300)]
    if role == "host":
        buttons += [(495, 435), (560, 430)]
    else:
        buttons += [(212, 389), (558, 430), (76, 72)]  # Update, Join, the lamp
    steps = [dict(frame=frame, events=click(x, y)) for frame, (x, y) in enumerate(buttons, 2)]
    script = folder / f"{role}.json"
    script.write_text(json.dumps({
        "steps": steps, "battle": [dict(tick=tick, events=events) for tick, events in battle]}))
    return ["--frames", str(len(buttons) + 2), "--input-events", str(script), "--match-ticks", TICKS]


def launch(game, folder, role, battle):
    home = folder / role
    host_address, guest_address = kingdoms_lan.addresses()
    (home / "user").mkdir(parents=True, exist_ok=True)
    prefs = home / "prefs"
    prefs.write_text(
        'open-annihilation-preferences 1\n"open-annihilation.update-check" "never"\n'
        '"open-annihilation.content-updates" "never"\n'
    )
    env = dict(
        os.environ, HOME=str(home), XDG_DATA_HOME=str(home / "data"),
        XDG_CONFIG_HOME=str(home / "config"), SDL_VIDEO_DRIVER="dummy",
        SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software",
        OA_KINGDOMS_BIND_ADDRESS=host_address if role == "host" else guest_address,
        OA_KINGDOMS_JOIN_ADDRESS=host_address,
    )
    command = [
        game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check",
        "--preferences-file", str(prefs), "--user-folder", str(home / "user"),
        "--seed", "7", *inputs(folder, role, battle),
    ]
    log = folder / f"{role}.log"
    handle = log.open("wb")
    return subprocess.Popen(command, cwd=home, env=env, stdout=handle, stderr=subprocess.STDOUT), log


def play(game, folder, host_battle):
    folder.mkdir(parents=True)
    host, host_log = launch(game, folder, "host", host_battle)
    try:
        deadline = time.monotonic() + 120
        while "Kingdoms host listening" not in host_log.read_text(encoding="utf-8", errors="replace"):
            if host.poll() is not None or time.monotonic() >= deadline:
                sys.exit(
                    f"the host did not listen ({host.poll()})\n"
                    f"{host_log.read_text(encoding='utf-8', errors='replace')}"
                )
            time.sleep(0.05)
        join, join_log = launch(game, folder, "join", [])
        try:
            join.wait(timeout=600)
            host.wait(timeout=300)
        finally:
            if join.poll() is None:
                join.kill()
    finally:
        if host.poll() is None:
            host.kill()
    return host_log.read_text(encoding="utf-8", errors="replace"), join_log.read_text(encoding="utf-8", errors="replace")


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: check_native_console_chat.py GAME")
    game = sys.argv[1]
    # Enter opens the line. The text is a later tick, then Enter sends it.
    plan = [
        [80, key(13, 40)],
        [90, [dict(kind="text", text=LINE)]],
        [100, key(13, 40)],
        # The host's own unit takes a name, which the other player's battle stores.
        [110, click(256, 185)],
        [120, key(13, 40)],
        [125, [dict(kind="text", text="+nameunit Old Tom")]],
        [130, key(13, 40)],
    ]
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-console-chat-") as scratch:
        host, guest = play(game, Path(scratch) / "match", plan)
    if "Chat " not in host or f": {LINE}\n" not in host:
        sys.exit(f"the host did not send the named line\n{host}")
    if "Chat " not in guest or f": {LINE}\n" not in guest:
        sys.exit(f"the guest did not receive the line\n--- host ---\n{host}\n--- guest ---\n{guest}")
    if " is named Old Tom." not in guest:
        sys.exit(f"the guest did not receive the name\n--- host ---\n{host}\n--- guest ---\n{guest}")
    print("kingdoms console chat: the other player received the named line and the unit's name")


if __name__ == "__main__":
    main()
