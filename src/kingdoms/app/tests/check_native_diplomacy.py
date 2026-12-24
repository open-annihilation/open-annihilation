#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Two Kingdoms engines on one machine play a network battle and use Diplomacy.

The host and the guest meet through the connection screen and the battle
room, as two players would, at addresses of their own where the system allows
it, so another game on the machine cannot enter the room. At tick 100 of the
match the host presses D, the installed DiplomacyMenu key. The dialog lists
the guest, Join, on the first row: Chat ticked (he is a named player),
ShareUnits clear, and the mana and sight boxes greyed, since the two players
are not allied. The host clears Chat, finds the greyed sight box unchanged
when pressed, and presses Ok. Ok applies each row as the game does: for the
remote guest it sends the directed team record with the sight box's value
(withheld), and the guest's engine applies it. The host opens the dialog once
more and Escape closes it by its Cancel. Both matches run to their end.
"""

import json
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import kingdoms_lan
import native_offline

TICKS = "300"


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
        while "Kingdoms host listening" not in host_log.read_text(errors="replace"):
            if host.poll() is not None or time.monotonic() >= deadline:
                sys.exit(f"the host did not listen ({host.poll()})\n{host_log.read_text(errors='replace')}")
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
    return host_log.read_text(errors="replace"), join_log.read_text(errors="replace")


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: check_native_diplomacy.py GAME")
    game = sys.argv[1]
    plan = [[100, key(100, 7)], [105, click(205, 138)], [107, click(422, 138)],
            [110, click(437, 350)], [115, key(100, 7)], [118, key(27, 41)]]
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-diplomacy-") as scratch:
        logs = play(game, Path(scratch) / "match", plan)
    host, join = logs
    ran = f"Ticks run: {TICKS} of {TICKS}."
    for fact in (
        "Diplomacy opened at tick 99. Diplomacy at 13,44: Cancel@76,350 Ok@437,350 [0 Join "
        "ShareUnits@368,138=3 ShareMapAndLOS@422,138=0 Chat@205,138=4 AutoShareMana@315,138=0]",
        "Diplomacy Chat at tick 104. Diplomacy at 13,44: Cancel@76,350 Ok@437,350 [0 Join "
        "ShareUnits@368,138=3 ShareMapAndLOS@422,138=0 Chat@205,138=3 AutoShareMana@315,138=0]",
        "Diplomacy ShareMapAndLOS at tick 106. Diplomacy at 13,44: Cancel@76,350 Ok@437,350 [0 "
        "Join ShareUnits@368,138=3 ShareMapAndLOS@422,138=0 Chat@205,138=3",
        "Diplomacy Ok at tick 109.", "Sight withheld from seat 1 at tick 109.",
        "Diplomacy closed at tick 109.", "Diplomacy opened at tick 114.",
        "Diplomacy Cancel at tick 117.", "Diplomacy closed at tick 117.", ran,
    ):
        if fact not in host:
            sys.exit(f"the host's log has no {fact!r}\n--- host ---\n{host}\n--- join ---\n{join}")
    if ran not in join or "Diplomacy" in join or "Sight from seat 1 withheld at tick " not in join:
        sys.exit(f"the guest did not receive the sight record\n--- join ---\n{join}")
    print("kingdoms diplomacy: opened, Chat cleared, sight greyed, Ok sent the sight record, Escape cancelled")


if __name__ == "__main__":
    main()
