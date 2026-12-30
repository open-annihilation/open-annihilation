#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Press keys in a battle with no key layout chosen, then with one installed.

With none, each key runs its own row of the installed key table. With one, a
key of the layout runs its action, the action's old keys do nothing, and the
rest of the table stays. A binding changed in the key editor does the same.

The editor and the panel name the special weapon and the table's tags as
Kingdoms does, not in Total Annihilation's words or the data's. The editor lists
photo mode and has no page for the replay viewer, and the panel leaves the line a
message is typed on free and lists its keys.

The keys panel lists the keys over a running battle, and leads to the editor.
A gamepad opens, pages and closes it too.
On Linux the editor's Import and Share reach a file the system's dialog named.
"""

from concurrent.futures import ThreadPoolExecutor
import io
import os
from pathlib import Path
import re
import sys
import tempfile
import zipfile

from battle_steps import check, click, key, without_seed
from check_native_overlay import GEAR, SKIRMISH, Window, play as show
from check_native_skirmish import fixed_start
from check_native_touch_overlays import FORCE, order_ring, pad

LAYOUT = "open-annihilation.keys.layout"
LAYOUT_TEXT = """oakeys: 1
id: {id}
name: "Keys moved"
version: "1.0"
author: {{name: "Open Annihilation"}}
description: "Some orders on other keys."
tags: [mouse]
base: oa-default
bindings:
{bindings}
"""

SHIFT, CTRL, ALT = key(1073742049, 225), key(1073742048, 224), key(1073742050, 226)
EQUALS, MINUS = key(61, 46), key(45, 45)
PAUSE = key(1073741896, 72)
ENTER = key(13, 40)
F1, ESCAPE = key(1073741882, 58), key(27, 41)
KING = click(256, 185)


def letter(name):
    """A letter's press and release."""
    return key(ord(name), 4 + ord(name) - ord("a"))


def digit(number):
    """The press and release of 1 to 9."""
    return key(ord("0") + number, 29 + number)


def held(pressed, *modifiers):
    """Hold modifiers round one key press."""
    return [one[0] for one in modifiers] + pressed + [one[1] for one in reversed(modifiers)]


# Ctrl+/, and Cmd+/ on a Mac.
PANEL = held(key(47, 56), key(1073742051, 227) if sys.platform == "darwin" else CTRL)


def commands(report):
    """The commands the battle's keys ran, in order."""
    return re.findall(r"^Key command at tick \d+: (.*)\.$", report, re.MULTILINE)


def expect(name, report, expected):
    """Leave the check when the keys ran other commands than these."""
    ran = commands(report)
    if ran != expected:
        sys.exit(f"{name}: the keys ran {ran}, not {expected}\n{report}")
    print(f"{name}: {', '.join(ran)}")


def play(command, name, presses, **options):
    """Select the commander, then give each press frames of its own."""
    steps = fixed_start() + [KING, None, None]
    for press in presses:
        steps += [press, None]
    return check(command, name, steps, None, **options)


def put_layout(folder, layout_id, bindings):
    """Write a layout, in a folder named for its id."""
    layout = folder / layout_id
    layout.mkdir(parents=True)
    lines = "\n".join(f'  {action}: ["{chord}"]' for action, chord in bindings.items())
    (layout / "oakeys.yaml").write_text(
        LAYOUT_TEXT.format(id=layout_id, bindings=lines), encoding="utf-8")


def installed(command, name, bindings, presses, shared=False):
    """Play with a layout in the player's Keys folder.

    With `shared` no folder is named, and the layout is where Total
    Annihilation installs it.
    """
    with tempfile.TemporaryDirectory() as folder:
        user = Path(folder) / "Open Annihilation" if shared else Path(folder)
        put_layout(user / "Keys", "keys-moved", bindings)
        return play(command, name, presses, preferences={LAYOUT: "keys-moved"},
                    profile_home=folder, extra=[] if shared else ["--user-folder", folder])


def no_layout(command):
    """Each key runs its own row, and rows that share an action keep their own commands."""
    name = "no layout"
    report = play(command, name, [
        held(letter("f"), CTRL), held(letter("f"), CTRL, SHIFT)])
    expect(name, report, ["SelectUnits FACTORY", "SelectUnitsAdd FACTORY"])

    name = "no layout, squads"
    report = play(command, name, [
        held(digit(1), CTRL), held(digit(1), ALT), digit(1)])
    expect(name, report, ["CreateSquad 1", "CreateSquad 1 formation", "RetrieveSquad 1"])

    # Shift types a symbol on a digit, and the table has rows for ! # and * but not @.
    name = "no layout, Shift with digits"
    report = play(command, name, [held(digit(number), SHIFT) for number in (1, 2, 3, 8)])
    expect(name, report, ["ToggleDamageBars"] * 3)

    name = "no layout, monarch"
    report = play(command, name, [held(letter("m"), CTRL)])
    expect(name, report, ["SelectUnits Monarch, TrackUnit"])
    if "Tracking slot " not in report or "Selected local units: 1." not in report:
        sys.exit(f"{name}: the key did not select and track the commander\n{report}")

    # Both speed keys go in one frame, and leave the speed as it was.
    name = "no layout, Shift with ="
    report = play(command, name, [held(EQUALS, SHIFT) + MINUS])
    expect(name, report, ["IncreaseSpeed", "DecreaseSpeed"])
    speeds = [int(value) for value in re.findall(r"^Game speed (\d+) at tick", report, re.M)]
    if len(speeds) != 2 or speeds[0] != speeds[1] + 1:
        sys.exit(f"{name}: the speed did not rise {speeds}\n{report}")

    name = "no layout, paused"
    report = play(command, name, [PAUSE, letter("m")], ordered=[
        "Paused at tick ", "UnitCommand Move mode "], without=("Resumed at tick ",))
    expect(name, report, ["TogglePause", "UnitCommand Move"])


def chosen_layout(command):
    """The layout wins its keys, and the table keeps the others."""
    name = "stop on N"
    report = installed(command, name, {"order.stop": "N"}, [
        letter("n"), letter("s"), held(letter("s"), SHIFT), held(letter("n"), SHIFT), letter("g")])
    expect(name, report, ["UnitCommand Stop", "MoveToNextUnit", "UnitCommand Guard"])

    name = "speed on J"
    report = installed(command, name, {"game.speed-up": "J"}, [
        EQUALS, held(EQUALS, SHIFT), letter("j") + MINUS], shared=True)
    expect(name, report, ["IncreaseSpeed", "DecreaseSpeed"])

    # The camera's J does not take Shift+J, which the layout gives to Stop.
    name = "stop on Shift+J, zoom on J"
    report = installed(command, name, {"camera.zoom-in-key": "J", "order.stop": "Shift+J"}, [
        held(letter("j"), SHIFT), letter("j")])
    expect(name, report, ["UnitCommand Stop"])
    if report.count("Camera yaw ") != 1:
        sys.exit(f"{name}: J did not reach the camera once\n{report}")

    # The typed line has Home before the camera, and gives it back when it closes.
    name = "zoom on Home, Home in a typed line"
    home = key(0x4000004A, 74)
    report = installed(command, name, {"camera.zoom-in-key": "Home"}, [
        ENTER, [{"kind": "text", "text": "ello"}], home, [{"kind": "text", "text": "h"}], ENTER,
        home])
    if "Chat Player: hello" not in report or report.count("Camera yaw ") != 1:
        sys.exit(f"{name}: Home did not go to the line first, then to the camera\n{report}")

    # So has a letter: typing it does not move the camera.
    name = "zoom on J, J in a typed line"
    down, up = letter("j")
    typed = [down, {"kind": "text", "text": "j"}, up]
    report = installed(command, name, {"camera.zoom-in-key": "J"}, [
        ENTER, typed, ENTER, letter("j")])
    if "Chat Player: j" not in report or report.count("Camera yaw ") != 1:
        sys.exit(f"{name}: J did not go to the line first, then to the camera\n{report}")

    # The special order arms the special weapon, on the layout's key.
    name = "special weapon on J"
    report = installed(command, name, {"order.dgun": "J"}, [letter("j")])
    expect(name, report, ["UnitCommand SpecialWeapon"])

    # A held chord fires while the battle runs, with no key event of its own.
    name = "pause on a held J"
    down, up = letter("j")
    report = installed(command, name, {"game.pause": "J:hold"},
                       [[down], *[None] * 60, [up], PAUSE])
    expect(name, report, ["TogglePause"])


def named_for_one_run(command):
    """A layout of the command line plays for one run, without the player's own changes.

    It is an installed layout's id or a folder that is not installed, or the
    built-in one. The player's own changes put Stop on J, and G is the table's.
    """
    stop, guard = "UnitCommand Stop", "UnitCommand Guard"
    presses = [letter("s"), letter("g"), letter("j")]
    with tempfile.TemporaryDirectory() as folder:
        put_layout(Path(folder) / "Keys", "keys-moved", {"order.stop": "N"})
        put_layout(Path(folder) / "Keys", "own-oa-default", {"order.stop": "J"})
        put_layout(Path(folder) / "elsewhere", "keys-apart", {"order.stop": "J"})
        apart = str(Path(folder) / "elsewhere" / "keys-apart")
        for name, first, named, expected in (
                ("an installed layout for one run", [letter("n")], ["--keys", "keys-moved"],
                 [stop, guard]),
                ("a folder's layout for one run", [], ["--keys", apart], [guard, stop]),
                ("the built-in layout for one run", [], ["--keys-reset"], [stop, guard]),
                ("the player's own keys again", [], [], [guard, stop])):
            report = play(command, name, first + presses, profile_home=folder,
                          extra=["--user-folder", folder, *named])
            expect(name, report, expected)


def edited_keys(command):
    """Move Stop from S to J in the key editor, then press the keys in battle.

    The installed table gives Stop two keys. Only S is changed, so Shift+S and
    every other row stay the table's.
    """
    # Edit keys on Settings' Controls, the row of Stop and its page, the second
    # of its keys, the new key, Use J for Stop, Save changes, Settings' Cancel.
    edit = [click(497, 214), click(313, 250), key(13, 40), click(486, 254), letter("j"),
            click(492, 339), click(504, 383), click(455, 377)]
    presses = [letter("j"), letter("s"), held(letter("s"), SHIFT), letter("g")]
    expected = ["UnitCommand Stop", "UnitCommand Stop", "UnitCommand Guard"]
    opened = ["OA screen oa_settings", "OA screen oa_key-editor", "Key layout saved"]

    with tempfile.TemporaryDirectory() as folder:
        options = dict(profile_home=folder, extra=["--user-folder", folder])
        name = "stop on J from the editor"
        steps = [None, click(604, 36), click(153, 121), *edit, None]
        steps += [*fixed_start(), KING, None, None]
        for press in presses:
            steps += [press, None]
        report = check(command, name, steps, None, ordered=[*opened, "Key command at tick "],
                       **options)
        expect(name, report, expected)
        written = (Path(folder) / "Keys" / "own-oa-default" / "oakeys.yaml").read_text("utf-8")
        if "order.stop: [Shift+S, J]" not in written:
            sys.exit(f"{name}: the player's own layout does not have it\n{written}")
        name = "stop on J in the next run"
        expect(name, play(command, name, presses, **options), expected)

    with tempfile.TemporaryDirectory() as folder:
        name = "stop on J from a battle's editor"
        # Without the way to the Library, Edit keys lies higher on the card.
        edit[0] = click(497, 176)
        report = play(command, name, [letter("s"), F1, click(76, 278), *edit, ESCAPE, *presses],
                      profile_home=folder, extra=["--user-folder", folder],
                      ordered=["Key command at tick ", *opened, "F2Menu closed at tick ",
                               "Key command at tick "])
        expect(name, report, ["UnitCommand Stop", "F2Menu", *expected])


def used_from_the_library(command):
    """Use an installed layout from the key layout card, then play a battle by it.

    Undo on the notice takes the choice back, and the table plays alone.
    """
    # Settings' Controls, the card's Change layout, the layout's row, Use, and
    # Use for every game.
    use = [click(604, 36), click(153, 121), click(389, 214), click(386, 244), click(116, 383),
           ESCAPE, letter("y"), letter("n"), key(9, 43), ENTER]
    # The notice's button, the layout's page, the Library and Settings' Cancel.
    leave = [ESCAPE, ESCAPE, click(455, 377)]
    named = "Key layout in use: Keys moved"
    for name, button, shown, presses in (
            ("a layout used from the Library", key(32, 44), [named],
             [letter("n"), letter("s"), letter("g")]),
            ("the use undone", key(9, 43) + ENTER, [named, "Key layout in use: OA default"],
             [letter("s"), letter("g")])):
        with tempfile.TemporaryDirectory() as folder:
            put_layout(Path(folder) / "Keys", "keys-moved", {"order.stop": "N"})
            steps = [None]
            for press in [*use, button, *leave]:
                steps += [press, None]
            steps += [*fixed_start(), KING, None, None]
            for press in presses:
                steps += [press, None]
            report = check(command, name, steps, None,
                           ordered=["OA screen oa_library", *shown, "Key command at tick "],
                           profile_home=folder, extra=["--user-folder", folder])
            expect(name, report, ["UnitCommand Stop", "UnitCommand Guard"])


# What the Tags page lists: the units the installed table selects by a tag.
TAGS = ["Select attackers", "Select ballistic units", "Select boats", "Select builder units",
        "Select factory units", "Select flying units", "Select magic units", "Select melee units",
        "Select monarch", "Select naval units", "Select troops"]


def game_names(command):
    """The Keys screen and the keys panel speak Kingdoms' words."""
    window = Window("Kingdoms' names", (1280, 960), 100, interface="100")
    # Only a run with a window takes its size.
    command = [word for word in without_seed(command) if word != "--headless-check"]

    def run(name, *steps):
        shown = show(command, None, window, name, steps)
        if re.search(r"^Dialog (?:line|value) .*(?:D-gun|BLAST)", shown.report, re.M):
            shown.fail("it names the D-gun")
        return shown

    def lines(shown):
        return re.findall(r"^Dialog line (.*)$", shown.report, re.M)

    # Tab goes from the page's name to Change layout, then to Edit keys.
    steps = [GEAR, run("Settings", GEAR).press("settings.nav.controls"),
             key(9, 43) + key(9, 43) + key(32, 44)]
    keys = run("Common commands", *steps, [])
    if "Special weapon" not in lines(keys):
        keys.fail("Common commands does not list the special weapon")

    def to_the_end(shown, control):
        return shown.press(control)[:1] + [{"kind": "wheel", "dx": 0, "dy": -1}] * 30

    # The Tags category is below the last one in sight, and so is the last tag.
    steps.append(to_the_end(keys, "key-editor.nav.game"))
    keys = run("the last categories", *steps, [])
    steps.append(keys.press("key-editor.nav.mod.categories"))
    tags = run("Tags", *steps, [])
    last = run("the last tags", *steps, to_the_end(tags, "key-editor.list"), [])
    listed = {line for line in lines(tags) + lines(last) if line.startswith("Select ")}
    if listed != set(TAGS):
        last.fail(f"Tags lists {sorted(listed)}")
    panel = run("the keys panel", *SKIRMISH, PANEL, [])
    if "Special weapon" not in panel.report:
        panel.fail("the keys panel does not list the special weapon")
    print(f"{window.name}: Special weapon, {', '.join(TAGS)}")


def only_kingdoms_commands(command):
    """The editor lists photo mode, and has no category for the replay viewer, at either size."""
    command = [word for word in without_seed(command) if word != "--headless-check"]
    for points in ((640, 480), (1920, 1080)):
        window = Window("%dx%d" % points, points, 100, interface="100")
        settings = [GEAR, show(command, None, window, "Settings", [GEAR]).press("settings.nav.controls"),
                    key(9, 43) + key(9, 43) + key(32, 44)]
        shown = show(command, None, window, "the commands of Edit keys", [*settings, []])
        if "oa_key-editor" not in shown.screens:
            shown.fail("Edit keys did not open")
        # A small screen has the categories in a list that drops down.
        if "key-editor.category" in shown.controls:
            shown = show(command, None, window, "the categories of Edit keys",
                         [*settings, shown.press("key-editor.category"), []])
        if not re.search(r"^Dialog .*(?:Orders|nav\.orders)", shown.report, re.M):
            shown.fail("it does not show the categories")
        if not re.search(r"^Dialog (?:line|value|control) .*(?:Photo mode|nav\.photo)",
                         shown.report, re.M):
            shown.fail("it does not list photo mode")
        if re.search(r"^Dialog (?:line|value|control) .*(?:Watching|nav\.watching)",
                     shown.report, re.M):
            shown.fail("it lists the replay viewer")
        print(f"{shown.name}: photo mode, no replay viewer")


def panel_over_the_chat_line(command):
    """Enter opens the chat line under the keys panel, which leaves it free and lists its keys."""
    command = [word for word in without_seed(command) if word != "--headless-check"]
    for points in ((640, 480), (1920, 1080)):
        window = Window("%dx%d" % points, points, 100, interface="100")
        shown = show(command, None, window, "the keys panel and the chat line",
                     [*SKIRMISH, PANEL, ENTER, [], []])
        line = re.search(r"^Console line at (\d+),(\d+) size (\d+)x(\d+)$", shown.report, re.M)
        if not line:
            shown.fail("Enter did not open the chat line")
        panels = [place for name, *_, place in shown.dialogs if "keys-overlay" in name]
        if not panels:
            shown.fail("the panel does not show")
        _, top, _, down = (int(word) for word in panels[-1].split())
        if top + down > int(line[2]):
            shown.fail(f"the panel ends at {top + down}, over the line at {line[2]}")
        if "Send chat" not in shown.report:
            shown.fail("the panel does not list the chat line's keys")
        print(f"{shown.name}: the panel ends at {top + down}, the line begins at {line[2]}")


def keys_panel(command):
    """Open the keys panel over a running battle, and close it every way.

    The battle goes on under it: Stop answers, a click on the panel gives no
    order, and one beside it does. Edit keys opens the editor.
    """
    # On the panel, on the battlefield beside it, its close mark and Edit keys.
    panel, field, close, edit = click(120, 300), click(300, 300), click(227, 28), click(178, 28)
    opened, closed = "Keys overlay open\n", "Keys overlay closed\n"
    moved = "MOVE slot "

    name = "the keys panel"
    report = play(command, name, [
        PANEL, letter("s"), ESCAPE, letter("s"), PANEL, PANEL, PANEL, close, letter("g")],
        ordered=[opened, "UnitCommand Stop", closed, "UnitCommand Stop",
                 opened, closed, opened, closed, "UnitCommand Guard"], without=("OA screen f2menu",))
    expect(name, report, ["UnitCommand Stop", "UnitCommand Stop", "UnitCommand Guard"])

    name = "a click on the keys panel"
    play(command, name, [PANEL, letter("m"), panel], ordered=[opened, "UnitCommand Move mode "],
         without=(moved, closed))
    name = "a click beside the keys panel"
    play(command, name, [PANEL, letter("m"), field],
         ordered=[opened, "UnitCommand Move mode ", moved], without=(closed,))

    name = "the keys panel on J"
    report = installed(command, name, {"ui.keys-overlay": "J"}, [letter("j"), PANEL, letter("j")])
    if report.count(opened) != 1 or report.count(closed) != 1:
        sys.exit(f"{name}: J alone did not open and close it\n{report}")

    name = "the editor from the keys panel"
    play(command, name, [PANEL, edit], ordered=[opened, "OA screen oa_key-editor", closed])


def keys_panel_by_pad(command):
    """Open, page and close the keys panel with a gamepad's buttons.

    They are Total Annihilation's: View held with R1 opens and closes it on a
    pad with grips, L1 and R1 page it, View's tap closes it and Y edits keys.
    """
    opened, closed = "Keys overlay open\n", "Keys overlay closed\n"
    down, up = pad("back")
    grips, chord = [pad("up"), key(*FORCE)], [[down], pad("rb"), [up]]
    stop = order_ring(320, 286)

    # R1 is the panel's while it shows, and opens the order ring again after.
    name = "the keys panel by gamepad"
    report = play(command, name, [*grips, *chord, stop, pad("back"), stop],
                  ordered=[opened, closed, "UnitCommand Stop"])
    # The D-pad's up selects the monarch.
    expect(name, report, ["SelectUnits Monarch, TrackUnit", "UnitCommand Stop"])
    if report.count(opened) != 1 or report.count(closed) != 1:
        sys.exit(f"{name}: View's release closed or opened the panel\n{report}")

    name = "the keys panel by gamepad, twice"
    play(command, name, [*grips, *chord, *chord], ordered=[opened, closed])

    # A pad without grips has no button that opens it.
    name = "the keys panel closed by a pad without grips"
    play(command, name, [pad("up"), PANEL, pad("back"), stop],
         ordered=[opened, closed, "UnitCommand Stop"])

    name = "the editor from the keys panel by gamepad"
    play(command, name, [*grips, *chord, pad("y")],
         ordered=[opened, "OA screen oa_key-editor", closed])

    name = "the keys panel's pages by gamepad"
    pictures = []
    for pages in ([None, None], [pad("rb"), None], [pad("rb"), pad("lb")]):
        play(command, name, [*grips, *chord, *pages], pictures=pictures, snapshot=True,
             ordered=[opened], without=(closed,))
    first, paged, back = pictures
    if first == paged or first != back:
        sys.exit(f"{name}: R1 moved the list {first != paged}, L1 moved it back {first == back}")
    print(f"{name}: R1 and L1")


def chosen_files(command):
    """Import keys from a file the system's dialog names, and share them to another.

    SDL asks for a file with the program zenity where it is told to. This one
    answers at once, so the run needs no display.
    """
    with tempfile.TemporaryDirectory() as folder:
        picked = Path(folder) / "picked"
        picked.mkdir()
        settings, shared = picked / "Settings.ini", picked / "mine.oakeys"
        settings.write_text("[Settings]\nWhiteboardKey=114\n", encoding="utf-8")
        asked = picked / "zenity"
        asked.write_text(f"""#!/bin/sh
case " $* " in
*" --version "*) echo 4.0.1 ;;
*" --save "*) echo '{shared}' ;;
*) echo '{settings}' ;;
esac
""", encoding="utf-8")
        asked.chmod(0o755)
        told = ["env", "SDL_FILE_DIALOG_DRIVER=zenity", f"PATH={picked}{os.pathsep}{os.environ['PATH']}"]
        more = click(374, 383)
        steps = [
            PANEL, click(178, 28),
            # Import, Choose another file and Import 1 key.
            more, click(300, 200), click(164, 270), click(498, 294),
            # Share, its name, Save File, Close and Save changes.
            more, click(300, 349), [{"kind": "text", "text": "Mine"}], click(492, 235),
            click(510, 375), click(504, 383)]
        name = "keys imported and shared by file"
        play([*told, *command], name, steps, profile_home=folder,
             extra=["--user-folder", folder],
             ordered=["OA screen oa_key-editor", "Key layout saved"])
        draw = "whiteboard.draw: [F3]"
        kept = (Path(folder) / "Keys" / "own-oa-default" / "oakeys.yaml").read_text("utf-8")
        with zipfile.ZipFile(io.BytesIO(shared.read_bytes())) as package:
            sent = package.read("oakeys.yaml").decode("utf-8")
        for place, text in (("the player's own layout", kept), ("the shared file", sent)):
            if draw not in text:
                sys.exit(f"{name}: {place} does not have {draw}\n{text}")
        print(f"{name}: {draw}")


def main(command):
    """Run the battles, two at a time."""
    parts = [no_layout, chosen_layout, named_for_one_run, used_from_the_library, edited_keys,
             keys_panel, keys_panel_by_pad, game_names, only_kingdoms_commands,
             panel_over_the_chat_line]
    # Elsewhere the system's own dialog asks, and nobody would answer it.
    if sys.platform.startswith("linux"):
        parts.append(chosen_files)
    with ThreadPoolExecutor(max_workers=2) as pool:
        for done in [pool.submit(part, command) for part in parts]:
            done.result()


if __name__ == "__main__":
    main(sys.argv[1:])
