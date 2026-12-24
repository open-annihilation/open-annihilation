#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A network battle's menu, its statistics and the list of games after it.

Each scene is a host and a guest who meet through the installed menus.

- Room: both players open Options, cancel it and press Escape again. Both stay.
- Watching: a guest watches two others play, without a starting place or an army.
- Menu: the Diplomacy button opens the box the D key opens, over the menu, and
  Escape goes back to the menu. The guest's Control button opens nothing.
- Control: the host opens Control from the menu, lights the guest's lamp,
  presses Ok and answers Yes. The guest is put out of the battle. The host's
  battle goes on to its victory.
- Three: the same with two guests. The one put out sees the statistics, and the
  host and the other guest play on.
- Leave: the guest leaves with Exit and Main Menu. It sees the statistics at
  once and the host sees its own after its victory. Proceed goes to the list
  of games on both sides, and Host Game there still opens a room.
- Host: Exit Battle returns the host to the main menu. The guests play on
  without the host or its computer, or see Victory when only one is left.
- Back: the guest leaves the battle room before the battle. The list of games
  shows the room again without another search, and Join leads back into it under
  the name the guest gave before.
- Lost: the guest's monarch destroys itself. Both see the statistics, and the
  recording is named after the map as the room shows it.
- Gone: three guests, and one leaves while the host has Control open and
  another guest has Diplomacy open. Both boxes fill their rows again and say
  so. The host lights a lamp and is asked about the player beside it. That
  player leaves too, and the host's Yes puts nobody else out.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import shutil
import sys

import check_native_lan_captures as lan
from check_native_lan_beaten import DROPPED, HOST_NOTICE, SEATED
from check_native_lan_players import HOST, LOCAL, PLAY_ON
from kingdoms_lan import COMPUTER_ROWS, HOST_BUTTONS, JOIN_BUTTONS, SEAT, click, key, text_of, type_keys

MENU, DIPLOMACY_KEY, ESCAPE = key((58, 1073741882)), key((7, 100)), key((41, 27))
# The battle menu's buttons, with the menu in the middle of a 512 by 432 battlefield.
EXIT, DIPLOMACY, CONTROL = click(256, 205), click(340, 205), click(424, 205)
LEAVE = click(301, 201)  # Main Menu, in the middle of the exit menu
BOOT, OK, YES = click(323, 112), click(336, 350), click(438, 284)
PROCEED = click(552, 432)
NOTICE_OK = click(437, 284)
SECOND_BOOT = click(323, 135)  # the lamp of the second row
HOST_GAME = click(*HOST_BUTTONS[1])
BACK, JOIN = click(77, 435), click(*JOIN_BUTTONS[2])
VICTORY, DEFEAT = "^Opened guis/Victory[A-Z]*.gui", "^Opened guis/Defeat.gui"  # each side has its own victory
LIST = "Multiplayer screen selectgame"
NAME_FRAME, JOIN_FRAME = 30, 60  # when a guest types its name and presses Join
REFILLED = {
    "Control": "The Control menu has been reset because the player count has changed.",
    "Diplomacy": "The Diplomacy menu has been reset because the player count has changed.",
}
AFTER = 3600  # frames from the battle's end to the press on Proceed, for the result to stand


def ordered(path, facts):
    """The first fact a log does not have after the ones before it, or nothing."""
    text, place = text_of(path), 0
    for fact in facts:
        found = re.compile(fact, re.M).search(text, place)
        if not found:
            return fact
        place = found.end()
    return ""


def at(first, *presses, apart=60):
    return {first + apart * step: events for step, events in enumerate(presses)}


def scene(command, scratch, pair, host, guest, host_facts, guest_facts, never=((), ())):
    """Plays one battle until both logs have their facts in order."""
    problem, paths = lan.battle(
        command, scratch, pair,
        lambda *logs: not any(map(ordered, logs, (host_facts, guest_facts))), host, guest,
    )  # fmt: skip
    if problem:
        missing = [ordered(path, facts) for path, facts in zip(paths, (host_facts, guest_facts))]
        return f"{problem}; missing {missing}", paths
    for path, words in zip(paths, never):
        for word in words:
            if re.search(word, text_of(path), re.M):
                return f"{path.stem} should not have {word!r}", paths
    return "", paths


def room(command, scratch, pair):
    """Escape closes Options and leaves both players in the room."""
    steps = at(300, click(500, 434), ESCAPE, ESCAPE)
    facts = ("^OA screen battlemenumulti", "^Options page interfaceoptions$", "^Options cancelled$", "^Tick 300: ")

    def finished(*paths):
        left = ("^OA screen battlemenumulti", "^OA screen selectgame")
        if any(not ordered(path, left) for path in paths):
            return True
        return all(re.search("^Tick 300: ", text_of(path), re.M) for path in paths)

    problem, paths = lan.battle(command, scratch, pair, finished, steps, steps)
    if not problem:
        for path in paths:
            if missing := ordered(path, facts):
                return f"{path.stem} missed {missing}, screens: {re.findall('OA screen .*', text_of(path))}", paths
    return problem, paths


def watching(command, scratch, pair):
    """Only the two players have starts. The watcher receives both monarchs and plays on."""
    name = click(115, 72)
    host = at(300, name, name)
    guest = at(300, click(340, 72), name)

    def finished(*paths):
        return all(re.search("^Tick 300: ", text_of(path), re.M) for path in paths)

    problem, paths = lan.battle(command, scratch, pair, finished, host, guest, more_guests=(None,))
    if problem:
        return problem, paths
    for path in paths:
        text = text_of(path)
        seats = SEAT.findall(text)
        roles = ["remote", "remote"] if path == paths[1] else ["local", "remote"]
        if sorted(row[1] for row in seats) != roles or {row[-1] for row in seats} != {"StartPos1", "StartPos2"}:
            return f"{path.stem} placed the wrong players: {seats}", paths
        if not re.search(r"^Tick 300: .* units 2, players 3,", text, re.M):
            return f"{path.stem} did not play with two monarchs and a watcher", paths
    if "Watching the battle. Units in sight: 2 of 2." not in text_of(paths[1]):
        return "the watcher cannot see both monarchs", paths
    return "", paths


def menu(command, scratch, pair):
    box = r"Diplomacy opened at tick \d+\. (Diplomacy at 13,44: .*)$"
    facts = ("^F2Menu at ", box, "^Diplomacy Cancel at ", "^Diplomacy closed at ", "^F2Menu closed",
             box, "^Diplomacy closed at ")  # fmt: skip
    steps = at(lan.ACT, MENU, DIPLOMACY, ESCAPE, ESCAPE, DIPLOMACY_KEY, ESCAPE)
    # The guest's grey button takes no press, and the menu under it still closes.
    guest = at(lan.ACT, MENU, CONTROL, ESCAPE)
    problem, paths = scene(command, scratch, pair, steps, guest, facts,
                           ("^F2Menu at ", "^F2Menu closed"), ((), ("^Control opened",)))  # fmt: skip
    if problem:
        return problem, paths
    first, second = re.findall(box, text_of(paths[0]), re.M)
    if first != second:
        return f"the button opens {first}, and the key {second}", paths
    return "", paths


def control(command, scratch, pair):
    steps = at(lan.ACT, MENU, CONTROL, BOOT, OK, YES)
    host = ("^Control opened at tick .*Control at 124,44: ", "^Control BootPlayer at ",
            '^Control Ok at .* asks "', "^Control Yes at ", "^Victory at tick ",
            VICTORY)  # fmt: skip
    return scene(command, scratch, pair, steps, None, host, ("^Defeat at tick ", DEFEAT))


def three(command, scratch, pair):
    """The host puts the first of two guests out, and plays on with the other."""
    steps = at(lan.ACT, MENU, CONTROL, BOOT, OK, YES, ESCAPE)
    dropped = re.compile(r"^Kingdoms dropped player guest at tick (\d+)\.$", re.M)

    def ticks_after(path):
        """The ticks a game has played since a player was put out, or none."""
        text = text_of(path)
        gone, ticks = dropped.search(text), lan.TICK.findall(text)
        return int(ticks[-1]) - int(gone[1]) if gone and ticks else 0

    def finished(host, *guests):
        out = [path for path in guests if re.search(DEFEAT, text_of(path), re.M)]
        return len(out) == 1 and all(ticks_after(path) >= 300 for path in (host, *guests) if path not in out)

    problem, paths = lan.battle(command, scratch, pair, finished, steps, None, more_guests=(None,))
    if problem:
        return problem, paths
    if not re.search(r"^Control opened at tick .* \[0 guest .*\[1 guest ", text_of(paths[0]), re.M):
        return "Control does not list both guests", paths
    if any(re.search("^(Victory|Defeat) at tick ", text_of(path), re.M) for path in paths
           if not re.search(DEFEAT, text_of(path), re.M)):
        return "the battle ended for a player who was not put out", paths
    return "", paths


def leave(command, scratch, pair):
    steps = at(lan.ACT, MENU, EXIT, LEAVE)
    guest = steps | at(lan.ACT + 600, PROCEED, HOST_GAME)
    host = at(lan.ACT + AFTER, PROCEED, HOST_GAME)
    after = ("^Opened the list of games", f"^{LIST}", "^Multiplayer screen (?!selectgame)")
    return scene(command, scratch, pair, host, guest,
                 ("^Victory at tick ", VICTORY, *after),
                 (DEFEAT, *after))  # fmt: skip


def host_leaves(command, scratch, pair, players=2):
    """The host leaves through the menu with one, two or seven guests."""
    steps = at(lan.ACT, MENU, EXIT, LEAVE)
    if players == 3:
        steps[600] = click(*COMPUTER_ROWS["host"])
    elif players == 8:
        # Angvir's Maze, the third map in the list, has eight starts.
        home, down = key((74, 1073741898)), key((81, 1073741905))
        steps |= at(300, click(140, 434), home, down, down, click(502, 411))
    left = players - 1
    playing = re.compile(rf"^Tick (\d+): .* units {left}, players {left},", re.M)

    def finished(host, *guests):
        if ordered(host, ("^OA screen multiplayerexitmenu", "^OA screen mainmenu1|^Opened guis/Defeat")):
            return False
        for path in guests:
            text = text_of(path)
            if re.search(VICTORY if left == 1 else r"^(Victory|Defeat) at tick ", text, re.M):
                continue
            gone, ticks = DROPPED.findall(text), playing.findall(text)
            if left == 1 or not gone or not ticks or int(ticks[-1]) < int(gone[-1][1]) + PLAY_ON:
                return False
        return True

    problem, paths = lan.battle(command, scratch, pair, finished, steps, more_guests=(None,) * (players - 2))
    if problem:
        return problem, paths
    host = text_of(paths[0])
    if re.search(DEFEAT, host, re.M) or ordered(paths[0], ("^OA screen multiplayerexitmenu", "^OA screen mainmenu1")):
        return "the host did not return directly to the main menu", paths
    computers = SEATED.findall(host)
    if len(computers) != int(players == 3):
        return f"the host seated {computers}", paths
    heir = str(max(int(LOCAL.search(text_of(path))[1]) for path in paths[1:]))
    for path in paths[1:]:
        text = text_of(path)
        if len(HOST_NOTICE.findall(text)) != 1:
            return f"{path.stem} saw host notices {HOST_NOTICE.findall(text)}", paths
        # The host's computer may have the highest id until its own seat goes
        # in the same tick. Check who hosts once the whole machine has gone.
        elected = HOST.findall(text)
        local = LOCAL.search(text)[1]
        if not elected or elected[-1][0] != heir or bool(elected[-1][1]) != (local == heir):
            return f"{path.stem} named {elected} as host instead of {heir}", paths
        if sorted(name for name, _ in DROPPED.findall(text)) != sorted(["host", *computers]):
            return f"{path.stem} dropped {DROPPED.findall(text)}", paths
        if left > 1 and re.search(r"^(Victory|Defeat) at tick ", text, re.M):
            return f"{path.stem} ended with an opponent still standing", paths
    return "", paths


def back(command, scratch, pair):
    guest = at(300, BACK) | at(600, JOIN)
    room = ("^Kingdoms game .* match ", "^OA screen battlemenumulti")
    playing = "^Tick 300: "
    return scene(command, scratch, pair, None, guest,
                 (r"^Kingdoms player guest left the room\.", "^Kingdoms seat 1 guest ", playing),
                 (*room, "^OA screen selectgame", *room, "^Kingdoms seat 0 guest ", playing))  # fmt: skip


def lost(command, scratch, pair):
    guest = at(lan.ACT, lan.with_ctrl(lan.MONARCH), lan.with_ctrl(lan.DESTRUCT))
    # The recording's name has the map's as the room shows it.
    recorded = r"^This game is being recorded as [0-9 -]+ Abnar's Terrace\.$"
    return scene(command, scratch, pair, None, guest,
                 (recorded, "^Victory at tick ", VICTORY),
                 ("^Defeat at tick ", DEFEAT),
                 ((f"^{LIST}[^$]*{LIST}",), ()))  # fmt: skip


def gone(command, scratch, pair):
    """Two of three guests leave, one after the other, while boxes list them."""
    names = "anna", "bert", "cora"
    # They join two seconds apart, so the rows have them in this order.
    join = click(*JOIN_BUTTONS[2])
    named = [{NAME_FRAME: type_keys("\t" + name), JOIN_FRAME: [], JOIN_FRAME + 120 * turn: join}
             for turn, name in enumerate(names)]  # fmt: skip
    host = at(lan.ACT, MENU, CONTROL) | at(lan.ACT + 700, NOTICE_OK, SECOND_BOOT, OK)
    host |= at(lan.ACT + 1700, NOTICE_OK, YES, ESCAPE)
    anna = at(lan.ACT + 120, MENU, EXIT, LEAVE)
    bert = at(lan.ACT, DIPLOMACY_KEY) | at(lan.ACT + 700, NOTICE_OK, ESCAPE)
    cora = at(lan.ACT + 1100, MENU, EXIT, LEAVE)
    dropped = re.compile(r"^Kingdoms dropped player (\w+) at tick (\d+)\.$", re.M)

    def lists(*players):
        """The rows a box shows, each beginning with its number and its player's name."""
        return r"[^[\n]*" + "".join(rf"\[{row} {name} [^]]*\][^[\n]*" for row, name in enumerate(players))

    def says(title):
        return f'says "{re.escape(REFILLED[title])}" Ok@437,284$'

    host_facts = (
        f"^Control opened at tick {lists(*names)}$",
        f"^Control filled again at tick {lists('bert', 'cora')}{says('Control')}",
        "^Control OK at ",
        r"^Control BootPlayer at .*\[1 cora BootPlayer@\d+,\d+=4\]$",
        '^Control Ok at .* asks "[^"]*cora[^"]*" Yes@',
        f"^Control filled again at tick {lists('bert')}{says('Control')}",
        '^Control OK at .* asks "[^"]*cora[^"]*" Yes@',
        "^Control Yes at ",
        "^Control closed at ",
    )
    # Bert's game seats the two who were there before him in the order its session lists them.
    bert_facts = (
        f"^Diplomacy opened at tick (?:{lists('host', 'anna', 'cora')}|{lists('anna', 'host', 'cora')})$",
        f"^Diplomacy filled again at tick {lists('host', 'cora')}{says('Diplomacy')}",
        "^Diplomacy OK at ",
        "^Diplomacy closed at ",
    )

    def played_on(path):
        """Whether a game has gone on for a while after the second player left."""
        text = text_of(path)
        gone, ticks = dropped.findall(text), lan.TICK.findall(text)
        return len(gone) == 2 and bool(ticks) and int(ticks[-1]) - int(gone[1][1]) >= 300

    def finished(first, _anna, second, _cora):
        return not ordered(first, host_facts) and all(map(played_on, (first, second)))

    problem, paths = lan.battle(
        command, scratch, pair, finished, host, named[0] | anna,
        more_guests=(named[1] | bert, named[2] | cora),
    )  # fmt: skip
    for path, facts in ((paths[0], host_facts), (paths[2], bert_facts)) if len(paths) == 4 else ():
        if missing := ordered(path, facts):
            return f"{path.stem} is missing {missing!r}", paths
    if problem:
        return problem, paths
    for path in (paths[0], paths[2]):
        if [name for name, _tick in dropped.findall(text_of(path))] != ["anna", "cora"]:
            return f"{path.stem} dropped {dropped.findall(text_of(path))}", paths
        if re.search("^(Victory|Defeat) at tick ", text_of(path), re.M):
            return f"the battle ended for {path.stem}", paths
    return "", paths


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    scenes = {"menu": menu, "control": control, "leave": leave, "back": back, "lost": lost, "three": three,
              "gone": gone, "room": room, "watching": watching, "host": host_leaves,
              "host-computer": lambda *args: host_leaves(*args, players=3),
              "host-eight": lambda *args: host_leaves(*args, players=8)}  # fmt: skip
    # Only Linux gives each game an address of its own.
    with ThreadPoolExecutor(len(scenes) if sys.platform.startswith("linux") else 1) as pool:
        runs = {name: pool.submit(part, command, args.scratch / name, pair)
                for pair, (name, part) in enumerate(scenes.items(), 8)}  # fmt: skip
        results = {name: run.result() for name, run in runs.items()}
    for name, (problem, paths) in results.items():
        print(f"{name}: {problem or 'as it should be'}")
        for path in paths if problem else ():
            lines = [line for line in text_of(path).splitlines() if " frame " not in line]
            print(f"--- {path}\n" + "\n".join(lines[-40:]))
    if any(problem for problem, _paths in results.values()):
        sys.exit(1)


if __name__ == "__main__":
    main()
