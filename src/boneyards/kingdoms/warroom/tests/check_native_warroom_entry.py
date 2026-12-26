#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Press the War Room control on Kingdoms' connection screen under a Rover replay.

Opens Multiplayer (selectgame) and presses the War Room control (Boneyards).
The session opens with the Kingdoms profile (port 9120, HousesManager), the
update console (byupdateconsole) plays its placeholder pass into the login
console (byloginconsole), and a name and a password typed key by key and one
press of Okay log in: the replay gives the dossier, with which the War Room
console opens and tells a new player of the Crusades in a box. Escape closes
the box. Escape and a gamepad's B then do nothing on the War Room, the news, the
help and the map. Back leaves, and the session closes once the replay has
received the logout.

Further runs read the composed frame: the update list and its bar change as
the pass runs, the server list is not blank, a refused password shows in the
status list and a second Okay logs in, and two passwords of one length look
the same. A second start with the same home finds the name and BetaLoginUX
kept and fills the name in. Another run opens the console's battles over a
recorded list, tries the wrong password of a locked battle, looks at one in
progress and retries after a refusal to host. Register on the login console shows the registration
page's address as a code, which is read from the frame, and Okay there asks for
the page; with BetaLoginUX kept as 1 the form behind it is filled in by key and
answered. This machine needs a network interface that is up:
without one the game asks first, as it does for a player. A last run names a
replay that does not exist and must end at the start with the reason.
"""

import argparse
import concurrent.futures
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "src/kingdoms/app/tests"))
from battle_steps import check, click, key, native_offline  # noqa: E402
from check_native_switch import small_kingdoms  # noqa: E402

NAME = "native-kingdoms-warroom-entry"
WIDTH, HEIGHT = 640, 480
# A new player is told of the Crusades in a box over the War Room's console.
TOLD = "Multiplayer screen ok"
ESCAPE = key(27, 41)
PAD_B = [{"kind": kind, "button": "b"} for kind in ("pad_down", "pad_up")]
# Middles of the consoles' ways to the news, the map, the help and out.
NEWS = click(74, 432)
METAGAME = click(141, 432)
HELP = click(498, 432)
BACK = click(80, 54)

# The boxes of the frame the checks read: x, y, width, height.
UPDATE_LIST = (232, 163, 154, 108)
UPDATE_BAR = (236, 275, 166, 17)
LOGIN_STATUS = (318, 190, 174, 129)
SERVER_LIST = (132, 255, 117, 65)
USERNAME = (130, 128, 135, 20)
PASSWORD = (130, 191, 135, 20)
# The registration consoles: the address, the button for the form with the
# frame it stands on, and the form's password, e-mail address and list.
ADDRESS = (129, 138, 156, 20)
IN_GAME_BOX = (317, 334, 160, 16)
FORM_PASSWORD = (133, 210, 140, 20)
FORM_EMAIL = (133, 286, 140, 20)
FORM_STATUS = (312, 210, 180, 94)
# The code: its corner, the pixels of a module, the margin and side in modules.
CODE_X, CODE_Y, CODE_MODULE, CODE_MARGIN, CODE_SIDE = 365, 210, 3, 4, 25

ENTER = [None, click(518, 300), click(450, 43)]
# The update pass takes sixty frames; the login console follows it.
PASS = [None] * 65
OKAY = click(503, 376)
CANCEL = click(142, 376)
REGISTER = click(493, 138)
IN_GAME = click(399, 344)
PAGE = "https://register.coreprime.net"

BETA_KEY = "open-annihilation.kingdoms.boneyards.BetaLoginUX"
NAME_KEY = "open-annihilation.kingdoms.boneyards.Username"


def typed(text):
    """Type a name or password, one key event a character."""
    events = []
    for char in text:
        if "a" <= char <= "z":
            events += key(ord(char), 4 + ord(char) - ord("a"))
        elif char == "_":
            events += key(ord(char), 45)
        elif char == ".":
            events += key(ord(char), 55)
        else:
            events += key(ord(char), 30)
    return events


def login(name, password):
    """Fill in both fields and press Okay."""
    return [click(200, 140), typed(name), click(200, 203), typed(password), OKAY]


def region(picture, box):
    """The bytes of one box of a composed frame."""
    header, body = picture[:15], picture[15:]
    if header != b"P6\n640 480\n255\n" or len(body) != WIDTH * HEIGHT * 3:
        sys.exit(f"{NAME} snapshot is not a {WIDTH}x{HEIGHT} picture: {header!r}")
    x, y, width, height = box
    return b"".join(body[(row * WIDTH + x) * 3:(row * WIDTH + x + width) * 3]
                    for row in range(y, y + height))


def code_text(picture):
    """Read the version 2, level M code on the web console, as a phone would."""
    luma = [[sum(region(picture, (CODE_X + CODE_MODULE * (CODE_MARGIN + column) + 1,
                                  CODE_Y + CODE_MODULE * (CODE_MARGIN + row) + 1, 1, 1)))
             for column in range(CODE_SIDE)] for row in range(CODE_SIDE)]
    middle = (max(map(max, luma)) + min(map(min, luma))) / 2
    dark = [[value < middle for value in row] for row in luma]
    format_places = [(8, 0), (8, 1), (8, 2), (8, 3), (8, 4)]
    word = sum(dark[row][column] << (4 - place)
               for place, (row, column) in enumerate(format_places)) ^ 0b10101
    if word >> 3 != 0:
        sys.exit(f"{NAME} code has error level bits {word >> 3:02b}, not level M's")
    masks = [
        lambda r, c: (r + c) % 2 == 0, lambda r, c: r % 2 == 0, lambda r, c: c % 3 == 0,
        lambda r, c: (r + c) % 3 == 0, lambda r, c: (r // 2 + c // 3) % 2 == 0,
        lambda r, c: r * c % 2 + r * c % 3 == 0, lambda r, c: (r * c % 2 + r * c % 3) % 2 == 0,
        lambda r, c: ((r + c) % 2 + r * c % 3) % 2 == 0,
    ]
    mask = masks[word & 7]
    last = CODE_SIDE - 1

    def fixed(row, column):
        corner = (row <= 8 and (column <= 8 or column >= last - 7)) or (row >= last - 7 and column <= 8)
        return corner or row == 6 or column == 6 or (abs(row - 18) <= 2 and abs(column - 18) <= 2)

    bits = []
    upwards = True
    for right in (24, 22, 20, 18, 16, 14, 12, 10, 8, 5, 3, 1):
        rows = range(last, -1, -1) if upwards else range(CODE_SIDE)
        for row in rows:
            for column in (right, right - 1):
                if not fixed(row, column):
                    bits.append(dark[row][column] ^ mask(row, column))
        upwards = not upwards

    def take(count):
        value = 0
        for _ in range(count):
            value = value * 2 + bits.pop(0)
        return value

    letters = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:"
    if take(4) != 0b0010:
        sys.exit(f"{NAME} code is not alphanumeric")
    length = take(9)
    text = ""
    while len(text) + 1 < length:
        pair = take(11)
        text += letters[pair // 45] + letters[pair % 45]
    return text + (letters[take(6)] if len(text) < length else "")


def refuse_missing_replay(command, folder):
    """A replay that cannot be read ends the start, not the War Room entry."""
    home = Path(folder)
    result = subprocess.run(
        [*command, "--boneyards-replay", home / "missing.replay",
         "--preferences-file", native_offline.ensure(home / "preferences.conf"), "--frames", "1"],
        env=dict(os.environ, HOME=folder, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
        capture_output=True, timeout=60, check=False,
    )
    if result.returncode != 1 or b"--boneyards-replay: " not in result.stderr:
        sys.exit(f"{NAME} missing replay exited {result.returncode}\n{result.stdout!r}\n{result.stderr!r}")


def check_entry(command, replay):
    """The typed login reaches the War Room console, and Back leaves."""
    steps = ENTER + PASS + login("oa_check", "secret") + [None] * 10
    # The first Escape closes the box. After it Escape and B do nothing on any screen.
    stay = [ESCAPE, ESCAPE, None, PAD_B, None, PAD_B, *[None] * 5]
    steps += [ESCAPE, *stay]
    for way in (NEWS, HELP, METAGAME, NEWS):
        steps += [way, *[None] * 16, *stay]
    steps += [BACK, *[None] * 5]
    check(
        command, NAME, steps, None,
        extra=["--boneyards-replay", replay],
        ordered=[
            "Multiplayer screen selectgame",
            "War Room: session opened (port 9120, service HousesManager).",
            "Multiplayer screen byupdateconsole",
            "Multiplayer screen byloginconsole",
            "War Room: login received for oa_check.",
            "War Room: logged in (user 1).",
            "War Room: dossier loaded for oa_check (user 1).",
            "Multiplayer screen ok",
            "Multiplayer screen bywarconsole",
            "Multiplayer screen bynniconsole",
            "Multiplayer screen byhelpconsole",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen bynniconsole",
            "Multiplayer screen selectgame",
            "War Room: session closed (logout received for user 1).",
        ],
        without=["The War Room is not in this build."],
        timeout=90,
    )


def check_pictures(command, accepted, refused):
    """Compare what the player sees at chosen moments, one run for each."""
    waiting = ENTER + PASS + login("oa_check", "secret") + [None]
    tried = waiting + [None] * 70
    runs = {
        "pass begun": (ENTER + [None] * 6, accepted, ["Multiplayer screen byupdateconsole"],
                       ["Multiplayer screen byloginconsole"]),
        "pass later": (ENTER + [None] * 45, accepted, ["Multiplayer screen byupdateconsole"],
                       ["Multiplayer screen byloginconsole"]),
        "password": (waiting[:-2] + [None], accepted, ["Multiplayer screen byloginconsole"],
                     ["War Room: logged in"]),
        "same length": (ENTER + PASS + login("oa_check", "zebras")[:-1] + [None], accepted,
                        [], ["War Room: logged in"]),
        "longer": (ENTER + PASS + login("oa_check", "secretive")[:-1] + [None], accepted, [], []),
        "asked": (waiting, refused, [], ["War Room: logged in"]),
        "refused": (tried, refused, ["Multiplayer screen byloginconsole"],
                    ["War Room: logged in", "Multiplayer screen bywarconsole"]),
        "tried again": (tried + [OKAY] + [None] * 70, refused,
                        ["Multiplayer screen byloginconsole", "War Room: logged in (user 1).",
                         TOLD], []),
    }

    def picture(item):
        label, (steps, replay, ordered, without) = item
        taken = []
        check(command, f"{NAME} {label}", steps, None, snapshot=True, pictures=taken,
              extra=["--boneyards-replay", replay], ordered=ordered, without=without, timeout=60)
        return label, taken[0]

    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
        seen = dict(pool.map(picture, runs.items()))

    def differ(one, other, box, what):
        if region(seen[one], box) == region(seen[other], box):
            sys.exit(f"{NAME} {what} looks the same in {one!r} and {other!r}")

    differ("pass begun", "pass later", UPDATE_LIST, "the update list")
    differ("pass begun", "pass later", UPDATE_BAR, "the update bar")
    if seen["password"] != seen["same length"]:
        sys.exit(f"{NAME} two passwords of one length do not look the same")
    differ("password", "longer", PASSWORD, "the password")
    differ("asked", "refused", LOGIN_STATUS, "the login status")
    if len(set(region(seen["refused"], SERVER_LIST))) < 3:
        sys.exit(f"{NAME} the server list is blank")


def kept_login(home):
    """The login preferences the War Room kept under a home folder."""
    found = sorted(Path(home).rglob("warroom.conf"))
    if len(found) != 1:
        sys.exit(f"{NAME} found {len(found)} kept logins under the home folder")
    values = {}
    for line in found[0].read_text(encoding="utf-8").splitlines()[1:]:
        decoder = json.JSONDecoder()
        option, end = decoder.raw_decode(line)
        values[option] = decoder.raw_decode(line[end:].lstrip())[0]
    return values


def check_second_start(command, replay):
    """The name and BetaLoginUX outlive the run, and the next start fills the name in."""
    first = ENTER + PASS + login("oa_check", "secret") + [None] * 10
    with tempfile.TemporaryDirectory() as fresh:
        empty = []
        check(command, f"{NAME} fresh start", ENTER + PASS + [None], None, snapshot=True,
              pictures=empty, profile_home=fresh, extra=["--boneyards-replay", replay],
              ordered=["Multiplayer screen byloginconsole"], timeout=60)
    with tempfile.TemporaryDirectory() as home:
        check(command, f"{NAME} first start", first, None, profile_home=home,
              extra=["--boneyards-replay", replay],
              ordered=["War Room: dossier loaded for oa_check (user 1)."], timeout=60)
        values = kept_login(home)
        if values.get(NAME_KEY) != "oa_check" or values.get(BETA_KEY) not in ("0", "1"):
            sys.exit(f"{NAME} the kept login is {values!r}")
        filled = []
        check(command, f"{NAME} second start", ENTER + PASS + [None], None, snapshot=True,
              pictures=filled, profile_home=home, extra=["--boneyards-replay", replay],
              ordered=["Multiplayer screen byloginconsole"], timeout=60)
        if region(empty[0], USERNAME) == region(filled[0], USERNAME):
            sys.exit(f"{NAME} the second start does not show the kept name")
        # The kept name is filled in: a password alone logs in.
        check(command, f"{NAME} password only", ENTER + PASS +
              [click(200, 203), typed("secret"), OKAY] + [None] * 10, None, profile_home=home,
              extra=["--boneyards-replay", replay],
              ordered=["War Room: login received for oa_check.",
                       "War Room: dossier loaded for oa_check (user 1).",
                       "Multiplayer screen bywarconsole"], timeout=60)


def check_battles(command, replay):
    """Mouse and keys take a player through each of the battle dialogues."""
    def row(index):
        """Two clicks on a row of the battles window, in one frame."""
        return click(460, 149 + index * 17) * 2

    battles = click(530, 110)
    opening = [
        *ENTER, *PASS, *login("oa_check", "secret"), *[None] * 10, ESCAPE, None,
        battles, *[None] * 36,
    ]
    host = [click(510, 368), None, typed("dawn"), None, OKAY, *[None] * 6]
    steps = [
        *opening,
        # The locked battle, its password and the service's answer.
        row(2), *[None] * 4, OKAY, None, typed("oak"), click(400, 291), *[None] * 6,
        key(13, 40), None,
        # The one in progress.
        row(5), *[None] * 8, OKAY, None,
        # A battle of the player's own.
        *host,
    ]
    hosted = "Kingdoms war room launch: host session 0c0ffee0d15ea510"
    # No game has been created. Acknowledge the refusal and host again in the same room.
    with tempfile.TemporaryDirectory() as folder:
        retry = Path(folder) / "retry.replay"
        retry.write_text(
            "answer host_game {[Rover<S:command=launch_game><U:area_id=2c><S:game_id=>"
            "<S:address=><S:password=><I:result=1>]}\n" + Path(replay).read_text()
        )
        check(
            command, NAME, [*opening, *host, key(13, 40), None, *host], None,
            extra=["--boneyards-replay", retry],
            ordered=[
                "Multiplayer screen bybattlehostdialogue",
                "Multiplayer screen ok",
                "User already in game",
                "Multiplayer screen bywarconsole",
                "Multiplayer screen bybattlehostdialogue",
                hosted,
            ],
            timeout=90,
        )
    check(
        command, NAME, steps, None, hosted,
        extra=["--boneyards-replay", replay],
        ordered=[
            "Multiplayer screen byloginconsole",
            "Multiplayer screen bywarconsole",
            "Multiplayer screen bybattleformingdialogue",
            "Multiplayer screen oa_by_battle_password",
            "Multiplayer screen bywarconsole",
            "Multiplayer screen ok",
            "Wrong password for game",
            "Multiplayer screen bywarconsole",
            "Multiplayer screen bybattleinprogressdialogue",
            "Multiplayer screen bywarconsole",
            "Multiplayer screen bybattlehostdialogue",
            "Multiplayer screen bywarconsole",
        ],
        timeout=90,
    )

    # The quiet entry permits an external installation. A battle still
    # checks it, names the stray archive and leaves the accepted game.
    with tempfile.TemporaryDirectory() as folder:
        install = small_kingdoms(Path(folder))
        changed = list(command)
        changed[changed.index("--game-dir") + 1] = install
        # The same battle also opens without The Iron Plague.
        for name in ("IPData.hpi", "IPEnglish.hpi", "IPMissions.hpi", "IPSections.hpi"):
            (install / name).unlink(missing_ok=True)
        # Acknowledge the missing expansion notice before entering Multiplayer.
        plain_steps = [None, click(480, 276), *steps]
        check(changed, NAME, plain_steps, None, hosted,
              extra=["--boneyards-replay", replay], timeout=90)
        (install / "Ridge.ufo").write_bytes(b"stray archive")
        check(changed, NAME, plain_steps, None, "Ridge.ufo in ", "Kingdoms' own files",
              "command=left_game><S:game_id=0c0ffee0d15ea510>",
              extra=["--boneyards-replay", replay],
              without=[hosted], timeout=90)


def check_registration(command, replay):
    """Register opens the page's console, and BetaLoginUX the form behind it."""
    web = ENTER + PASS + [REGISTER, None]
    form = web + [IN_GAME, None]

    def filled(password, email="check@example.org"):
        return form + [click(200, 146), typed("oa_check"), click(200, 222), typed(password),
                       click(200, 298), typed(email), None]

    consoles = ["Multiplayer screen byloginconsole", "Multiplayer screen oa_by_register"]
    opened = consoles + ["Multiplayer screen byregisterconsole"]
    # The label: its frames, BetaLoginUX, the pages asked for and the screens.
    runs = {
        "page": (web + [None, None, None], "0", (), consoles),
        "page and form": (web, "1", (), consoles),
        # The pointer goes back to where Register left it.
        "no form": (web + [IN_GAME, REGISTER[:1], None, None], "0", (), consoles),
        "page opened": (web + [OKAY, None, CANCEL, None], "0", (PAGE,),
                        consoles + ["Multiplayer screen byloginconsole"]),
        "form": (form, "1", (), opened),
        "filled": (filled("secret"), "1", (), opened),
        "same length": (filled("zebras"), "1", (), opened),
        "longer": (filled("secretive"), "1", (), opened),
        "answered": (filled("secret") + [OKAY, None], "1", (), opened),
        "left": (filled("secret") + [CANCEL, None], "1", (),
                 opened + ["Multiplayer screen byloginconsole"]),
    }

    # A login keeps its preferences; each run reads them with its own BetaLoginUX.
    with tempfile.TemporaryDirectory() as home:
        check(command, f"{NAME} kept login", ENTER + PASS + login("oa_check", "secret") +
              [None] * 10, None, profile_home=home, extra=["--boneyards-replay", replay],
              timeout=60)
        written = sorted(Path(home).rglob("warroom.conf"))[0]
        place = written.relative_to(home)
        lines = [line for line in written.read_text(encoding="utf-8").splitlines()
                 if not line.startswith(json.dumps(BETA_KEY))]

    def picture(item):
        label, (steps, beta, links, ordered) = item
        taken = []
        with tempfile.TemporaryDirectory() as home:
            kept = Path(home) / place
            kept.parent.mkdir(parents=True)
            kept.write_text("\n".join([*lines, f"{json.dumps(BETA_KEY)} {json.dumps(beta)}"]) + "\n",
                            encoding="utf-8")
            check(command, f"{NAME} {label}", steps, None, snapshot=True, pictures=taken,
                  profile_home=home, extra=["--boneyards-replay", replay], ordered=ordered,
                  without=["War Room: logged in"] + (
                      [] if beta == "1" else ["Multiplayer screen byregisterconsole"]),
                  links=links, timeout=60)
        return label, taken[0]

    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
        seen = dict(pool.map(picture, runs.items()))

    def differ(one, other, box, what):
        if region(seen[one], box) == region(seen[other], box):
            sys.exit(f"{NAME} {what} looks the same in {one!r} and {other!r}")

    read = code_text(seen["page"])
    if read != PAGE.upper():
        sys.exit(f"{NAME} the code on the web console holds {read!r}")
    if len(set(region(seen["page"], ADDRESS))) < 3:
        sys.exit(f"{NAME} the page's address is not shown")
    differ("page", "page and form", IN_GAME_BOX, "the button for the form")
    # Without the button, a click where it would be changes nothing there.
    if seen["page"] != seen["no form"]:
        sys.exit(f"{NAME} a click without BetaLoginUX changes the web console")
    if seen["filled"] != seen["same length"]:
        sys.exit(f"{NAME} two passwords of one length do not look the same on the form")
    differ("filled", "longer", FORM_PASSWORD, "the form's password")
    differ("form", "filled", FORM_EMAIL, "the form's e-mail address")
    differ("filled", "answered", FORM_STATUS, "the form's list")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file of a login")
    parser.add_argument("--refused", required=True,
                        help="Rover replay file of a login refused and then tried again")
    parser.add_argument("--battles", required=True, help="Rover replay file with battles")
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]

    check_entry(command, args.replay)
    check_pictures(command, args.replay, args.refused)
    check_second_start(command, args.replay)
    check_battles(command, args.battles)
    check_registration(command, args.replay)
    with tempfile.TemporaryDirectory() as folder:
        refuse_missing_replay(command, folder)
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
