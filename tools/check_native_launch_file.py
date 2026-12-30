#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check a network game started from a launch, end to end.

Each game runs as a program of its own on the dummy SDL drivers, over
127.0.0.1, at a DirectPlay port the system chooses when the game binds
(--dplay-port 0), so the check runs beside anything else on this machine:

- --launch with an .oalaunch host file opens the battle room on the file's
  map and rules, seats the player and two computer players as the file says;
- -c with the same file, under another name, does the same;
- the same launch piped in on standard input, with no option, does the same;
- the same launch as options alone does the same;
- -c with a launcher's file opens the battle room on its map and rules, and
  the log names the two keys 3.1c does not read;
- -c with either file in a folder whose name has a space, the .oalaunch file
  apart and a launcher's file attached to -C, does the same: each argument
  is one word;
- -c with a bare name in the current folder, a file that names connect,
  creator and address as 3.1c reads them, and -b after it, hosts at once with
  the values 3.1c's battle room takes;
- a file whose metal is above the slider ends with status 2 and names the
  field, and an option above it names the option;
- -r ends with status 0 and says why, without opening a window;
- --list-content --json prints one JSON object and ends with status 0,
  without opening a window, and does so at once with an idle pipe as its
  standard input; it names the player's folder and the folder of a mod
  there; with --log-dir the object is still printed on standard
  output, as its only line, and the log does not hold it;
- the same list, for a copied game with expansions of both games recorded
  beside it, names Total Annihilation's alone;
- a launch whose map or mod is not installed, with the status lines on
  standard output, ends with status 2 before a window opens, and its status
  lines are hello and an exit line with reason refused and code 2;
- -n1:127.0.0.1 alone, with no launch, goes from the main menu through the
  provider list and the TCP/IP address to the game list of that address,
  as 3.1c does, and stays there for the player to choose a game.

The battle room's lines are read from the game's log (--log-dir), which is
where those lines are kept. The password in the file is never printed.
Every game keeps its preferences, its data and its log in the check's
scratch folder, and fetches no catalogue.
"""
import json
from pathlib import Path
import socket
import tempfile
import time

import native_check
from native_offline import Failure
from native_room import ADDRESS, Game, LINE_TIMEOUT, LoggedGame

# Seconds an idle pipe on standard input may hold a start up: the game waits
# a quarter of a second for its first byte; the rest is the start itself.
IDLE_PIPE_LIMIT = 60
RULES = ("multiplayer: battle room rules: commander ends, metal 1000, energy 1000, "
         "los true, mapping mapped, starts random, cheats off, watchers on, player limit 4")
LAUNCH_RULES = ("multiplayer: battle room rules: commander ends, metal 1000, energy 1000, "
                "units 250, los true, mapping mapped, starts random, cheats off, watchers on, "
                "player limit 4")
MAP_LINE = "multiplayer: battle room map: Acid Foursome"
ROOM_LINE = 'multiplayer: in the battle room of "Example game" as Commander'
SEATS_LINE = ("multiplayer: battle room seats: Commander core team 1 colour 2, "
              "AI:Commander arm team 2 colour 5 hard, AI:Commander core team 1 colour 1 easy")

YAML = """oalaunch: 1
game:
  role: host
  name: Example game
  password: secret
  player-limit: 4
  launcher-name: Ladder
  directplay:
    application-guid: "{99797420-F5F5-11CF-9827-00A0241496C8}"
player:
  name: Commander
  side: core
  team: 1
  colour: 2
map: "Acid Foursome"
rules:
  commander-death: ends
  metal: 1000
  energy: 1000
  unit-limit: 250
  line-of-sight: true
  mapping: mapped
  start-positions: random
  cheats: off
  watchers: on
  time-limit: 0
  lock-options: false
computer-players:
  - side: arm
    team: 2
    colour: 5
    difficulty: hard
  - side: core
    team: 1
    difficulty: easy
"""

# The same launch as options alone.
OPTIONS = [
    "--host", "--game-name", "Example game", "--game-password", "secret",
    "--player-limit", "4", "--launcher-name", "Ladder", "--side", "core", "--team", "1",
    "--colour", "2", "--map", "Acid Foursome", "--commander-death", "ends", "--metal", "1000",
    "--energy", "1000", "--unit-limit", "250", "--line-of-sight", "true", "--mapping", "mapped",
    "--start-positions", "random", "--cheats", "off", "--watchers", "on", "--time-limit", "0",
    "--computer-player", "arm:2:5:hard", "--computer-player", "core:1::easy",
]

INI = """[totala]
watching=2
mapmode=2
location=2
cheats=1
los=1
deathopt=2
metal=1000
energy=1000
lockOptions=0
playerlimit=4
pfs=0
session=Example game
provider=Launcher
mission=Acid Foursome
timelimit=0
registeredonly=0
tournment=1
tournament=1
"""

# A file that names connect, creator and address, with odd values 3.1c's
# battle room takes as it can: energy above the slider, a unit limit below it,
# a key it does not read; and -b after -c replaces the line of sight.
KEYS_INI = """[TotalA]
connect=TCPIP
creator=1
address=127.0.0.1
session="Example game"
mission=Acid Foursome
deathopt=3
los=1
metal=2500
energy=40000
maxunits=5
cheats=1
watching=2
mapmode=2
location=2
tournament=1
"""
KEYS_RULES = ("multiplayer: battle room rules: commander deathmatch, metal 2500, energy 10000, "
              "units 20, los permanent, mapping mapped, starts random, cheats off, watchers on, "
              "player limit 6")
KEYS_NOTE = "open-annihilation: keys.ini: tournament: not read, as 3.1c does not read them"
INI_NOTE = "totala.ini: tournment, tournament: not read, as 3.1c does not read them"
SPACED_INI_NOTE = "my launcher.ini: tournment, tournament: not read, as 3.1c does not read them"

# The preferences every game of the check starts with: no catalogue is
# fetched, so nothing leaves 127.0.0.1.
# The line the game logs as its window opens.
WINDOW_LINE = "open-annihilation: window: "

# A host whose map is not installed, and one whose mod is not, each with the
# status lines on standard output.
MISSING_MAP_YAML = """oalaunch: 1
game:
  role: host
  name: Example game
  password: secret
map: "Acid Foursum"
status:
  standard-output: on
"""
MISSING_MOD_YAML = """oalaunch: 1
game:
  role: host
  name: Example game
map: "Acid Foursome"
content:
  mod: ridge
status:
  standard-output: on
"""

BAD_YAML = """oalaunch: 1
game:
  role: host
  name: Example game
  password: secret
map: "Acid Foursome"
rules:
  metal: 250000
"""


def battle_room(native, game_dir, workdir, name, launch_arguments, rules=RULES, seats=None,
                piped=None, notes=()):
    """Starts a host from a launch and waits for its map, rules, seats and notes in the log.

    The enumeration port is 0, so the system chooses one when the game binds
    it. Probing a free port and releasing it first loses the race to another
    check on a parallel run, and the host never reaches the battle room.
    """
    game = LoggedGame(native, game_dir, workdir, name, [
        "--dplay-port", "0", "--player-name", "Commander", *launch_arguments], piped=piped)
    expected = [ROOM_LINE, MAP_LINE, rules] + ([seats] if seats else []) + list(notes)
    try:
        for line in expected:
            game.wait_in_log(line)
    finally:
        game.stop()
    if "secret" in game.output() or "secret" in game.log_text():
        raise Failure(f"{name} printed the password")
    for line in expected:
        print(f"{name}: {line}")


def run_to_end(native, game_dir, workdir, name, arguments, *, status=0, **options):
    """Runs a game that must end by itself with that status, and returns it."""
    game = Game(native, game_dir, workdir, name, arguments, served=False, **options)
    try:
        game.wait_end(status)
    finally:
        game.stop()
    return game


def check_bad_file(native, game_dir, workdir):
    """A metal value above the slider ends with status 2 and names the field."""
    path = workdir / "bad.yaml"
    path.write_text(BAD_YAML, encoding="utf-8")
    game = run_to_end(native, game_dir, workdir, "bad-file", ["--launch", str(path)], status=2)
    named = next((line for line in game.lines if "rules.metal" in line), None)
    if named is None:
        raise Failure("bad-file did not name rules.metal")
    if "secret" in game.output():
        raise Failure("bad-file printed the password")
    print(f"bad-file: {named}")
    option = run_to_end(native, game_dir, workdir, "bad-option", ["--host", "--metal", "20000"], status=2)
    if "--metal: 20000 is above 10000" not in option.output():
        raise Failure(f"bad-option did not name --metal:\n{option.output()}")
    print("bad-option: --metal: 20000 is above 10000")


def check_register(native, game_dir, workdir):
    """-r says this game needs no registration and ends with status 0, with no window."""
    game = run_to_end(native, game_dir, workdir, "register",
                      ["-s", "-r", "C:\\Games\\launcher", "-c", "game.ini"], skip_intro=False)
    line = next((line for line in game.lines if line.startswith("-r registers")), None)
    if line is None:
        raise Failure(f"register did not say why it ended:\n{game.output()}")
    print(f"register: {line}")


def check_list(native, game_dir, workdir):
    """--list-content --json prints the installed maps, mods and expansions.

    Its standard input is a pipe nothing is written to, which the game
    leaves after a short wait rather than holding the start up. A mod in the
    player's folder is listed with that folder, and the player's folder is
    named, so a launcher need not guess where they are.
    """
    user = workdir / "list-user"
    (user / "Mods" / "listed-folder").mkdir(parents=True)
    (user / "Mods" / "listed-folder" / "oamod.yaml").write_text(
        'oamod: 1\nid: listed-mod\nname: Listed Mod\nversion: "1"\n', encoding="utf-8")
    started = time.monotonic()
    game = run_to_end(native, game_dir, workdir, "list-content", ["--list-content", "--json"],
                      user_folder=user, piped="")
    took = time.monotonic() - started
    if took > IDLE_PIPE_LIMIT:
        raise Failure(f"an idle pipe held the start up for {took:.1f} s")
    if any(line.startswith(WINDOW_LINE) for line in game.lines):
        raise Failure(f"list-content opened a window:\n{game.output()}")
    listed = None
    for line in game.lines:
        if line.startswith("{") and '"maps"' in line:
            listed = json.loads(line)
            break
    if not isinstance(listed, dict):
        raise Failure("list-content printed no JSON object")
    for key in ("maps", "mods", "expansions"):
        if not isinstance(listed.get(key), list):
            raise Failure(f"list-content JSON has no {key} list")
    foursome = [
        item for item in listed["maps"]
        if item.get("shown-name") == "Acid Foursome" or item.get("key") == "Acid Foursome"
    ]
    if listed["maps"] and not foursome:
        raise Failure("list-content omitted Acid Foursome")
    for item in foursome:
        if item.get("players") != 4 or item.get("size") != "13 x 13":
            raise Failure(
                f"Acid Foursome is {item.get('players')} players, size {item.get('size')!r}"
            )
    def tail(path, parts):
        """The last parts of a path, whichever separator the game wrote."""
        return path.replace("\\", "/").rstrip("/").split("/")[-parts:]

    own = [item for item in listed["mods"] if item.get("id") == "listed-mod"]
    if len(own) != 1 or own[0].get("name") != "Listed Mod":
        raise Failure(f"list-content did not list the player's mod: {listed['mods']}")
    if tail(own[0].get("folder") or "", 3) != ["list-user", "Mods", "listed-folder"]:
        raise Failure(f"the player's mod is listed in {own[0].get('folder')!r}")
    if tail(listed.get("user-folder") or "", 1) != ["list-user"]:
        raise Failure(f"list-content names the player's folder {listed.get('user-folder')!r}")
    shown = foursome[0] if foursome else {"players": None, "size": None}
    print(
        f"list-content: {len(listed['maps'])} maps, {len(listed['mods'])} mods, "
        f"{len(listed['expansions'])} expansions; "
        f"Acid Foursome players {shown.get('players')} size {shown.get('size')!r}"
    )


def run_apart(native, game_dir, workdir, name, arguments):
    """Runs a game to its end, its standard output and standard error read apart.

    The game logs to a folder of its own (--log-dir). Returns the exit
    status, the lines of standard output and the text of the log.
    """
    user, data, logs = (workdir / f"{name}-{part}" for part in ("user", "data", "log"))
    for folder in (user, data, logs):
        folder.mkdir()
    result = native_check.play(
        native, game_dir, workdir, name, "--user-folder", user, "--data-dir", data,
        "--log-dir", logs, *arguments, status=None, timeout=LINE_TIMEOUT)
    log = "\n".join(path.read_text(encoding="utf-8", errors="replace")
                    for path in sorted(logs.glob("*.log")))
    return result.returncode, result.stdout.splitlines(), log


def status_objects(name, lines):
    """Reads each line of standard output as one JSON object; raises Failure otherwise."""
    objects = []
    for line in lines:
        try:
            objects.append(json.loads(line))
        except ValueError:
            raise Failure(f"{name} printed a line that is no JSON object: {line}") \
                from None
    return objects


def check_list_with_log(native, game_dir, workdir):
    """--list-content --json with --log-dir prints its object on standard output, its only line."""
    status, lines, log = run_apart(native, game_dir, workdir, "list-content-log",
                                   ["--list-content", "--json"])
    if status != 0:
        raise Failure(f"list-content-log exited with {status}, expected 0")
    if len(lines) != 1 or not lines[0].startswith("{"):
        raise Failure(f"list-content-log printed {len(lines)} lines, not its object alone")
    listed = json.loads(lines[0])
    if not isinstance(listed.get("maps"), list) or not listed["maps"]:
        raise Failure("list-content-log listed no maps")
    if '"maps"' in log:
        raise Failure("list-content-log wrote its object into the log")
    if WINDOW_LINE in log:
        raise Failure(f"list-content-log opened a window:\n{log}")
    print(f"list-content-log: one line of standard output, {len(listed['maps'])} maps; "
          "the log holds no listing and no window")


def check_list_by_game(native, game_dir, workdir):
    """--list-content leaves out what the player has installed for Kingdoms."""
    player = workdir / "both-games"
    game = player / "Games" / "totala"
    game.parent.mkdir(parents=True)
    game.symlink_to(game_dir, target_is_directory=True)
    for base, bundle, names in (
            ("totala", "campaign", ('totala4.hpi', 'Data/3.zrb', 'Data/4.zrb')),
            ("kingdoms", "kingdoms-boneyards", ("Boneyards/version.txt",))):
        folder = player / "Expansions" / base / bundle
        folder.mkdir(parents=True)
        files = "".join(f"file {name}\nsize 1\nmodified 0\nsha256 {'0' * 64}\n" for name in names)
        (folder / ".oa-content").write_text(
            f"oa-content 1\nbundle {bundle}\nsource check\n{files}", encoding="utf-8")
    status, lines, log = run_apart(native, game, workdir, "list-content-both",
                                   ["--list-content", "--json"])
    if status != 0 or len(lines) != 1:
        raise Failure(f"list-content-both exited with {status}: {lines}\n{log}")
    listed = [item.get("id") for item in json.loads(lines[0])["expansions"]]
    if listed != ["campaign"]:
        raise Failure(f"list-content-both listed the expansions {listed}")
    print(f"list-content-both: {listed} and nothing of Kingdoms")


def check_refused_launch(native, game_dir, workdir, name, text, field):
    """A launch whose map or mod is not installed ends with status 2 before a window opens,
    and its status lines end with exit, reason refused."""
    path = workdir / f"{name}.oalaunch"
    path.write_text(text, encoding="utf-8")
    status, lines, log = run_apart(native, game_dir, workdir, name,
                                   ["--dplay-port", "0", "-c", str(path)])
    if status != 2:
        raise Failure(f"{name} exited with {status}, expected 2")
    objects = status_objects(name, lines)
    events = [item.get("event") for item in objects]
    if events != ["hello", "exit"]:
        raise Failure(f"{name} wrote the status lines {events}, not hello and exit")
    if objects[1].get("reason") != "refused" or objects[1].get("code") != 2:
        raise Failure(f"{name} ended its status lines with {objects[1]}")
    refusal = next((line for line in log.splitlines() if f": {field}: " in line), None)
    if refusal is None:
        raise Failure(f"{name} did not log the refusal of {field}:\n{log}")
    if WINDOW_LINE in log:
        raise Failure(f"{name} opened a window before its refusal:\n{log}")
    if "secret" in log or "secret" in "\n".join(lines):
        raise Failure(f"{name} printed the password")
    print(f"{name}: exit 2, no window, {lines[-1]}")
    print(f"{name}: {refusal[refusal.rfind('/') + 1:]}")


STEADY_MANIFEST = """oabrain: 1
id: steady-commander
name: "Steady Commander"
version: "1.2"
author:
  name: "Ridge Testers"
description: "Holds the line."
tags: ["teaching"]
works-with: ["*"]
levels:
  - id: firm
    name: "Firm"
    difficulty: hard
"""

BRAIN_SCRIPT = "local hooks = {}\nreturn hooks\n"
LAUNCH_PUTS = "brains: the launch puts steady-commander on player"


def install_steady(user):
    """Writes steady-commander under the scratch player's Brains folder."""
    folder = user / "Brains" / "steady-commander"
    folder.mkdir(parents=True)
    (folder / "oabrain.yaml").write_text(STEADY_MANIFEST, encoding="utf-8")
    (folder / "brain.lua").write_text(BRAIN_SCRIPT, encoding="utf-8")


def check_launch_brain(native, game_dir, workdir):
    """A host option names an installed brain, and the battle room logs that it was seated."""
    user = workdir / "brain-host-user"
    user.mkdir()
    install_steady(user)
    game = LoggedGame(native, game_dir, workdir, "brain-host", [
        "--dplay-port", "0", "--player-name", "Commander", "--host",
        "--game-name", "Example game", "--map", "Acid Foursome",
        "--computer-player", "core:2::hard:steady-commander",
    ], user_folder=user)
    try:
        game.wait_in_log(LAUNCH_PUTS)
        game.wait_in_log(ROOM_LINE)
    finally:
        game.stop()
    print(f"brain-host: {LAUNCH_PUTS}")


def check_missing_brain(native, game_dir, workdir):
    """A brain that is not installed ends with status 2 before a window, and the log names it."""
    status, lines, log = run_apart(native, game_dir, workdir, "missing-brain", [
        "--dplay-port", "0", "--status-stdout", "--host", "--map", "Acid Foursome",
        "--computer-player", "core:2::hard:tide-keeper",
    ])
    if status != 2:
        raise Failure(f"missing-brain exited with {status}, expected 2")
    objects = status_objects("missing-brain", lines)
    events = [item.get("event") for item in objects]
    if events != ["hello", "exit"]:
        raise Failure(f"missing-brain wrote the status lines {events}, not hello and exit")
    if objects[1].get("reason") != "refused" or objects[1].get("code") != 2:
        raise Failure(f"missing-brain ended its status lines with {objects[1]}")
    combined = log + "\n" + "\n".join(lines)
    if "tide-keeper is not installed" not in combined:
        raise Failure(f"missing-brain did not name tide-keeper:\n{combined}")
    if "--computer-player brain" not in combined:
        raise Failure(f"missing-brain did not name --computer-player brain:\n{combined}")
    if WINDOW_LINE in combined:
        raise Failure(f"missing-brain opened a window:\n{combined}")
    print(f"missing-brain: exit 2, no window, {lines[-1]}")
    print("missing-brain: tide-keeper is not installed")


def check_transport(native, game_dir, workdir):
    """-n1:127.0.0.1 alone goes from the main menu to the game list of that address.

    The game asks for games at a port the check holds and never answers, and
    runs a fixed number of frames, which the screens take far fewer of.
    """
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as silent:
        silent.bind((ADDRESS, 0))
        port = silent.getsockname()[1]
        status, lines, _ = run_apart(native, game_dir, workdir, "transport", [
            "--status-stdout", "--frames", "300", "--dplay-port", str(port), f"-n1:{ADDRESS}",
        ])
    if status != 0:
        raise Failure(f"transport exited with {status}, expected 0")
    objects = status_objects("transport", lines)
    screens = [item.get("name") for item in objects if item.get("event") == "screen"]
    expected = ["main_menu", "mp_providers", "mp_tcp", "mp_game_list"]
    if screens != expected:
        raise Failure(f"-n1 alone showed the screens {screens}, not {expected}")
    if not objects or objects[-1].get("event") != "exit":
        raise Failure("transport did not end its status lines with exit")
    print("transport: -n1:127.0.0.1 alone showed " + ", ".join(screens))


def check(native, game_dir, workdir):
    """Runs each launch-file case; raises Failure when one differs."""
    launch_path = workdir / "host.oalaunch"
    launch_path.write_text(YAML, encoding="utf-8")
    renamed_path = workdir / "host-settings.ini"
    renamed_path.write_text(YAML, encoding="utf-8")
    ini_path = workdir / "totala.ini"
    ini_path.write_text(INI, encoding="utf-8")
    battle_room(native, game_dir, workdir, "launch-host", ["--launch", str(launch_path)],
                LAUNCH_RULES, SEATS_LINE)
    battle_room(native, game_dir, workdir, "c-launch-host", ["-c", str(renamed_path)],
                LAUNCH_RULES, SEATS_LINE)
    battle_room(native, game_dir, workdir, "piped-host", [], LAUNCH_RULES, SEATS_LINE,
                piped=YAML)
    battle_room(native, game_dir, workdir, "options-host", OPTIONS, LAUNCH_RULES, SEATS_LINE)
    battle_room(native, game_dir, workdir, "ini-host", ["-c", str(ini_path)], notes=[INI_NOTE])
    # A path with a space in it, as a launcher's folder or a player's often
    # has, is one argument, and -c reads it whole.
    spaced = workdir / "Launch Files"
    spaced.mkdir()
    spaced_launch = spaced / "host game.oalaunch"
    spaced_launch.write_text(YAML, encoding="utf-8")
    spaced_ini = spaced / "my launcher.ini"
    spaced_ini.write_text(INI, encoding="utf-8")
    battle_room(native, game_dir, workdir, "spaced-launch-host", ["-c", str(spaced_launch)],
                LAUNCH_RULES, SEATS_LINE)
    battle_room(native, game_dir, workdir, "spaced-ini-host", ["-C" + str(spaced_ini)],
                notes=[SPACED_INI_NOTE])
    # A bare name is read from the current folder, which is the scratch folder.
    (workdir / "keys.ini").write_text(KEYS_INI, encoding="utf-8")
    battle_room(native, game_dir, workdir, "keys-host", ["-c", "keys.ini", "-b", "permlos"],
                KEYS_RULES, notes=[KEYS_NOTE])
    check_bad_file(native, game_dir, workdir)
    check_register(native, game_dir, workdir)
    check_list(native, game_dir, workdir)
    check_list_with_log(native, game_dir, workdir)
    check_list_by_game(native, game_dir, workdir)
    check_refused_launch(native, game_dir, workdir, "missing-map", MISSING_MAP_YAML, "map")
    check_refused_launch(native, game_dir, workdir, "missing-mod", MISSING_MOD_YAML, "content.mod")
    check_launch_brain(native, game_dir, workdir)
    check_missing_brain(native, game_dir, workdir)
    check_transport(native, game_dir, workdir)


def main():
    args = native_check.arguments(__doc__)
    with tempfile.TemporaryDirectory(prefix="native-launch-file-", dir=args.scratch_root) as scratch:
        check(args.native, args.game_dir, Path(scratch))
    print("launch file check: --launch, -c, a pipe and the options opened the battle room on "
          "Acid Foursome with the launch's rules and seats, -c read a launcher's file and a "
          "file of 3.1c's keys as 3.1c reads them, -c and -C read both from a folder whose "
          "name has a space, a bad file and a bad option exited 2, -r "
          "exited 0, --list-content --json parsed beside an idle pipe and alone on standard "
          "output beside --log-dir with no window, a missing map and a missing mod exited 2 "
          "with no window and an exit line, a host named steady-commander and the log said "
          "the launch put it on a player, tide-keeper was refused before a window, and -n1 "
          "alone opened the game list")


if __name__ == "__main__":
    native_check.run(main, "launch file check")
