#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A host's console line and a name it gives arrive at the other player of a network battle."""

import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import kingdoms_lan
from battle_steps import click, key, typed

TICKS = "200"
# Letters of one to three bytes, which arrive whole.
LINE = "hello \u0419\u043e\u0440\u0434 \u57ce \u09a6\u09c1\u09b0\u09cd\u0997"


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: check_native_console_chat.py GAME")
    command = [sys.argv[1], "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check"]
    # Enter opens the line. The text is a later tick, then Enter sends it.
    plan = [dict(tick=tick, events=events) for tick, events in (
        (80, key(13, 40)),
        (90, typed(LINE)),
        (100, key(13, 40)),
        # The host's own unit takes a name, which the other player's battle stores.
        (110, click(256, 185)),
        (120, key(13, 40)),
        (125, typed("+nameunit Old Tom")),
        (130, key(13, 40)),
    )]
    # The guest hears each line as chat. Only the host runs the option and
    # sees the warning for an invalid colour.
    options = ("Kingdoms", "Logo 4 1", "Logo 10", "MusicPlay 15", "FogColor 10 20 30",
               "sing creacad", "lightrange 18 29", "bps")
    for i, option in enumerate(options):
        tick = 140 + 5 * i
        plan.extend(dict(tick=at, events=events) for at, events in (
            (tick, key(13, 40)), (tick + 1, typed("+" + option)), (tick + 2, key(13, 40))))
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-console-chat-") as scratch:
        _texts, logs = kingdoms_lan.play(
            command, Path(scratch),
            lambda folder, _name: ["--user-folder", str(folder / "user"), "--seed", "7", "--match-ticks", TICKS],
            battle=(plan, None))
        host, guest = (log.read_text(encoding="utf-8", errors="replace") for log in logs)
    for option in options:
        if (f"Console command {option} mask 1 " not in host or f": +{option}\n" not in guest
                or f"Console command {option} " in guest):
            sys.exit(f"the host did not run +{option} locally\n{host}\n{guest}")
    if "Chat Invalid logo setting" not in host or "Invalid logo setting" in guest:
        sys.exit(f"the bad logo message was not local\n{host}\n{guest}")
    # Compare the actual slots, positions, facing and health after all the options.
    units = [sorted(line for line in report.splitlines() if line.startswith("FINAL slot "))
             for report in (host, guest)]
    if len(units[0]) != 2 or units[0] != units[1]:
        sys.exit(f"the battles disagree after the commands\n{host}\n{guest}")
    if "Chat " not in host or f": {LINE}\n" not in host:
        sys.exit(f"the host did not send the named line\n{host}")
    if "Chat " not in guest or f": {LINE}\n" not in guest:
        sys.exit(f"the guest did not receive the line\n--- host ---\n{host}\n--- guest ---\n{guest}")
    if " is named Old Tom." not in guest:
        sys.exit(f"the guest did not receive the name\n--- host ---\n{host}\n--- guest ---\n{guest}")
    print("kingdoms console chat: the other player received the named line and the unit's name")


if __name__ == "__main__":
    main()
