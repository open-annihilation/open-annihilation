#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Everything a player reads in Kingdoms comes from the language pack.

A pack of made-up Cyrillic words is written for every text id and every file a
pack may replace (made_up_pack.py). The menus, a skirmish, a chapter, a room
and every War Room screen are then played with it, the War Room's and the network
battles' by the steps of their own checks, and each run lists the texts it draws. A text with a Latin
letter is not the pack's. ALLOWED names each one that may be there, with the
reason; any other fails the check, which prints them all.

usage: check_native_pack_texts.py OA_TOOL GAME [--keep FOLDER]
"""

import argparse
import collections
from concurrent.futures import ThreadPoolExecutor
import contextlib
import importlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import threading

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
YARDS = ROOT / "src/boneyards/kingdoms"
sys.path.insert(0, str(HERE))
import battle_steps  # noqa: E402
import made_up_pack  # noqa: E402
import native_offline  # noqa: E402
from kingdoms_lan import addresses  # noqa: E402
from battle_steps import click, darien_steps, key, scrolled, typed  # noqa: E402

SEATS = 16  # games played at once
ROOMS = threading.Lock()  # one host at a time holds a port of the machine

F1, F2, F4 = key(1073741882, 58), key(1073741883, 59), key(1073741885, 61)
ENTER, ESCAPE, TAB, PAUSE = key(13, 40), key(27, 41), key(9, 43), key(1073741896, 72)
CONTROL = key(1073742048, 224)
AWAY = [[{"kind": "pointer_move", "x": 5, "y": 5}], None]
NAME, CHAT = "Йорд", "Привет, Йорд!"  # what the player types: no Latin letter

# The War Room's checks, whose steps are played here with the pack.
SHOWN = "by-{}/tests/{}"
WAR_ROOM = {
    "check_native_warroom_entry": {
        "at": "warroom/tests", "replay": "kingdoms_warroom_entry", "refused": "kingdoms_warroom_refused",
        "battles": "kingdoms_battles"},
    "check_native_houses": {
        "at": "warroom/tests", "replay": "kingdoms_houses", "create": "kingdoms_house_create",
        "no-side": "kingdoms_no_side"},
    "check_native_house_members": {"at": "warroom/tests"},
    "check_native_gatherings": {"at": "ui/screens/by-gatherings/tests", "replay": "kingdoms_gatherings"},
    "check_native_crest_arrows": {"at": "ui/screens/by-houses/tests", "replay": "kingdoms_house_create"},
    "check_native_crusades": {"at": "ui/screens/by-meta/tests", "replay": "kingdoms_meta_console"},
    "check_native_news": {"at": "ui/screens/by-nni/tests", "replay": "kingdoms_news"},
    "check_native_biography": {"at": "ui/screens/by-profile/tests"},
    "check_native_war_console": {"at": "ui/screens/by-war/tests", "replay": "kingdoms_war_console"},
}

# Scenes of the checks of network battles, each a host and a guest.
NETWORK = (("check_native_network_menu", "menu"), ("check_native_network_menu", "control"),
           ("check_native_watch_question", "yes"))

# The texts that may hold a Latin letter, each by its reason.
ALLOWED = (
    (r"v\d[\w.]*", "a version number"),
    (r"v4\.0BB  Open Annihilation v\d+\.\d+\.\d+(-[\w.]+)?",
     "this build's name beside the game's version"),
    (r"H", "a letter the fonts are measured by, on no screen"),
    (r"CorePrime \(Alpha\)", "the server's own name"),
    (r".* Ctrl\+/", "the name of a key"),
    (r"\.\.\./.*", "the game's folder"),
    (r"Ridge\.ufo [^A-Za-z]*(/.*)?", "the name of a file and its folder"),
    # A folder of Windows, and a long folder for passing files, take rows of their own, and the
    # last row starts anywhere in the folder's name before ...\Total or after it.
    (rf"([A-Z]:\\|/var/folders/|{re.escape(tempfile.gettempdir())}/).*", "the game's folder"),
    (r"(([\w/]*[\\/])?(Total|otal|tal|al|l) )?Annihilation Kingdoms [^A-Za-z]*", "the end of a folder's name"),
    (r"[^A-Za-z]*[0-9 -]+ Abnar's Terrace\.", "the name of a recording's file"),
)
# The same for each part of a text between the pack's words.
ALLOWED_PARTS = (
    (r"The Realm|Harvest Home|Siege Lifted|The Arena", "a headline of the service's news"),
    (r"register\.coreprime\.net", "the address of a page"),
    (r"Darien\d", "the name of a film's file"),
    (r"Ruffus", "a name of the game's computer players"),
    (r"\+sortpeoplebyrank", "a command as the player types it"),
    (r"Walk|Dave|Eve|Finn|Bob|Carol|guest|match|oacheck|oa_check|secret|kirenna|kandra|kelda|vera|fenn|swamp|x|"
     r"locator|check@example\.org|House of Tests|Birch hall|For honour|A fine house|dawn|I will",
     "a name or a word that a player typed"),
    (r"Fall of Altus|adamantine gate", "a name a check gives a battle or a map"),
)

def control(letter):
    """Ctrl and a letter."""
    return [CONTROL[0], *key(ord(letter), ord(letter) - 93), CONTROL[1]]


def menu_scenes():
    """Every screen outside the War Room: its name, its steps and the menu it starts at."""
    battle = [None, click(121, 298), click(564, 137), click(563, 432), *[None] * 6]
    chosen = battle + [control("a"), None, [{"kind": "pointer_move", "x": 213, "y": 240}], None, None]
    games = [None, click(518, 300), None]
    host = [*games, click(495, 435), None, typed("Остров"), TAB, TAB, typed(NAME), ENTER, *[None] * 9]
    chapter = darien_steps() + [ENTER, None, None]
    options = [None, click(553, 434), None]
    help_over = lambda x, y: [[{"kind": "pointer_move", "x": x, "y": y}], None, None]
    scenes = {
        "main menu": [None, *help_over(121, 298), *help_over(320, 300), *help_over(500, 250), *help_over(553, 434)],
        "single player": [None, click(320, 300), None, *AWAY],
        "book": [None, click(320, 300), None, typed("Walk"), None, click(501, 374), None, None, None, *AWAY],
        "skirmish": [None, click(121, 298), None, *AWAY],
        "maps": [None, click(121, 298), click(564, 137), None, *AWAY],
        "settings": [None, click(604, 36), None, None, None],
        "battle": chosen,
        "orders": [*chosen, *[step for x in (543, 577, 612) for y in (167, 203, 238, 322, 362)
                              for step in help_over(x, y)]],
        "chat": [*chosen, ENTER, None, typed(CHAT), ENTER, None, None],
        "battle menu": [*battle, F1, None, *[step for x in (93, 177, 261, 345, 429) for step in help_over(x, 139)]],
        "battle options": [*battle, F1, None, click(106, 204), None, None],
        "exit menu": [*battle, F1, None, click(256, 204), None,
                      *[step for y in (164, 200, 236) for step in help_over(256, y)]],
        "leader board": [*battle, F4, None, None],
        "game information": [*battle, F2, None, None],
        "save": [*battle, F1, None, click(442, 204), None, typed(NAME), None, None],
        "load": [*battle, F1, None, click(442, 204), None, typed("walk"), None, click(430, 358), *[None] * 6, F1, None,
                 click(358, 204), None, *AWAY, click(100, 140), None, click(430, 330), *[None] * 3],
        "keys": [None, click(604, 36), None, scrolled(153, 229, -9) + click(153, 317),
                 scrolled(400, 229, -30) + click(510, 251), None, None, key(109, 16), None, None],
        "join": [None, click(518, 300), None, click(128, 420), None, None, typed("127.9.9.9"), ENTER, None, None, None],
        "paused": [*battle, PAUSE, None, None],
        "full map": [*battle, TAB, None, None],
        "defeat": [*battle, *chosen[len(battle):], control("d"), *[None] * 1500],
        "aims": darien_steps()[:3] + [click(562, 431), ESCAPE, None, None, None],
        "chapter": chapter, "chapter information": [*chapter, F2, None, None],
        "list of games": [*games, *AWAY], "host a game": [*games, click(495, 435), None, *AWAY],
        "room": host, "room chat": [*host, None, typed(CHAT), None, ENTER, None, None],
    }
    for page, x in (("interface", 207), ("music", 284), ("sound", 361), ("visual", 434)):
        scenes[f"{page} options"] = [*options, click(x, 138), None, *help_over(x, 138), *AWAY]
    return {**{name: (steps, None) for name, steps in scenes.items()},
            **{name: ([None, *AWAY, None], menu) for name, menu in (
                ("map chooser", "choosemap"), ("room of the menu", "battlemenumulti"),
                ("earlier main menu", "mainmenu"))}}


def drawn(report):
    """The texts a run lists."""
    return [json.loads(line.split(": ", 1)[1]) for line in report.splitlines()
            if line.startswith("Text drawn: ") and line.endswith('"')]


def install_pack(home, pack):
    """Put the packs where the game keeps the player's own; returns the arguments that name the folder.

    Windows finds that folder by the account and not by HOME, so the game is told of it there.
    It gets a copy of its own: hard links are one file, and Windows refuses to open that file
    for one game while the folder of another is being removed.
    """
    languages = home / "Open Annihilation" / "Languages"
    languages.parent.mkdir(exist_ok=True)
    windows = os.name == "nt"
    if not languages.exists():
        if windows:
            shutil.copytree(pack, languages)
        else:
            os.symlink(pack, languages)
    return ["--user-folder", str(languages.parent)] if windows else []


def play(command, name, steps, pack, out, options=(), script=None, preferences=None, kept_home=None,
         environment=None):
    """One run with the pack; returns its report and keeps the texts it drew in `out`."""
    with tempfile.TemporaryDirectory() as home:
        home = Path(kept_home or home)
        # A mod folder turns the War Room off, so the pack is one the player installed.
        options = [*options, *install_pack(home, pack)]
        inputs = home / "events.json"
        inputs.write_text(json.dumps({
            "list_texts": True, **(script or {}),
            "steps": [{"frame": at, "events": step} for at, step in enumerate(steps, 1) if step]}),
            encoding="utf-8")
        profile = native_offline.ensure(home / "preferences.conf")
        with profile.open("a", encoding="utf-8") as file:
            for option, value in (preferences or {}).items():
                print(json.dumps(option), json.dumps(str(value)), file=file)
        picture = home / "frame.ppm"
        run = subprocess.run(
            [*map(str, command), *map(str, options), "--language", made_up_pack.WORD,
             "--preferences-file", profile, "--frames", str(len(steps)), "--input-events", inputs,
             "--snapshot", picture],
            env=dict(environment or os.environ, HOME=str(home), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            capture_output=True, timeout=180, check=False)
        report = run.stdout.decode("utf-8", "replace")
        texts = drawn(report)
        if run.returncode or not texts:
            problem = run.stderr.decode("utf-8", "replace")[-600:]
            sys.exit(f"{name} exited {run.returncode} and drew {len(texts)} texts\n{problem}")
        (out / f"{name.replace(' ', '-')}.json").write_text(json.dumps([name, texts]), encoding="utf-8")
        blank = b"P6\n640 480\n255\n" + bytes(640 * 480 * 3)
        return report, picture.read_bytes() if picture.exists() else blank


def play_check(name, game, pack, out):
    """Play the steps of a War Room check. Its pins are of the English screens and are not
    compared, so it may stop where one of them decides what it does next."""
    parts = WAR_ROOM[name]
    folder = YARDS / parts["at"]
    sys.path.insert(0, str(folder))
    counts = collections.Counter()

    def listed(command, scene, steps, _digest, *_facts, extra=(), display=None, menu=None,
               preferences=None, pictures=None, moves=(), notes=None, profile_home=None, **_pins):
        counts[scene] += 1
        script = {**({"menu": menu} if menu else {}), **(display or {})}
        if moves:
            script["moves"] = [{"tick": t, "slot": s, "x": x, "z": z} for t, s, x, z in moves]
        report, picture = play(command, f"{scene} {counts[scene]}", steps, pack, out, extra, script, preferences,
                               profile_home)
        if pictures is not None:
            pictures.append(picture)
        if notes is not None:
            notes.append("")
        return report

    battle_steps.check = listed
    arguments = [name, "--game", game]
    for option, replay in parts.items():
        if option != "at":
            [path] = YARDS.rglob(f"{replay}.replay")
            arguments += [f"--{option}", str(path)]
    sys.argv = arguments

    def going_on(part, called):
        def tried(*given, **named):
            try:
                return part(*given, **named)
            except SystemExit as stop:
                said = " ".join(str(stop).split())[:120]
                print(f"{called} stopped after {sum(counts.values())} runs: {said}", file=sys.stderr)
        return tried

    module = importlib.import_module(name)
    # One part's comparison does not keep the next part from being played.
    for part in [part for part in vars(module) if part.startswith("check_")]:
        if callable(getattr(module, part)):
            setattr(module, part, going_on(getattr(module, part), f"{name} {part}"))
    with contextlib.redirect_stdout(io.StringIO()):
        going_on(module.main, name)()


def play_network(name, scene, pair, game, pack, out):
    """Play a scene of a check of network battles; each of its games gets the pack."""
    module = importlib.import_module(name)
    # The question is in the pack's words.
    module.ASKED = r"^Watch question opened at tick \d+: "
    command = [game, "--game", "kingdoms", "--skip-intro", "--mute", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"]]
    start = subprocess.Popen
    subprocess.Popen = lambda arguments, *rest, **named: start(with_pack(arguments, game, pack), *rest, **named)
    with tempfile.TemporaryDirectory() as scratch:
        problem, _logs = getattr(module, scene)(command, Path(scratch) / scene, pair)
        if problem:
            print(f"{name} {scene}: {problem}", file=sys.stderr)
        for log in Path(scratch).rglob("*.log"):
            report = log.read_text(encoding="utf-8", errors="replace")
            texts = drawn(report)
            if len(texts) < 20:
                sys.exit(f"{name} {scene}: {log.stem} drew {len(texts)} texts\n{report[-600:]}")
            (out / f"{name}-{scene}-{log.stem}.json").write_text(
                json.dumps([f"{scene} of the network, {log.stem}", texts]), encoding="utf-8")


def with_pack(arguments, game, pack):
    """Turn a check's launch of the game into one with the pack that lists its texts."""
    if arguments[0] != game:
        return arguments
    inputs = Path(arguments[arguments.index("--input-events") + 1])
    script = json.loads(inputs.read_text(encoding="utf-8"))
    inputs.write_text(json.dumps({**script, "list_texts": True}), encoding="utf-8")
    home = Path(arguments[arguments.index("--preferences-file") + 1]).parent
    return [*arguments, *install_pack(home, pack), "--language", made_up_pack.WORD]


def service_words():
    """What the recorded service sends: the news, the gatherings, the names and the chat."""
    texts = [path.read_text(encoding="utf-8", errors="replace") for path in YARDS.rglob("*.replay")]
    # The biography that its check has a player write.
    sys.path[:0] = [str(YARDS / WAR_ROOM["check_native_biography"]["at"])]
    texts.append(importlib.import_module("check_native_biography").SEVEN + " Yes")
    return " ".join(" ".join(texts).split())


def reason(text, service, typed):
    """Why a text with a Latin letter may be there, or nothing."""
    for pattern, why in ALLOWED:
        if re.fullmatch(pattern, text):
            return why
    # The game's folder too takes rows of its own, broken at any place in its name.
    if "/" in text and text in os.environ.get("OA_KINGDOMS_GAME_DIR", ""):
        return "the game's folder"
    if any(word.startswith(text) for word in typed):
        return "part of a word while a player types it"

    def of_part(part):
        for pattern, why in ALLOWED_PARTS:
            if re.fullmatch(pattern, part):
                return why
        found = re.search(rf"(?<![A-Za-z]){re.escape(part)}(?![A-Za-z])", service, re.IGNORECASE)
        return "sent by the service" if found else None

    # What stands between the pack's words, without the marks of the sentence.
    parts = [" ".join(part.split()).strip(" .,?\u201c\u201d")
             for part in re.findall(r"[^\u0400-\u04ff<>:']+", text)]
    reasons = [of_part(part) for part in parts if re.search("[A-Za-z]", part)]
    return None if None in reasons else reasons[0]


def main():
    """Play every screen, or the steps of one check when this script calls itself."""
    parser = argparse.ArgumentParser()
    parser.add_argument("tool", type=Path)
    parser.add_argument("game", type=Path)
    parser.add_argument("--keep", type=Path, help="keep the pack and the lists of texts in this folder")
    parser.add_argument("--network", nargs=5, metavar=("CHECK", "SCENE", "PAIR", "PACK", "OUT"), help=argparse.SUPPRESS)
    parser.add_argument("--war-room", nargs=3, metavar=("CHECK", "PACK", "OUT"), help=argparse.SUPPRESS)
    options = parser.parse_args()
    options.game = options.game.resolve()
    if options.network:
        check, scene, pair, pack, out = options.network
        play_network(check, scene, int(pair), str(options.game), Path(pack), Path(out))
        return
    if options.war_room:
        check, pack, out = options.war_room
        play_check(check, str(options.game), Path(pack), Path(out))
        return
    data = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    with tempfile.TemporaryDirectory() as scratch:
        work = (options.keep or Path(scratch)).resolve()
        pack, out = work / "Languages", work / "texts"
        out.mkdir(parents=True)
        files = made_up_pack.text_files(options.tool, data)
        ids = made_up_pack.ids_of(files, ROOT / "docs/kingdoms/pack-words.md", data)
        made_up_pack.write_pack(pack / "ru", ids, made_up_pack.replaced_files(files, data),
                                ROOT / "languages/interface.tdf")
        command = [options.game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute",
                   "--seed", "7", "--game-dir", data]

        environment = dict(os.environ)

        def menu(scene):
            name, (steps, first) = scene
            hosts = name.startswith(("room", "host")) and first is None
            # On Linux a host has an address of its own, so the network battles go on beside it.
            place = dict(environment, OA_KINGDOMS_BIND_ADDRESS=addresses(20)[0]) if hosts else environment
            with ROOMS if hosts else contextlib.nullcontext():
                play(command, name, steps, pack, out, script={"menu": first} if first else None, environment=place)

        def of_check(*wanted, address=None):
            place = dict(environment, OA_KINGDOMS_BIND_ADDRESS=address) if address else environment
            run = subprocess.run([sys.executable, __file__, options.tool, options.game, *wanted, pack, out],
                                 capture_output=True, text=True, timeout=400, check=False, env=place)
            if run.returncode:
                sys.exit(f"{wanted} failed\n{run.stdout[-300:]}{run.stderr[-900:]}")
            return run.stderr

        with ThreadPoolExecutor(SEATS) as pool:
            # On Linux each pair makes an address of its own; elsewhere the build may give the check enough.
            more = [place for place in os.environ.get("OA_KINGDOMS_MORE_ADDRESSES", "").split(",") if place]
            together = sys.platform.startswith("linux") or len(more) >= len(NETWORK)

            def network():
                return [pool.submit(of_check, "--network", name, scene, str(3 * at),
                                    address=more[at] if more else None)
                        for at, (name, scene) in enumerate(NETWORK)]

            stops = network() if together else []
            stops += [pool.submit(of_check, "--war-room", name) for name in WAR_ROOM]
            for done in [pool.submit(menu, scene) for scene in menu_scenes().items()]:
                done.result()
            if not together:
                # One address for all: the rooms of the menus are closed now, and one pair plays at a time.
                for name, scene in NETWORK:
                    stops.append(pool.submit(of_check, "--network", name, scene, "0"))
                    stops[-1].result()
            print("".join(stop.result() for stop in stops), end="")
        judge(out)


def judge(out):
    """Report every text with a Latin letter, and fail for one without a reason."""
    runs = [json.loads(path.read_text(encoding="utf-8")) for path in sorted(out.glob("*.json"))]
    where = {text: name for name, texts in reversed(runs) for text in texts}
    service = service_words()
    typed = [text for text in where if re.fullmatch(r"[A-Za-z][A-Za-z ]*", text)]
    left = {text: reason(text, service, [word for word in typed if len(word) > len(text)])
            for text in where if re.search("[A-Za-z]", text)}
    for text, why in sorted(left.items(), key=lambda item: (str(item[1]), item[0])):
        print(f"{why or 'NOT FROM THE PACK'}: {text!r} in {where[text]}")
    print(f"{len(runs)} runs drew {len(where)} different texts, {len(left)} with a Latin letter")
    # The pack must have been drawn, and the walk must have gone through the War Room.
    if len(runs) < 180 or len(where) < 700:
        sys.exit("the walk was cut short")
    if None in left.values():
        sys.exit("some texts are not the pack's and have no reason")


if __name__ == "__main__":
    main()
