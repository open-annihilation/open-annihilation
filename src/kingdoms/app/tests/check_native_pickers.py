#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Choose mutators and brains in Kingdoms' battle rooms and play the choices.

The mutators and the brain sit in an isolated user folder, and every choice is
made from the main menu with the pointer and keys:

- Play the Machine: a mutator, and for the computer player a brain with a level
  and an option that are not its defaults. The match that Play starts reports
  all of them and the seat plays its brain;
- the same pickers closed with CANCEL leave nothing in the match;
- a local computer player's button offers the brain that comes with the game,
  and shows it once chosen. An installed brain's name and level also show for a
  guest without the brain at both sizes;
- the buttons speak the language the command line names, as the room does;
- two machines, the host's list chosen before the guest joins;
- two machines, the host's list changed once the guest is in the room, and then
  twice in one frame, so that the guest cannot answer in between. The room stays
  open and both machines play the last list.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

from battle_steps import ppm_pixel
import check_native_fark as fark
import kingdoms_lan as lan
from check_native_game_search import listed
from check_native_lan_captures import start_guest
from kingdoms_lan import click, native_offline

SCRIPT = """function mutate(ctx)
  return {{
    units = function(units, ctx)
      ctx.kingdoms:weapon("ARAKING", 1).range = {range}
    end
  }}
end
"""

MANIFEST = """oamut: 1
id: {id}
name: "{name}"
version: "1.0"
author:
  name: "Keep"
tags: ["gameplay"]
works-with: ["*"]
layers: ["units"]
"""

# The range each mutator gives the monarch's first weapon, which the match reports.
MUTATORS = {"keep-range": ("Keep Range", 40), "wide-range": ("Wide Range", 60)}

BRAIN = """oabrain: 1
id: ridge-walker
name: "Ridge Walker"
version: "1.0"
author:
  name: "Keep"
description: "Walks."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: patrol
    name: "Patrol"
    difficulty: easy
  - id: second
    name: "Second"
    difficulty: hard
options:
  hold:
    type: toggle
    label: "Hold"
    default: false
entry: brain.lua
"""

PLAY_THE_MACHINE = click(121, 298)
PLAY, PREVIOUS = click(563, 432), click(80, 432)
# The buttons over a room, and the controls of the two pickers at 640x480.
MUTATORS_BUTTON = click(494, 255)
BRAIN_BUTTON = click(391, 93)
HINT_PLACE = (208, 450, 224, 30)  # the line under the room, which names the brain pointed at
FIRST_ON, FIRST_OFF = click(530, 170), click(504, 170)  # the first row's switch
OTHER_ON = click(530, 220)  # the switch of the first row not played, under one that is
USE_MUTATORS, CANCEL_MUTATORS = click(509, 377), click(435, 377)
DOWN, RIGHT = lan.key((81, 0x40000051)), lan.key((79, 0x4000004F))
UP = lan.key((82, 0x40000052))
ENTER, ESCAPE = lan.key((40, 13)), lan.key((41, 27))
# The menu lists the built-in player, Classic Kingdoms, which comes with the game, and the
# installed brain: that one is two rows below the first.
TO_INSTALLED, TO_BUILT_IN = [DOWN, DOWN], [UP, UP]
BRAIN_DETAILS = click(372, 384)
SECOND_LEVEL, HOLD_ON = click(175, 205), click(114, 257)
BRAIN_BACK = click(440, 384)
USE_BRAIN = click(511, 384)

MATCH = re.compile(r"^Mutators: ARAKING weapon 1 range (\d+), .*loadout (\{.*\})", re.M)
TAKEN = re.compile(r"^Kingdoms host loadout: .*, (\d+) mutators, (\w+)$", re.M)
CHANGE = 900  # the host's change, fifteen seconds in, once the guest is in the room
MANY_FRAMES = 10_000_000  # the most --frames takes; the check stops the games itself


def text_of(path):
    return path.read_text(encoding="utf-8", errors="replace")


def install(user, brain):
    """Writes the two mutators, and the brain when asked, into a user folder."""
    for name, (title, reach) in MUTATORS.items():
        package = user / "Mutators" / name
        package.mkdir(parents=True)
        (package / "oamut.yaml").write_text(MANIFEST.format(id=name, name=title), encoding="utf-8")
        (package / "mutator.lua").write_text(SCRIPT.format(range=reach), encoding="utf-8")
    if brain:
        package = user / "Brains" / "ridge-walker"
        package.mkdir(parents=True)
        (package / "oabrain.yaml").write_text(BRAIN, encoding="utf-8")
        (package / "brain.lua").write_text("return {}\n", encoding="utf-8")


def alone(command, folder, steps, *arguments, brain=True, after=6):
    """The report of a run that takes one step every other frame from the main menu."""
    install(folder / "user", brain)
    preferences = native_offline.ensure(folder / "preferences.conf")
    events = folder / "input.json"
    lan.script(events, {2 + 2 * at: step for at, step in enumerate(steps)})
    display = [] if "--resolution" in arguments else ["--headless-check"]
    launched = [*command, *display, "--preferences-file", str(preferences),
                "--user-folder", str(folder / "user"), "--input-events", str(events),
                "--frames", str(2 * len(steps) + after), *arguments]
    env = dict(os.environ, **native_offline.folders_in(folder), **lan.DRIVERS)
    run = subprocess.run(launched, env=env, cwd=folder, timeout=240, capture_output=True,
                         encoding="utf-8", errors="replace", check=False)
    (folder / "run.log").write_text(run.stdout + run.stderr, encoding="utf-8")
    return f"the game ended with {run.returncode}" if run.returncode else "", run.stdout + run.stderr


def lacks(text, *words):
    return "".join(f"no '{word}'; " for word in words if word not in text)


def picks(command, folder):
    problem, report = alone(
        command, folder,
        [PLAY_THE_MACHINE, MUTATORS_BUTTON, FIRST_ON, USE_MUTATORS, BRAIN_BUTTON, *TO_INSTALLED,
         ENTER, BRAIN_BUTTON, DOWN, ENTER, BRAIN_DETAILS, SECOND_LEVEL, HOLD_ON, BRAIN_BACK, USE_BRAIN, PLAY],
        after=60,
    )  # fmt: skip
    problem = problem or lacks(
        report, "OA screen oa_mutator-picker", "OA screen oa_brain-picker", "Ready for play.",
        "brain match: seat 2 ridge-walker 1.0 level second", "brain match: seat 2 option hold true",
        "brain match: seat 2 playing",
    )  # fmt: skip
    played = MATCH.findall(report)
    if not problem and (len(played) != 1 or played[0][0] != "40" or "keep-range" not in played[0][1]):
        problem = f"the match played {played}"
    return problem


def cancels(command, folder):
    problem, report = alone(
        command, folder,
        [PLAY_THE_MACHINE, MUTATORS_BUTTON, FIRST_ON, CANCEL_MUTATORS, BRAIN_BUTTON, DOWN, ESCAPE, PLAY],
        after=60,
    )  # fmt: skip
    problem = problem or lacks(
        report, "OA screen oa_mutator-picker", "OA screen oa_brain-menu", "Ready for play."
    )
    for word in ("Mutators:", "brain match:", "Room mutators", "Room brain"):
        if word in report:
            problem += f"'{word}' after CANCEL; "
    return problem


def seat_levels(command, folder):
    """The same menu assigns a level to a local computer in either room."""
    def select(button):
        return [button, *TO_INSTALLED, ENTER, button, RIGHT, ESCAPE]

    for size in ("640x480", "1920x1080"):
        place = folder / size
        place.mkdir()

        problem, report = alone(command, place, [PLAY_THE_MACHINE, *select(BRAIN_BUTTON), PLAY],
                                "--resolution", size, after=60)
        problem = problem or lacks(report, f"window: {size} ",
                                   "brain match: seat 2 ridge-walker 1.0 level second",
                                   "brain match: seat 2 playing")
        if problem:
            return f"{size} skirmish: {problem}"
        steps = lan.live_steps(True, ready=600)
        moves = [click(*lan.COMPUTER_ROWS["join"]), *select(click(391, 115))]
        steps.update({300 + 4 * at: move for at, move in enumerate(moves)})
        problem, host, guest = room([*command, "--resolution", size], place / "lan", 3, steps,
                                    ("Kingdoms host listening",), brain=True)
        problem = problem or lacks(host, f"window: {size} ",
                                   "brain match: seat 3 ridge-walker 1.0 level second")
        if problem or "ridge-walker" in guest:
            return f"{size} network: {problem or 'guest played the host brain'}"
    return ""


def room_player(cleanup, native, home, user, size, name, addresses, *options, homes=None):
    """Open one player's connection and drive the menus up to the room, without pressing Ready."""
    host_address, guest_address = addresses
    home.mkdir(parents=True, exist_ok=True)
    args = ["--game", "kingdoms", "--resolution", size, "--user-folder", str(user), *options]
    address = guest_address if name == "guest" else host_address
    if name != "skirmish":
        steps = lan.live_steps(name == "host")
        lan.script(home / "join.json", {k: v for k, v in steps.items() if k < 120})
        args += ["--input-events", str(home / "join.json"), "--frames", str(MANY_FRAMES)]
    game = fark.automation.Game(
        native, os.environ["OA_KINGDOMS_GAME_DIR"], home, args, keeps_data=False,
        variables={"HOME": str(home), **(homes or {}), "OA_KINGDOMS_BIND_ADDRESS": address,
                   "OA_KINGDOMS_JOIN_ADDRESS": host_address},
    )
    cleanup.callback(game.stop)
    client = fark.connect(game)
    cleanup.callback(client.close)
    player = fark.Player(client, game)
    if name == "guest":
        player.until("the host's game", lambda _: listed(player, 1))
        player.reach("selectgame")
        client.ask("input", events=lan.type_keys("\tguest"))
        player.click(*lan.JOIN_BUTTONS[2])
    return player


def seat_labels(command, folder):
    """Read the third row's player in a skirmish, on the host and on a guest without the brain."""
    for size in ("640x480", "1920x1080"):
        host_address, guest_address = lan.addresses(5)
        with ExitStack() as cleanup:
            def open_room(name):
                home = folder / size / name
                install(home / "user", name != "guest")
                player = room_player(cleanup, command[0], home, home / "user", size, name,
                                     (host_address, guest_address))
                if name == "skirmish":
                    player.reach("mainmenu1")
                    player.click(121, 298)
                player.until(name + " room", lambda _: "oa.mutators" in fark.listed(player.client))
                return player

            def ink(player):
                """The words of the help line with the pointer on the computer's arrow."""
                left, top, width, height = HINT_PLACE
                player.client.ask("input", events=[{"kind": "pointer_move", "x": 391, "y": 115}])
                time.sleep(0.5)
                _, pixels = fark.pictured(
                    player.client, region=[left, top, width, height], space="game")
                bright = bytes(value > 200 for value in pixels[::3])
                return bright if any(bright) else b""

            def choose(player, level):
                player.click(391, 115)
                if level == "Built-in":
                    player.key(fark.UP)
                    player.key(fark.UP)
                    player.key(fark.ENTER)
                elif level == "Patrol":
                    player.key(fark.DOWN)
                    player.key(fark.DOWN)
                    player.key(fark.ENTER)
                else:
                    player.key(fark.RIGHT)
                    player.key(fark.ESCAPE)
                return ink(player)

            try:
                single = open_room("skirmish")
                single.click(*lan.COMPUTER_ROWS["join"])
                built_in = ink(single)
                patrol = choose(single, "Patrol")
                second = choose(single, "Second")
                if not all((built_in, patrol, second)):
                    return f"{size}: the help line named no computer player"
                if built_in == patrol or built_in == second or patrol == second:
                    return f"{size}: the help line did not follow the name and the level"
                host = open_room("host")
                guest = open_room("guest")

                def joined(_):
                    host.game.take_output()
                    return "Kingdoms guest loadout agrees" in host.game.lines

                host.until("guest agreement", joined)
                host.click(*lan.COMPUTER_ROWS["join"])
                host.until("host computer", lambda _: "oa.brain-seat.2" in fark.listed(host.client))
                # The two rooms' help lines stand at different heights, and a larger window scales
                # them differently, so the guest is compared with the host.
                hints = []
                for level in ("Patrol", "Second", "Built-in"):
                    expected = choose(host, level)
                    if not expected or expected in hints:
                        return f"{size}: the host did not draw the choice for {level}"
                    hints.append(expected)
                    guest.until(level, lambda _: ink(guest) == expected)
                    if "oa.brain-seat.2" in fark.listed(guest.client):
                        return f"{size}: the guest can change the host's computer"
            except fark.Failure as error:
                return f"{size}: {error}"
    return ""


def default_in_network(command, folder):
    """The default brain plays a new computer of a network room, but not one given the built-in player."""
    steps = lan.live_steps(True, ready=600)
    moves = [click(*lan.COMPUTER_ROWS["join"]), click(*lan.COMPUTER_ROWS["host"]),
             click(391, 137), *TO_BUILT_IN, ENTER]  # fmt: skip
    steps.update({300 + 4 * at: move for at, move in enumerate(moves)})
    problem, host, _guest = room(command, folder, 4, steps, ("Kingdoms host listening",), brain=True,
                                 options='"open-annihilation.brain.default" "ridge-walker"\n')
    problem = problem or lacks(host, "Room brain 4 builtin",
                               "brain match: seat 3 ridge-walker 1.0 level patrol")
    if not problem and "brain match: seat 4 ridge-walker" in host:
        return "the default brain took the seat given the built-in player"
    return problem


def button_shows(command, folder):
    """The brain that comes with the game is offered, and the help line names the one chosen."""
    pictures = []
    for name, answer in (("built-in", ESCAPE), ("classic", ENTER)):
        (folder / name).mkdir()
        picture = folder / name / "room.ppm"
        problem, report = alone(command, folder / name, [PLAY_THE_MACHINE, BRAIN_BUTTON, DOWN, answer, []],
                                "--snapshot", str(picture), brain=False)  # fmt: skip
        problem = problem or lacks(report, "OA screen oa_brain-menu")
        if problem:
            return f"{name}: {problem}"
        if ("Room brain 2 classic-kingdoms" in report) != (answer is ENTER):
            return f"{name}: the seat has the wrong player"
        pictures.append(picture.read_bytes())
    left, top, width, height = HINT_PLACE
    changed = [(x, y) for y in range(480) for x in range(640)
               if ppm_pixel(pictures[0], x, y) != ppm_pixel(pictures[1], x, y)]  # fmt: skip
    inside = [(x, y) for x, y in changed if left <= x < left + width and top <= y < top + height]
    if not changed or len(inside) != len(changed):
        return f"{len(inside)} of {len(changed)} changed pixels are in the help line"
    return ""


def speaks(command, folder):
    """--language shows the whole room, buttons included, as the same language stored does."""
    pictures = {}
    for name, stored, arguments in (
        ("english", "en", ()), ("stored", "de", ()), ("named", "en", ("--language", "german")),
    ):  # fmt: skip
        (folder / name).mkdir()
        preferences = native_offline.ensure(folder / name / "preferences.conf")
        with open(preferences, "a", encoding="utf-8") as file:
            file.write(f'"open-annihilation.language" "{stored}"\n')
        picture = folder / name / "room.ppm"
        problem, _report = alone(command, folder / name, [PLAY_THE_MACHINE, BRAIN_BUTTON[:1]], "--snapshot",
                                 str(picture), *arguments)  # fmt: skip
        if problem:
            return f"{name}: {problem}"
        pictures[name] = picture.read_bytes()
    if pictures["named"] != pictures["stored"]:
        return "the room of --language german differs from the one with German stored"
    left, top, width, height = HINT_PLACE
    if all(ppm_pixel(pictures["english"], x, y) == ppm_pixel(pictures["stored"], x, y)
           for y in range(top, top + height) for x in range(left, left + width)):  # fmt: skip
        return "the help line reads the same in German and in English"
    return ""


def wait_for(found, seconds, processes):
    """Polls until found() is true; false when the time runs out or a game has stopped."""
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if found() or any(process.poll() is not None for process in processes):
            return found()
        time.sleep(0.1)
    return False


def room(command, folder, number, steps, opened, *, brain=False, options=""):
    """Plays a host and a guest until both matches are on; the problem and the two logs.

    steps are the host's by frame, and opened are the lines of its log the
    guest waits for: the host's room shows once a guest is in it. The guest
    presses its lamp more than once, since the room does not take a press in
    the moment the host seats a computer.
    """
    host_address, guest_address = lan.addresses(number)
    games = []
    try:
        for name, buttons, address in (
            ("host", steps, host_address),
            ("guest", lan.live_steps(False), guest_address),
        ):
            install(folder / f"{name}-user", brain and name == "host")
            launch = lan.start if name == "host" else start_guest
            process, log, path = launch(
                [*command, "--user-folder", str(folder / f"{name}-user")], folder / name, name,
                buttons, [], {**lan.DRIVERS, "OA_KINGDOMS_BIND_ADDRESS": address,
                              "OA_KINGDOMS_JOIN_ADDRESS": host_address}, frames=MANY_FRAMES,
                options=options if name == "host" else "",
            )  # fmt: skip
            games.append((process, log, path))
            if name == "host" and not wait_for(
                lambda path=path: not lacks(text_of(path), *opened), 60, [process]
            ):
                return f"the host's log has {lacks(text_of(path), *opened)}", "", ""
        processes = [process for process, _log, _path in games]
        for _process, _log, path in games:
            if not wait_for(lambda path=path: "Ready for play." in text_of(path), 90, processes):
                return f"{path.stem} did not reach the battle", *(text_of(path) for *_, path in games)
        return "", *(text_of(path) for *_, path in games)
    finally:
        for process, log, _path in games:
            process.kill()
            process.wait()
            log.close()


def both_play(texts, name):
    """What is wrong unless both matches play this mutator alone."""
    others = [other for other in MUTATORS if other != name]
    for text in texts:
        played = MATCH.findall(text)
        if len(played) != 1 or int(played[0][0]) != MUTATORS[name][1] or name not in played[0][1] or any(
            other in played[0][1] for other in others
        ):
            return f"a match played {played}, not {name}"
    return ""


def set_before(command, folder):
    # Chosen in the room of Play the Machine, which the host then leaves.
    chosen = [PLAY_THE_MACHINE, MUTATORS_BUTTON, FIRST_ON, USE_MUTATORS, PREVIOUS]
    steps = {4 + 4 * at: step for at, step in enumerate(chosen)}
    steps |= {40 + frame: events for frame, events in lan.live_steps(True).items()}
    problem, host, guest = room(
        command, folder, 0, steps, ("Room mutators keep-range", "Kingdoms host listening")
    )
    if problem:
        return problem
    if TAKEN.findall(guest) != [("1", "taken")] or "answers an earlier list" in host:
        return f"the guest was sent {TAKEN.findall(guest)}"
    return both_play((host, guest), "keep-range")


def set_after(command, folder):
    # The second list adds a mutator and the third takes the first one off,
    # all in one frame: the guest's answer to the second comes after the third.
    twice = [*MUTATORS_BUTTON, *OTHER_ON, *USE_MUTATORS, *MUTATORS_BUTTON, *FIRST_OFF, *USE_MUTATORS]
    steps = {CHANGE: MUTATORS_BUTTON, CHANGE + 4: FIRST_ON, CHANGE + 8: USE_MUTATORS, CHANGE + 60: twice}
    steps |= {frame: events for frame, events in lan.live_steps(True).items()
              if frame < 60 or frame >= CHANGE + 120}  # fmt: skip
    problem, host, guest = room(command, folder, 1, steps, ("Kingdoms host listening",))
    if problem:
        return problem
    lists = re.findall(r"^Room mutators (.*)$", host, re.M)
    if lists != ["keep-range", "keep-range wide-range", "wide-range"]:
        return f"the host chose {lists}"
    if TAKEN.findall(guest) != [("0", "taken"), ("1", "taken"), ("2", "taken"), ("1", "taken")]:
        return f"the guest was sent {TAKEN.findall(guest)}"
    if host.count("Kingdoms guest loadout answers an earlier list") != 1:
        return "the host did not leave out the one late answer"
    return both_play((host, guest), "wide-range")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("game", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.game[1:] if args.game[:1] == ["--"] else args.game
    if not command:
        sys.exit("give the game after --")
    shutil.rmtree(args.scratch, ignore_errors=True)
    checks = (picks, cancels, seat_levels, seat_labels, default_in_network, button_shows, speaks,
              set_before, set_after)
    # Only Linux gives each game an address of its own.
    with ThreadPoolExecutor(len(checks) if sys.platform.startswith("linux") else 1) as pool:
        runs = []
        for each in checks:
            folder = args.scratch / each.__name__
            folder.mkdir(parents=True)
            runs.append((each.__name__, folder, pool.submit(each, command, folder)))
        results = [(name, folder, run.result()) for name, folder, run in runs]
    for name, folder, problem in results:
        print(f"{name}: {problem or 'passed'}")
        if problem:
            for path in sorted(folder.rglob("*.log")):
                lines = [line for line in text_of(path).splitlines()
                         if not line.startswith(("Kingdoms sent frame", "Kingdoms received frame"))]
                print(f"--- {path}\n" + "\n".join(lines[-60:]))
    return 1 if any(problem for *_, problem in results) else 0


if __name__ == "__main__":
    sys.exit(main())
