#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A beaten player of a network battle that goes on is asked whether to watch it.

Each scene is a battle entered through the installed menus, in which one player
destroys its own monarch while others play on. The words are the original's.

- Yes: one of two guests is beaten and answers Yes. It sees every unit of the
  battle and stays, with the battle menu at hand. The other guest is beaten too,
  and nobody is left to watch: the statistics open for everyone.
- No: the guest answers No and gets the statistics. The host and the other guest
  play on.
- Stay: the host has a computer player in the battle. It is told to stay instead
  of being asked, and after OK it sees every unit and the battle goes on.
- Host: with network.host-stays-as-watcher the host is told to stay without a
  computer player too, and the two guests play on.
"""

import re

import check_native_lan_captures as lan
from check_native_network_menu import DEFEAT, ESCAPE, MENU, NOTICE_OK, VICTORY, YES, at, ordered, run_scenes
from check_native_view_hacks import PROFILE
from kingdoms_lan import COMPUTER_ROWS, click, text_of

NO = click(74, 284)
BEATEN = at(lan.ACT, lan.with_ctrl(lan.MONARCH), lan.with_ctrl(lan.DESTRUCT))
# "Defeat" stands for four seconds first. A press before the box opens or after it
# has closed lands on open ground.
ANSWER = lan.ACT + 600
SECOND = lan.ACT + 2400  # when the other guest gives up, long after the first has answered
PLAY_ON = 300  # ticks a battle goes on for after an answer
ASKED = r'^Watch question opened at tick \d+: .*"You have lost! +Do you want to watch the game\?"'
TOLD = (r'^Watch question opened at tick \d+: .*"You are placed in watch mode because '
        r'you are hosting AI players which are still alive\. +If you exit, they will be terminated\."')  # fmt: skip
ALL_IN_SIGHT = r"\. Units in sight: (\d+) of \1\.$"
KEPT = (r'^Watch question opened at tick \d+: .*"You have been defeated\. You stay in the game as a watcher '
        r'so that it goes on for the other players\."')  # fmt: skip
RESULT = r"^(Victory|Defeat) at tick \d+"


def answers(event):
    return at(ANSWER, *[event] * 4, apart=300)


def ticks_after(path, fact):
    """The ticks a game has played since a line with a tick in it, or -1 without the line."""
    text = text_of(path)
    found, ticks = re.search(fact, text, re.M), lan.TICK.findall(text)
    return int(ticks[-1]) - int(found[1]) if found and ticks else -1


def played(command, scratch, pair, finished, facts, **players):
    """Plays a battle to its end; returns the first fact a log is missing."""
    problem, paths = lan.battle(command, scratch, pair, finished, **players)
    missing = {path.parent.name: ordered(path, wanted) for path, wanted in zip(paths, facts)}
    if problem or any(missing.values()):
        return f"{problem or 'the battle ended'}; missing {missing}", paths
    return "", paths


def yes(command, scratch, pair):
    host = ("^Victory at tick ", VICTORY)
    guest = ("^Defeat at tick ", ASKED, r"^Watch question answered Yes at tick \d+" + ALL_IN_SIGHT,
             "^F2Menu at ", "^F2Menu closed at ", DEFEAT)  # fmt: skip
    other = ("^Defeat at tick ", DEFEAT)
    second = {SECOND + frame - lan.ACT: events for frame, events in BEATEN.items()}

    def finished(*paths):
        return not any(map(ordered, paths, (host, guest, other)))

    problem, paths = played(command, scratch, pair, finished, (host, guest, other),
                            guest_steps=BEATEN | answers(YES) | at(ANSWER + 1300, MENU, ESCAPE), more_guests=(second,))  # fmt: skip
    if problem:
        return problem, paths
    # The battle ends for the watcher only after it has ended for the others.
    text = text_of(paths[1])
    answered = int(re.search(r"^Watch question answered Yes at tick (\d+)", text, re.M)[1])
    last = [int(tick) for tick in lan.TICK.findall(text[: re.search(DEFEAT, text, re.M).start()])][-1]
    if last < answered + PLAY_ON:
        return f"the watcher answered at tick {answered} and stayed until tick {last}", paths
    return "", paths


def no(command, scratch, pair):
    guest = ("^Defeat at tick ", ASKED, "^Watch question answered No at tick ", DEFEAT)
    gone = r"^Kingdoms dropped player guest at tick (\d+)"

    def finished(host, beaten, other):
        return not ordered(beaten, guest) and all(ticks_after(path, gone) >= PLAY_ON for path in (host, other))

    problem, paths = played(command, scratch, pair, finished, ((), guest, ()),
                            guest_steps=BEATEN | answers(NO), more_guests=(None,))  # fmt: skip
    if not problem and any(re.search(RESULT, text_of(path), re.M) for path in (paths[0], paths[2])):
        return "the battle ended for a player who still stands", paths
    return problem, paths


def stay(command, scratch, pair):
    answered = r"^Watch question answered OK at tick (\d+)"
    host = ("^Defeat at tick ", TOLD, r"^Watch question answered OK at tick \d+" + ALL_IN_SIGHT)

    def finished(first, _guest):
        return bool(re.search(DEFEAT, text_of(first), re.M)) or ticks_after(first, answered) >= PLAY_ON

    problem, paths = played(command, scratch, pair, finished, (host, ()),
                            host_steps={600: click(*COMPUTER_ROWS["join"])} | BEATEN | answers(NOTICE_OK))  # fmt: skip
    if not problem and re.search(DEFEAT, text_of(paths[0]), re.M):
        return "the host of a computer player left the battle", paths
    if not problem and re.search(RESULT, text_of(paths[1]), re.M):
        return "the battle ended for the guest", paths
    return problem, paths


def host(command, scratch, pair):
    answered = r"^Watch question answered OK at tick (\d+)"
    kept = ("^Defeat at tick ", KEPT, r"^Watch question answered OK at tick \d+" + ALL_IN_SIGHT)
    mod = scratch / "mod"
    mod.mkdir(parents=True, exist_ok=True)
    (mod / "oamod.yaml").write_text(PROFILE.format(hack="network.host-stays-as-watcher"), encoding="utf-8")
    ruled = ("--mod-dir", str(mod))

    def finished(first, *_guests):
        return bool(re.search(DEFEAT, text_of(first), re.M)) or ticks_after(first, answered) >= PLAY_ON

    problem, paths = played(command, scratch, pair, finished, (kept, (), ()),
                            host_steps=BEATEN | answers(NOTICE_OK), more_guests=(None,),
                            arguments=(ruled, ruled, ruled))  # fmt: skip
    if not problem and re.search(DEFEAT, text_of(paths[0]), re.M):
        return "the host left the battle", paths
    if not problem and any(re.search(RESULT, text_of(path), re.M) for path in paths[1:]):
        return "the battle ended for the guests", paths
    return problem, paths


if __name__ == "__main__":
    run_scenes({"yes": yes, "no": no, "stay": stay, "host": host}, (2, 5, 8, 11))
