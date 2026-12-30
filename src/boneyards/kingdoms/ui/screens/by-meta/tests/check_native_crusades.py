#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Enter the Darien Crusades in the running game and use the territory map.

A Rover replay logs in and answers the Crusades' requests. A new player is
told of the Crusades and enters them, moves the map's window with the small
map, chooses a territory, opens the Crusades' war room and comes back, and
leaves by the leave box. Another run presses the labels and opens the menu of
each kind of territory, and goes to a territory's battles by it.
The drawn console must change its map and its small map's frame when the
window moves, and nothing beside them. The window also moves with an arrow key
and while the pointer rests at the screen's edge, and C brings it back to the
selected territory, which flashes with the pointer still and stays lit by S.
A double click on a territory asks for its details, whose last answer here
brings news that repaints the map. The people of a territory's war room show
the ranks of the Crusades.

Overview, Details and a held territory's menu each open their page over the map.
Each page reads the service's answers, and the slider moves it. A battle that is
forming in the Crusades has its name on its page.

A service that is slow to tell who holds the territories is waited for: the map
opens on the first one fought over. Houses stays off. Darien History opens
the viewer with a line in the player's language when there is no film.
Ok returns to the map.

Another run hosts a battle from the Crusades' war room: its own dialogue asks
for a name, a password and two or four players, and the request holds those,
the battle's type and the fifth race, whose box The Iron Plague adds ticked.
The password is drawn as marks, so two of one length give one picture.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import os
from pathlib import Path
import re
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[7] / "src/kingdoms/app/tests"))
from battle_steps import check, click, dimmed, key, ppm_pixel, secondary  # noqa: E402
from check_native_start import region_digest  # noqa: E402
from kingdoms_lan import type_keys  # noqa: E402

NAME = "native-kingdoms-warroom-crusades"

WAIT = [None] * 8
# The update console's pass, then a name and a password typed on the login console.
LOG_IN = [*[None] * 67, click(199, 140), [{"kind": "text", "text": "oacheck"}], click(199, 203),
          [{"kind": "text", "text": "secret"}], click(503, 376)]
OPEN = [None, click(518, 300), click(450, 43), *LOG_IN, *WAIT, *WAIT]
# The Ok of the war room's boxes: the one that tells of the Crusades, and a page.
PAGE_OK = click(501, 308)
METAGAME = click(141, 432)
SMALL_MAP = click(530, 163)
ELSEWHERE = click(490, 190)
TERRITORY = click(234, 245)
NOTICE_OK = key(13, 40)
CLOSE_HELP = click(340, 100)
WAR_CONSOLE = click(251, 417)
# The Crusades button of the Crusades' war room.
CRUSADES = click(74, 432)
WAR_ROOM = click(139, 431)
LEAVE_OK = click(501, 308)
# The Crusades' war room: its battles, its Host button, and the host dialogue.
BATTLES = click(530, 110)
HOST = click(510, 368)
PASSWORD = click(318, 235)
FOUR = click(409, 281)
HOST_OK = click(430, 354)
HOST_BOX = (147, 88, 345, 303)
# The host's gathering, number 41, stands where the request has an area.
REQUEST = re.compile(
    r"^War Room: battle requested \{\[GameManager<I:5th_race=1><U:area_id=29><S:command=host_game>"
    r"<S:name=dawn><S:password=oak><I:players=4><I:type=5>\]\}$", re.M
)

LABEL = click(500, 300)
OVERVIEW = click(343, 417)
DETAILS = click(297, 417)
HOUSE = click(563, 432)
MOVIE = click(389, 417)
# A page's Okay, and its slider's lower button.
OKAY = click(503, 376)
SCROLL = click(465, 300)
# The first battle listed, pressed twice.
FIRST_BATTLE = click(460, 149) * 2
# A territory that Honor holds.
HELD = (328, 331)
CONTESTED = (234, 245)
FIRST_LINE, SECOND_LINE, THIRD_LINE = (10, 11), (10, 31), (10, 51)
PEOPLE = click(489, 109)
KEEP_LIT = key(ord("s"), 22)
CENTRE = key(ord("c"), 6)
RIGHT = [{"kind": kind, "keycode": 0x4000004F, "scancode": 79} for kind in ("key_down", "key_up")]


def rest(x, y):
    """Leave the pointer at a place."""
    return [{"kind": "pointer_move", "x": x, "y": y}]


# A member of the territory's gathering: the icon is the War Room's picture,
# and the rank and side choose the Crusades'.
MEMBER = "member 8483 31 7 3 9 7 1 Kirenna"
OTHER_ICON = "member 8483 31 7 3 14 7 1 Kirenna"
OTHER_SIDE = "member 8483 31 7 3 9 7 2 Kirenna"


# The Crusades' requests up to a double click's last: status, entry, overview
# and status, the status for each of two presses, and the four of the details. Two
# single presses ask for a status each and stop at the sixth.
DETAILS_ASKED = 10


def tell_news(text):
    """Return the replay with the held territory lost to Terror in the details' last answer."""
    lines = text.splitlines(keepends=True)
    owners = next(row for row in lines if "allegiances=" in row)
    replies = [at for at, row in enumerate(lines) if row.startswith("crusades_reply ")]
    lines.insert(replies[DETAILS_ASKED - 1] + 1, owners.replace("H>]}", "T>]}"))
    return "".join(lines)


def line(menu, place):
    """Press a line of the menu that opened at a place."""
    return click(menu[0] + place[0], menu[1] + place[1])


# The battles of the contested territory's war room.
ALTUS_BATTLES = [SMALL_MAP, secondary(*CONTESTED), None, line(CONTESTED, THIRD_LINE), *WAIT]

PICTURE_WIDTH = 640
MAP = (28, 114, 412, 262)
SMALL = (452, 114, 158, 101)
# The fire on the map the console opens on. It burns by the clock, so a slow game is further on.
FIRE = (243, 266, 33, 32)
# The labels beside the map, and the buttons under it.
LABELS = (452, 226, 160, 134)
BUTTONS = (28, 400, 570, 60)
# The first of the pictures before the people's names, five rows of them.
RANKS = (432, 144, 14, 85)
# The words at the left of a page, and the map beside the page's dialogue.
PAGE = (171, 143, 130, 170)
BESIDE = (28, 114, 48, 262)
# The map picture on a territory's details page, clear of the line that names it.
MAP_PICTURE = (313, 148, 128, 128)
TIP = (26, 0, 588, 13)
REGIONS = (MAP, SMALL, LABELS, BUTTONS, RANKS, PAGE, BESIDE, MAP_PICTURE, TIP)
# Frames at the player's pace, about a hundred a second: enough for the flash
# to end, for the window to come far, and for a hint to open in its second.
FLASH_ENDS = 480
RESTS = 120
HELP_OPENS = 200
# What the War Room keeps for a player who last saw another war than the replay's.
OTHER_WAR = """open-annihilation-preferences 1
"open-annihilation.kingdoms.boneyards.BYLastDarien" "first"
"""


def without_fire(picture):
    """Return a snapshot's bytes with the fire's place black."""
    painted = bytearray(picture)
    start = len(picture) - len(picture.split(b"\n", 3)[-1])
    x, y, width, height = FIRE
    for row in range(y, y + height):
        at = start + (row * PICTURE_WIDTH + x) * 3
        painted[at:at + width * 3] = bytes(width * 3)
    return bytes(painted)


def change(text, old, new):
    """Return the replay with one of its texts changed wherever it stands."""
    if old not in text:
        sys.exit(f"{NAME}: the replay has no {old!r}")
    return text.replace(old, new)


def opened(page):
    """Return what the log says when a page opens."""
    return f"War Room: page boneyards/Profile/{page}.htm opened for territory "


def check_pages(command, extra, enter):
    """Each way to a page opens the page meant, and Okay goes back to the map."""
    check(
        command, NAME,
        [*enter, OVERVIEW, *WAIT, OKAY, None, DETAILS, *WAIT, *[SCROLL] * 3, OKAY, None,
         SMALL_MAP, secondary(*HELD), None, line(HELD, FIRST_LINE), *WAIT, OKAY, None],
        None,
        extra=extra,
        ordered=[
            "Multiplayer screen bymetaconsole",
            opened("TAK_overview"),
            "Multiplayer screen byviewprofiledialogue",
            "Multiplayer screen bymetaconsole",
            opened("TAK_reconhistory"),
            "Multiplayer screen byviewprofiledialogue",
            "War Room: terr_hist conq_cnt=4 house1_alleg=1 house1_name=House Lern terr_id=8483\n",
            "War Room: terr_recon hhouse1_name=House Lern influence=9 momentum=HHT terr_id=8483\n",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen rc1line",
            opened("TAK_history"),
            "Multiplayer screen byviewprofiledialogue",
            "Multiplayer screen bymetaconsole",
        ],
        timeout=90,
    )
    check(command, NAME, [*enter, *ALTUS_BATTLES, FIRST_BATTLE, *WAIT, OKAY, None], None,
          extra=extra, timeout=90,
          ordered=["Multiplayer screen bymetawarconsole",
                   "Multiplayer screen bybattleformingdialogue",
                   "Multiplayer screen bymetawarconsole"])


def check_map_captions(command, replay, enter):
    """Check both map captions and all five values at five bits per channel."""
    # The English standing with the translated Map label in its 30-pixel box.
    # Only "Map" fits in both Italian and Spanish. Map Type stays in English.
    expected = {
        "en": "64f6b4bbc11bb11de83ed1c55b2697d135b353efb29341c0ef175e5c1b99918a",
        "fr": "0cb3e781e427ad429f8cad36f39668db9016d7f5c235f8d31970698f3d623b83",
        "de": "c711b94819edf09a3542b23f05f33861876d5cd9cc282f107ea548e7fb7612e3",
        "it": "a42e3fb2ca706f688c941031915272a5e1c40a8614ec0ee34878a04c5cb68133",
        "es": "a42e3fb2ca706f688c941031915272a5e1c40a8614ec0ee34878a04c5cb68133",
    }
    five_bits = bytes(channel >> 3 for channel in range(256))
    text = change(replay.read_text(encoding="utf-8"), "map_name=Geola", "map_name= adamantine gate")
    text = change(text, "map_type=Coastal", "map_type=Land")
    text = change(text, "players_chat=3", "players_chat=5")
    with tempfile.TemporaryDirectory() as folder:
        status = Path(folder) / "standing.replay"
        status.write_text(text, encoding="utf-8")
        for language, wanted in expected.items():
            pictures = []
            check(command, NAME, [*enter, *WAIT, *WAIT, *WAIT, rest(300, 100), None], None,
                  extra=["--boneyards-replay", str(status)], snapshot=True, pictures=pictures,
                  preferences={"open-annihilation.language": language},
                  ordered=["Multiplayer screen bymetaconsole"], timeout=90)
            magic, size, limit, pixels = pictures[0].split(b"\n", 3)
            picture = b"\n".join((magic, size, limit, pixels.translate(five_bits)))
            digest = region_digest(picture, 640, 452, 247, 160, 96)
            if digest != wanted:
                sys.exit(f"{NAME}: territory captions in {language} differ: {digest}")


def check_help(command, extra, enter):
    """Check each panel's gold lettering over the moving map in all five languages."""
    # The two land panels follow the pointer. The standing has a fixed place, and
    # so has the hint for a player who last saw another war, open on entering.
    panels = (
        (None, 418, 367, 200, 77,
         "696282a5e817c347814d6c00d8a639b33f4ed7e895ddf6355e02fb52daef8daa"),
        (TERRITORY, 264, 195, 275, 131,
         "4cc590fe5b4cfd58a4730f1a466e0327ddf0a27ae4f7e8ac7fc2fbe7fde9f72c"),
        (click(*HELD), 358, 281, 275, 95,
         "4a71a1a2dec4d9e263e90558682c961a9c8e373b99304a699d28bb41fc032ebd"),
        (LABEL, 170, 300, 350, 77,
         "9876a18312b994a2abb5c088b10815d33c367530e9822eb6da3869f1deebf386"),
    )
    five_bits = bytes(channel >> 3 for channel in range(256))
    gold = bytes((28, 25, 18))
    start = [*enter, SMALL_MAP, KEEP_LIT]
    away = rest(300, 100)

    def picture(press, language, home=None):
        # Without a press the map is as it opened, once its flash has ended.
        steps = [*start, press, away, *[None] * HELP_OPENS] if press else [
            *enter, away, *[None] * FLASH_ENDS]
        pictures = []
        check(command, NAME, steps, None, profile_home=home,
              extra=extra, snapshot=True, pictures=pictures, timeout=90,
              preferences={"open-annihilation.language": language})
        return pictures[0]

    def returning(language):
        with tempfile.TemporaryDirectory() as home:
            kept = Path(home) / place
            kept.parent.mkdir(parents=True)
            kept.write_text(OTHER_WAR, encoding="utf-8")
            return picture(None, language, home)

    # The strip of map left of all the panels stays at full brightness. A new
    # player has no hint on entering, and the run shows where the War Room keeps
    # its file.
    with tempfile.TemporaryDirectory() as home:
        opened_beside = region_digest(picture(None, "en", home), 640, *BESIDE)
        kept = list(Path(home).rglob("warroom.conf"))
        if len(kept) != 1:
            sys.exit(f"{NAME}: the War Room kept {len(kept)} files")
        place = kept[0].relative_to(home)
    pressed_beside = region_digest(picture(away, "en"), 640, *BESIDE)
    with ThreadPoolExecutor(4) as pool:
        frames = [{lang: (pool.submit(picture, press, lang) if press
                          else pool.submit(returning, lang))
                   for lang in ("en", "fr", "de", "it", "es")}
                  for press, *_ in panels]
        for (press, x, y, width, height, expected), shown in zip(panels, frames):
            for language, result in shown.items():
                frame = result.result()
                where = f"{NAME}: help at {x},{y} in {language}"
                beside = pressed_beside if press else opened_beside
                if region_digest(frame, 640, *BESIDE) != beside:
                    sys.exit(f"{where}: map dimmed beside help")
                pixels = frame.split(b"\n", 3)[3].translate(five_bits)
                # The bronze rim includes the right and bottom edges. The
                # dark field shows the map through it, even above the text.
                stride = 640 * 3
                start_at = y * stride + x * 3
                right = start_at + width * 3
                bottom = start_at + height * stride
                rim = (pixels[start_at:right:3] + pixels[bottom:bottom + width * 3:3]
                       + pixels[start_at:bottom:stride] + pixels[right:right + height * stride:stride])
                field = pixels[start_at + 2 * stride + 3:right + 2 * stride:3]
                if min(rim) < 9 or max(rim) > 16 or not 0 < max(field) <= 7:
                    sys.exit(f"{where}: wrong frame or shading")
                mask = bytes(pixels[at:at + 3] == gold
                             for row in range(start_at, bottom, stride)
                             for at in range(row, row + width * 3, 3))
                if sha256(mask).hexdigest() != expected:
                    sys.exit(f"{where}: {sum(mask)} gold pixels, digest {sha256(mask).hexdigest()}")


def check_slow(command, replay, enter):
    """History opens over the contested land and leaves its details available."""
    # Geola's Inlet: the two territories before it are held.
    shown, details = "Multiplayer screen bymetaconsole", opened("TAK_reconhistory") + "8195."
    viewer = "Multiplayer screen bymovieviewerdialogue"
    check_map_captions(command, replay, enter)
    history = [*enter, *WAIT, *WAIT, *WAIT, HOUSE, None, MOVIE, *WAIT]
    # The viewer's Message label, inside its border on the centred panel.
    captions = []
    for language in ("en", "fr"):
        pictures = []
        check(command, NAME, history, None, extra=["--boneyards-replay", str(replay)],
              preferences={"open-annihilation.language": language}, snapshot=True,
              pictures=pictures, ordered=[shown, viewer], timeout=90)
        captions.append(region_digest(pictures[0], PICTURE_WIDTH, 138, 336, 363, 20))
    if captions[0] == captions[1]:
        sys.exit(f"{NAME}: History has no distinct English and French captions")
    report = check(
        command, NAME,
        [*history, click(501, 410), None,
         DETAILS, *WAIT],
        None, extra=["--boneyards-replay", str(replay)], timeout=90,
        ordered=[shown, viewer, shown, details, "Multiplayer screen byviewprofiledialogue"])
    # The service's greeting has its box before the map.
    if "Multiplayer screen" in report.partition(shown)[2].partition(viewer)[0]:
        sys.exit(f"{NAME}: Houses opened a screen\n{report}")


def check_host(command, extra, enter):
    """A battle of the Crusades is hosted from their war room."""
    def filled(password):
        return [*enter, WAR_CONSOLE, *WAIT, PAGE_OK, *WAIT, BATTLES, *WAIT, HOST, None,
                type_keys("dawn"), PASSWORD, type_keys(password), FOUR, None]

    report = check(
        command, NAME, [*filled("oak"), HOST_OK, *WAIT], None, extra=extra,
        ordered=[
            "Multiplayer screen bymetawarconsole",
            "Multiplayer screen bymetabattlehostdialogue",
            "Multiplayer screen bymetawarconsole",
        ],
        without=["Multiplayer screen bybattlehostdialogue"],
        timeout=90,
    )
    if len(REQUEST.findall(report)) != 1:
        sys.exit(f"{NAME}: the battle request is not the dialogue's\n{report}")

    shown = []
    for password in ("oak", "elm", "yew.wood"):
        pictures = []
        check(command, NAME, filled(password), None, extra=extra, snapshot=True,
              pictures=pictures, timeout=90)
        shown.append(region_digest(pictures[0], PICTURE_WIDTH, *HOST_BOX))
    if shown[0] != shown[1] or shown[0] == shown[2]:
        sys.exit(f"{NAME}: the password is not drawn as one mark a letter: {shown}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--game", required=True, help="the open-annihilation executable")
    parser.add_argument("--replay", required=True, help="Rover replay file")
    args = parser.parse_args()
    command = [args.game, "--game", "kingdoms", "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
               "--headless-check", "--skip-intro", "--mute"]
    extra = ["--boneyards-replay", args.replay]
    paced = [part for part in command if part != "--headless-check"]
    enter = [*OPEN, NOTICE_OK, None, PAGE_OK, METAGAME, *WAIT, *WAIT]

    check_help(paced, extra, enter)

    # The dark ring beside the leave question is centred on the caption.
    pictures = []
    check(command, NAME, [*enter, WAR_ROOM, None], None, extra=extra, snapshot=True,
          pictures=pictures, ordered=["Multiplayer screen bymetaleave"])
    ring = [y for y in range(240, 265)
            if any(max(ppm_pixel(pictures[0], x, y)) < 120 for x in range(212, 225))]
    if not ring or (ring[0], ring[-1]) != (247, 259):
        sys.exit(f"{NAME}: leave box ring at rows {ring}, expected 247 to 259")

    check(
        command, NAME,
        [*enter, SMALL_MAP, TERRITORY, None, CLOSE_HELP, *WAIT, WAR_CONSOLE, *WAIT, PAGE_OK,
         CRUSADES, *WAIT, WAR_ROOM, None, LEAVE_OK, *WAIT],
        None,
        extra=extra,
        ordered=[
            "War Room: dossier loaded for oa_check (user 1).",
            "Multiplayer screen rc1line",
            "Multiplayer screen bywarconsole",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen rc1line",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen bymetawarconsole",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen bymetaleave",
            "Multiplayer screen bywarconsole",
        ],
        timeout=90,
    )

    check(
        command, NAME,
        [*enter, SMALL_MAP, LABEL, None, CLOSE_HELP, None,
         secondary(*HELD), None, line(HELD, FIRST_LINE), None, OKAY, None,
         TERRITORY, None, CLOSE_HELP, *WAIT,
         secondary(*CONTESTED), None, line(CONTESTED, FIRST_LINE), None, OKAY, None,
         secondary(150, 200), None, line((150, 200), THIRD_LINE), *WAIT],
        None,
        extra=extra,
        ordered=[
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen rc1line",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen rc1line",
            "Multiplayer screen byviewprofiledialogue",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen rc1line",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen rc2line",
            "Multiplayer screen byviewprofiledialogue",
            "Multiplayer screen bymetaconsole",
            "Multiplayer screen rc3line",
            "Multiplayer screen bymetawarconsole",
        ],
        timeout=90,
    )

    def look(steps, run=command, replay=args.replay, *facts):
        """Return the regions drawn after some steps in the Crusades."""
        pictures = []
        check(run, NAME, [*enter, *steps, None, None], None, *facts,
              extra=["--boneyards-replay", replay], snapshot=True,
              pictures=pictures, timeout=90)
        picture = without_fire(pictures[0])
        return [*(region_digest(picture, PICTURE_WIDTH, *box) for box in REGIONS),
                region_digest(dimmed(picture), PICTURE_WIDTH, *BESIDE)]

    away = rest(300, 100)
    crusade = [*ALTUS_BATTLES, PEOPLE, away, None]
    # The first press tells of contested territories. The next two are far
    # enough from it, and from each other or not, to be a double click or not.
    told = [SMALL_MAP, KEEP_LIT, TERRITORY, None, CLOSE_HELP, None, click(244, 245)]
    runs = {
        # The pointer stays on the small map both times.
        "elsewhere": ([ELSEWHERE], command),
        "small map": ([SMALL_MAP], command),
        # S holds the tint on, and pressed again off, over the territory the console opens on.
        "lit": ([KEEP_LIT, away], command),
        "unlit": ([KEEP_LIT, None, KEEP_LIT, away], command),
        # In the middle of the map, only the window's place can differ.
        "middle": ([SMALL_MAP, KEEP_LIT, away], command),
        "menu": ([SMALL_MAP, KEEP_LIT, secondary(*HELD), away], command, args.replay,
                 "Multiplayer screen rc1line"),
        "tip": ([SMALL_MAP, KEEP_LIT, click(310, 6), away, *[None] * 60], command),
        "arrow": ([SMALL_MAP, KEEP_LIT, None, *[RIGHT] * 9, away], command),
        "centred": ([SMALL_MAP, KEEP_LIT, None, CENTRE, away], command),
        "inside": ([SMALL_MAP, KEEP_LIT, away, *[None] * RESTS], paced),
        "edge": ([SMALL_MAP, KEEP_LIT, rest(0, 240), *[None] * RESTS], paced),
        "opened": ([away], paced),
        "flashed": ([away, *[None] * FLASH_ENDS], paced),
        "people": (crusade, command),
        "overview": ([SMALL_MAP, KEEP_LIT, None, OVERVIEW, *WAIT, away], command),
        "details": ([DETAILS, *WAIT, away], command),
        "scrolled": ([DETAILS, *WAIT, *[SCROLL] * 3, away], command),
        "held": ([SMALL_MAP, secondary(*HELD), None, line(HELD, FIRST_LINE), *WAIT, away], command),
        "forming": ([*ALTUS_BATTLES, FIRST_BATTLE, *WAIT, away], command),
    }
    text = Path(args.replay).read_text(encoding="utf-8")
    if MEMBER not in text:
        sys.exit(f"{NAME}: the replay has no line {MEMBER!r}")
    with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(4) as pool:
        for name, member in (("other icon", OTHER_ICON), ("other side", OTHER_SIDE)):
            replay = Path(folder) / f"{name}.replay"
            replay.write_text(text.replace(MEMBER, member), encoding="utf-8")
            runs[name] = (crusade, command, replay)
        # What a page reads, changed in the service's answers.
        for page, old, new in (("overview", "The war for Darien", "A quiet year"),
                               ("details", "<U:conq_cnt=4>", "<U:conq_cnt=11>"),
                               ("held", "<U:conq_cnt=4>", "<U:conq_cnt=11>"),
                               ("forming", "<S:name=Siege of Altus>", "<S:name=Fall of Altus>")):
            replay = Path(folder) / f"other {page}.replay"
            replay.write_text(change(text, old, new), encoding="utf-8")
            runs[f"other {page}"] = (*runs[page], replay)
        passage = Path(folder) / "passage.replay"
        passage.write_text(
            change(text, "map_name=Sutek", "map_name=Varro Passage"), encoding="utf-8"
        )
        runs["passage"] = (*runs["details"], passage)
        news = Path(folder) / "news.replay"
        news.write_text(tell_news(text), encoding="utf-8")
        for name, column in (("double click", 244), ("two presses", 254)):
            # Okay closes the page of the details; the map has nothing there.
            runs[name] = ([*told, click(column, 245), *WAIT, OKAY, away, *WAIT], command, news)
        started = {name: pool.submit(look, *run) for name, run in runs.items()}
        seen = {name: run.result() for name, run in started.items()}

    def compare(first, second, moved, told):
        """The map differs, its frame too when the window moved, and nothing beside them."""
        one, other = seen[first], seen[second]
        if one[0] == other[0] or (one[1] != other[1]) != moved:
            sys.exit(f"{NAME}: {told}: {one} {other}")
        if one[2:4] != other[2:4]:
            sys.exit(f"{NAME}: the map is drawn over the console beside it: {one} {other}")

    compare("elsewhere", "small map", True, "the small map does not move the map's window")
    compare("middle", "arrow", True, "an arrow key does not move the map's window")
    compare("inside", "edge", True, "the pointer at the edge does not move the map's window")
    compare("middle", "centred", True, "C does not move the map's window")
    if seen["centred"][:4] != seen["lit"][:4]:
        sys.exit(f"{NAME}: C does not show the selected territory: {seen['centred']} {seen['lit']}")
    if seen["double click"][0] == seen["two presses"][0]:
        sys.exit(f"{NAME}: a double click does not ask for the details: {seen['double click']}")
    compare("lit", "unlit", False, "S does not change the selected territory")
    compare("opened", "flashed", False, "the selected territory does not flash")
    if seen["middle"][:4] != seen["inside"][:4]:
        sys.exit(f"{NAME}: the map does not stand still: {seen['middle']} {seen['inside']}")
    # The ranks' pictures are those of the rank and side, and not the War Room's.
    people, icon, side = (seen[name][4] for name in ("people", "other icon", "other side"))
    if people != icon or people == side:
        sys.exit(f"{NAME}: the people show the War Room's ranks: {people} {icon} {side}")
    pages = {name: seen[name][5] for name in ("overview", "details", "scrolled", "held", "forming")}
    if len(set(pages.values())) != len(pages):
        sys.exit(f"{NAME}: two pages look the same: {pages}")
    for name in ("overview", "details", "held", "forming"):
        if seen[f"other {name}"][5] == pages[name]:
            sys.exit(f"{NAME}: the {name} page does not show what the service answers")
    if seen["menu"][6] != seen["middle"][6]:
        sys.exit(f"{NAME}: the territory menu darkened the map")
    installed = any(f.name.lower() == "kingdoms.icd" for f in Path(os.environ["OA_KINGDOMS_GAME_DIR"]).iterdir())
    if (seen["tip"][8] != seen["middle"][8]) != installed:
        sys.exit(f"{NAME}: the map tip does not match the installation")
    # The page dims what is beside it, and leaves it otherwise as it was.
    if seen["overview"][6] != seen["middle"][-1]:
        sys.exit(f"{NAME}: the page is drawn over the map beside it")
    if seen["details"][7] == seen["passage"][7]:
        sys.exit(f"{NAME}: the page does not draw the territory's map")
    check_slow(command, Path(args.replay).with_name("kingdoms_meta_slow.replay"), enter)
    check_pages(command, extra, enter)
    check_host(command, extra, enter)
    print(f"{NAME}: ok")


if __name__ == "__main__":
    main()
