#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A network battle's menu, its statistics and the list of games after it.

Each scene is a host and a guest who meet through the installed menus.

- Room: both players open Options, cancel it and press Escape again. Both stay.
- Watching: a guest watches two others play, without a starting place or an army.
- Menu: the Diplomacy button opens the box the D key opens, over the menu, and
  Escape goes back to the battle. The guest's Control button opens nothing.
- Control: the host opens Control from the menu, lights the guest's lamp,
  presses Ok and answers Yes, all with the right button. The guest is put out of the battle. The host's
  battle goes on to its victory.
- Three: the same with two guests. The one put out sees the statistics, and the
  host and the other guest play on.
- Leave: the guest leaves with Exit and Main Menu. It goes to the main menu and
  sees no statistics. The host sees its own after its victory. Proceed goes to
  the list of games, and Host Game there still opens a room.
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
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
import re
import shutil
import sys

import check_native_lan_captures as lan
from check_native_lan_beaten import DROPPED, SEATED, handover_problem
from check_native_lan_computers import ROSTER
from check_native_lan_match import DIGEST, ENDED
from check_native_lan_players import LOCAL, PLAY_ON
from check_native_lan_queued_buildings import recorded_ticks, watched
from kingdoms_lan import COMPUTER_ROWS, HOST_BUTTONS, JOIN_BUTTONS, SEAT, click, key, text_of

MENU, DIPLOMACY_KEY, ESCAPE = key((58, 1073741882)), key((7, 100)), key((41, 27))
# The battle menu's buttons, with the menu in the middle of a 512 by 432 battlefield.
EXIT, DIPLOMACY, CONTROL = click(256, 205), click(340, 205), click(424, 205)
LEAVE = click(301, 201)  # Main Menu, in the middle of the exit menu
BOOT, OK, YES = click(323, 112), click(336, 350), click(438, 284)
PROCEED = click(552, 432)
NOTICE_OK = click(437, 284)
SECOND_BOOT = click(323, 135)  # the lamp of the second row
HOST_GAME = click(*HOST_BUTTONS[1])
BACK = click(77, 435)
VICTORY, DEFEAT = "^Opened guis/Victory[A-Z]*.gui", "^Opened guis/Defeat.gui"  # each side has its own victory
LIST = "Multiplayer screen selectgame"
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


def scene(command, scratch, pair, host, guest, host_facts, guest_facts, never=((), ()), cues=()):
    """Plays one battle until both logs have their facts in order."""
    problem, paths = lan.battle(
        command, scratch, pair,
        lambda *logs: not any(map(ordered, logs, (host_facts, guest_facts))), host, guest, cues=cues,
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
    steps = at(lan.ACT, MENU, DIPLOMACY, ESCAPE, DIPLOMACY_KEY, ESCAPE)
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


def with_right(presses):
    """The same click with the mouse's right button."""
    move, press, release = presses
    return [move, dict(press, button="right"), dict(release, button="right")]


def control(command, scratch, pair):
    steps = at(lan.ACT, MENU, *map(with_right, (CONTROL, BOOT, OK, YES)))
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
    host = at(lan.ACT + AFTER, PROCEED, HOST_GAME)
    after = ("^Opened the list of games", f"^{LIST}", "^Multiplayer screen (?!selectgame)")
    return scene(command, scratch, pair, host, steps,
                 ("^Victory at tick ", VICTORY, *after),
                 ("^OA screen multiplayerexitmenu", "^OA screen mainmenu1"),
                 ((), (DEFEAT, "^Opened the list of games")))  # fmt: skip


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
        problem = handover_problem(text, heir, ["host", *computers])
        if problem:
            return f"{path.stem} {problem}", paths
        if left > 1 and re.search(r"^(Victory|Defeat) at tick ", text, re.M):
            return f"{path.stem} ended with an opponent still standing", paths
    return "", paths


def back(command, scratch, pair):
    # The list asks for the name again after a room.
    cues = (*lan.joins(1), (1, 300, 1, BACK), *lan.joins(1))
    room = ("^Kingdoms game .* match ", "^OA screen battlemenumulti")
    playing = "^Tick 300: "
    return scene(command, scratch, pair, None, None,
                 (r"^Kingdoms player guest left the room\.", "^Kingdoms seat 1 guest ", playing),
                 (*room, "^OA screen selectgame", *room, "^Kingdoms seat 0 guest ", playing), cues=cues)  # fmt: skip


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
    host, anna, bert, cora = range(4)
    by_cue = {lan.READY: []}

    def leaves(player):
        return ((player, "^F2Menu at .* opened at ", player, EXIT),
                (player, "^Exit menu at .* opened at ", player, LEAVE))  # fmt: skip

    # Four games do not draw at one pace, so each press waits for what it answers.
    cues = (
        # They sit down one after the other, so the rows have them in this order.
        *(cue for player, name in enumerate(names, anna) for cue in lan.joins(player, name)),
        *((host, "^Kingdoms guest loadout agrees$", player, ()) for player in (anna, bert, cora)),
        *((player, lan.READY, player, click(*JOIN_BUTTONS[-1])) for player in (anna, bert, cora)),
        (host, lan.ACT, host, MENU),
        (host, "^F2Menu at .* opened at ", host, CONTROL),
        (host, "^Control opened at ", bert, DIPLOMACY_KEY),
        (bert, "^Diplomacy opened at ", anna, MENU),
        *leaves(anna),
        (host, "^Control filled again at ", host, NOTICE_OK),
        (host, "^Control OK at ", host, SECOND_BOOT),
        (host, "^Control BootPlayer at ", host, OK),
        (host, "^Control Ok at ", host, ()),
        (bert, "^Diplomacy filled again at ", bert, NOTICE_OK),
        (bert, "^Diplomacy OK at ", bert, ESCAPE),
        (bert, "^Diplomacy closed at ", cora, MENU),
        *leaves(cora),
        (host, "^Control filled again at ", host, NOTICE_OK),
        (host, "^Control OK at ", host, YES),
        (host, "^Control Yes at ", host, ESCAPE),
    )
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
        command, scratch, pair, finished, None, by_cue, more_guests=(by_cue, by_cue), cues=cues
    )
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


def samples(text):
    """Unit checksums at the regular tick reports."""
    return {int(tick): digest for digest, tick in re.findall(r"^Battle Unit digest (.+) at tick (\d+)\.$", text, re.M)}


def replay(command, path, steady):
    """Play this machine's recording to its last update and compare it with the live battle."""
    folder = path.parent
    scene, name = folder.parent.name, folder.name
    # A battle played with a mod is watched with it too.
    if (folder.parent / "mod").is_dir():
        command = [*command, "--mod-dir", str(folder.parent / "mod")]
    ticks = recorded_ticks(command, folder.parent, name)
    result = watched([*command, "--trace-digest", str(folder / "watch.trace")], folder.parent, name, ticks)
    label = f"{scene}/{name}"
    ended = ENDED.findall(result.stdout)
    final = DIGEST.findall(result.stdout)
    if result.returncode or len(ended) != 1 or int(ended[0][0]) != ticks or len(final) != 1:
        return f"{label} did not play to tick {ticks}: {ended} {result.stderr}"
    live = text_of(path)
    colours = sorted((player, colour) for player, _id, colour, _group in ROSTER.findall(live))
    seated = re.findall(r"^Recorded player (.+): .+, colour (\d+), slots ", result.stdout, re.M)
    if not colours or sorted(seated) != colours:
        return f"{label} seated {seated}, expected {colours}"
    expected = {tick: digest for tick, digest in steady.items() if tick <= ticks}
    played = samples(result.stdout)
    if not expected or any(played.get(tick) != digest for tick, digest in expected.items()):
        return f"{label} played {played}, expected {expected}"
    # These survivors stand still through the last saved updates.
    if scene == "watching" or (scene == "host-computer" and name != "host"):
        last = samples(live)
        if final != [f"{last[max(last)]} at tick {ticks}"]:
            return f"{label} ended with {final}, expected {last[max(last)]}"
    if scene == "host-computer":
        # Each starting placement goes to both other machines, but belongs in the file once.
        data = next(folder.rglob("*.tkd")).read_bytes()
        placements = re.findall(
            r"^Kingdoms sent frame [0-9a-f]{8}06[0-9a-f]+ sealed ([0-9a-f]+)", live.partition("Tick 100:")[0], re.M
        )
        if not placements or any(data.count(bytes.fromhex(packet)) != 1 for packet in set(placements)):
            return f"{label} did not save one copy of each placement: {placements}"
    print(f"Played {label}: {final[0]}, matched {len(expected)} live checksums through tick {max(expected)}")
    return ""


def check_replays(command, results):
    """Play each participant's file, including the watcher's, after the games have closed."""
    with ThreadPoolExecutor(6) as pool:
        runs = []
        for problem, paths in results.values():
            if problem:
                continue
            # Movement updates reach the machines on different ticks, and a recording's
            # on others again, so at either end of a stretch in which the live machines
            # agree a unit may still move. Compare every tick report inside one.
            common = set.intersection(*(set(samples(text_of(path)).items()) for path in paths))
            steady = {tick: digest for tick, digest in common
                      if {(tick - 100, digest), (tick + 100, digest)} <= common}  # fmt: skip
            runs.extend(pool.submit(replay, command, path, steady) for path in paths)
        problems = [problem for run in runs if (problem := run.result())]
    if problems:
        sys.exit("\n".join(problems))


def run_scenes(scenes, pairs):
    """Run the selected battles and check each participant's recording."""
    parser = argparse.ArgumentParser()
    parser.add_argument("--scene", choices=scenes)
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    results = {}
    with ThreadPoolExecutor(len(scenes) if sys.platform.startswith("linux") else 1) as pool:
        runs = {}
        for (name, part), pair in zip(scenes.items(), pairs, strict=True):
            if args.scene and args.scene != name:
                continue
            folder = args.scratch / name
            shutil.rmtree(folder, ignore_errors=True)
            print(f"{name}: starting", flush=True)
            runs[pool.submit(part, command, folder, pair)] = name
        for run in as_completed(runs):
            name = runs[run]
            problem, paths = results[name] = run.result()
            print(f"{name}: {problem or 'as it should be'}", flush=True)
            for path in paths if problem else ():
                lines = [line for line in text_of(path).splitlines() if " frame " not in line]
                print(f"--- {path}\n" + "\n".join(lines[-40:]), flush=True)
    check_replays(command, results)
    if any(problem for problem, _paths in results.values()):
        sys.exit(1)


def main():
    scenes = {"menu": menu, "control": control, "leave": leave, "back": back, "lost": lost, "three": three,
              "gone": gone, "room": room, "watching": watching, "host": host_leaves,
              "host-computer": lambda *args: host_leaves(*args, players=3),
              "host-eight": lambda *args: host_leaves(*args, players=8)}  # fmt: skip
    run_scenes(scenes, range(8, 8 + len(scenes)))


if __name__ == "__main__":
    main()
