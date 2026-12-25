#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that the menus take a click where they are drawn once the Screen Size changes.

The game runs through its main loop on the dummy SDL drivers with --fark, as
check_native_automation.py starts it, in its 1920x1080 window. Its pointer
events are sent in the window's own pixels, at points worked out from the
window's size alone: a click lands on a button only where the game maps the
window as it now draws it, not through the mapping the endpoint would use
to place a point of the canvas.

- On the menus, Single Player's Options and their Visuals step Screen Size
  down to 800 x 600, and OK applies it: the window is then 800x600, and a
  click at the centre of Skirmish, where the 640x480 menu is drawn scaled to
  fill that window, opens the skirmish setup.
- In the skirmish it starts, the match is laid out at that window's size. The
  game menu's Options offer no Screen Size under Visuals, and OK leaves the
  window as it was. A click at the centre of the game menu's Options, in the
  window's own pixels, then opens them again.
"""
import argparse
from pathlib import Path
import sys
import tempfile
import time
import native_offline

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_native_automation as automation  # noqa: E402

AutomationFailure = automation.AutomationFailure
# The game's canvas on the menus, in its own pixels.
CANVAS = (640, 480)
# The size chosen on the menus, as Screen Size shows it.
MENU_SIZE = (800, 600)
# The most clicks on Screen Size's arrow a size may take. A click moves the
# knob a pixel; from a size's own place, one down shows the next size down.
MOST_CLICKS = 40
# F2, which opens the game menu: SDL's scancode and key code.
F2 = (59, 0x4000003B)


def size_words(size):
    """A size as Screen Size shows it once its slider moves, such as 800 X 600."""
    return f"{size[0]} X {size[1]}"


def wait_control(client, name, timeout=automation.TIMEOUT):
    """Waits for a control of a name to be listed, and returns it."""
    deadline = time.monotonic() + timeout
    while True:
        for control in client.request("controls").get("controls", []):
            if control.get("name") == name and control.get("visible", True):
                return control
        if time.monotonic() > deadline:
            raise AutomationFailure(f"{name} was never listed")
        time.sleep(0.1)


def reconnect(client, endpoint):
    """Ends a client and connects another, whose hello gives the window as it is now.

    Returns the new client and its hello.
    """
    client.close()
    deadline = time.monotonic() + automation.TIMEOUT
    while True:
        fresh = automation.Client(endpoint["address"])
        hello = fresh.request("hello", versions=[1], client="check", token=endpoint["token"])
        if hello.get("ok"):
            return fresh, hello
        fresh.close()
        if not automation.refused(hello, "busy") or time.monotonic() > deadline:
            raise AutomationFailure(f"hello was answered {hello}")
        time.sleep(0.1)


def window_size(hello):
    """The window's size in its own pixels, as hello gives it."""
    window = hello.get("window", {})
    return window.get("width"), window.get("height")


def choose_screen_size(client, screen, size):
    """Clicks the down arrow of the Visuals' Screen Size slider until it shows a size.

    The arrow is at the slider's left end, as wide as the slider is tall.
    """
    words = size_words(size)
    x, y, width, height = wait_control(client, "VIDSLDR")["rect"]
    point = (x + height // 2, y + height // 2)
    for _ in range(MOST_CLICKS):
        if wait_control(client, "VIDVAL").get("text") == words:
            return
        answer = client.request("input", expect_screen=screen,
                                events=automation.click_events(*point))
        if not answer.get("ok"):
            raise AutomationFailure(f"the click on Screen Size was answered {answer}")
    shown = wait_control(client, "VIDVAL").get("text")
    if shown != words:
        raise AutomationFailure(f"Screen Size shows {shown}, not {words}")


def click_window(client, screen, point):
    """Clicks a point of the window, in its own pixels."""
    answer = client.request("input", expect_screen=screen,
                            events=automation.click_events(point[0], point[1], "window"))
    if not answer.get("ok"):
        raise AutomationFailure(f"the click at {point} in the window was answered {answer}")


def menu_point(window, control):
    """The window pixel at the centre of a menu's control, worked out from the window's size.

    The 640x480 canvas is drawn as large as the window allows, its shape kept,
    in the middle of the window.
    """
    x, y, width, height = control["rect"]
    scale = min(window[0] / CANVAS[0], window[1] / CANVAS[1])
    left = (window[0] - CANVAS[0] * scale) / 2
    top = (window[1] - CANVAS[1] * scale) / 2
    return (round(left + (x + width / 2) * scale), round(top + (y + height / 2) * scale))


def check_menus(client, endpoint):
    """Applies a Screen Size on the menus and clicks Skirmish where it is drawn.

    Returns the client connected at the end.
    """
    automation.click_control(client, "SINGLE", "main_menu")
    automation.wait_screen(client, "single_player")
    automation.click_control(client, "Options", "single_player")
    automation.wait_screen(client, "options")
    automation.click_control(client, "VISUALS", "options")
    automation.wait_screen(client, "visuals")
    choose_screen_size(client, "visuals", MENU_SIZE)
    automation.click_control(client, "PREV", "visuals")
    automation.wait_screen(client, "single_player")
    client, hello = reconnect(client, endpoint)
    window = window_size(hello)
    if window != MENU_SIZE:
        raise AutomationFailure(f"OK on Screen Size {size_words(MENU_SIZE)} left the window at "
                                f"{window}")
    skirmish = wait_control(client, "Skirmish")
    point = menu_point(window, skirmish)
    click_window(client, "single_player", point)
    try:
        automation.wait_screen(client, "skirmish")
    except AutomationFailure as failure:
        raise AutomationFailure(f"a click at {point} in the {window} window, on Skirmish, did "
                                f"not open the skirmish setup: {failure}") from failure
    return client


def check_match(client, endpoint):
    """Clicks a match's game menu's Options where it is drawn, at the size the menus chose.

    Returns the client connected at the end.
    """
    automation.click_control(client, "Start", "skirmish")
    automation.wait_screen(client, "match")
    scancode, keycode = F2
    pressed = client.request("input", expect_screen="match", events=[
        {"kind": "key_down", "key": "F2", "scancode": scancode, "keycode": keycode},
        {"kind": "key_up", "key": "F2", "scancode": scancode, "keycode": keycode}])
    if not pressed.get("ok"):
        raise AutomationFailure(f"F2 in the match was answered {pressed}")
    wait_control(client, "PREFS")
    automation.click_control(client, "PREFS", "match")
    wait_control(client, "VISUALS")
    automation.click_control(client, "VISUALS", "match")
    wait_control(client, "GAMMA")
    offered = [control.get("name") for control in client.request("controls").get("controls", [])
               if control.get("name", "").startswith("VID") and control.get("visible", True)]
    if offered:
        raise AutomationFailure(f"the match's Visuals offer a Screen Size: {offered}")
    automation.click_control(client, "PREV", "match")
    wait_control(client, "PREFS")
    client, hello = reconnect(client, endpoint)
    window = window_size(hello)
    canvas = hello.get("canvas", {})
    if window != MENU_SIZE or (canvas.get("width"), canvas.get("height")) != MENU_SIZE:
        raise AutomationFailure(f"OK on the match's Visuals left the window at {window} and the "
                                f"match at {canvas}, not at {size_words(MENU_SIZE)}")
    # The match is laid out at the window's size: a pixel of its canvas is a
    # pixel of the window.
    x, y, width, height = wait_control(client, "PREFS")["rect"]
    point = (x + width // 2, y + height // 2)
    click_window(client, "match", point)
    deadline = time.monotonic() + automation.TIMEOUT
    while not any(control.get("name") == "VISUALS"
                  for control in client.request("controls").get("controls", [])):
        if time.monotonic() > deadline:
            raise AutomationFailure(f"a click at {point} in the {window} window, on the game "
                                    "menu's Options, did not open them")
        time.sleep(0.1)
    return client


def check(native, game_dir, workdir):
    """Drives the game; raises AutomationFailure when a click misses."""
    game = automation.Game(native, game_dir, workdir)
    client = None
    try:
        endpoint = game.endpoint()
        client = automation.Client(endpoint["address"])
        hello = client.request("hello", versions=[1], client="check", token=endpoint["token"])
        if not hello.get("ok"):
            raise AutomationFailure(f"hello was answered {hello}")
        automation.wait_screen(client, "main_menu")
        client = check_menus(client, endpoint)
        client = check_match(client, endpoint)
        if not client.request("quit").get("ok"):
            raise AutomationFailure("quit was refused")
        game.wait_end()
    except (AutomationFailure, OSError, ValueError) as failure:
        game.stop()
        game.take_output()
        print("\n".join(f"game: {line}" for line in game.lines))
        if isinstance(failure, AutomationFailure):
            raise
        raise AutomationFailure(f"{type(failure).__name__}: {failure}") from failure
    finally:
        if client is not None:
            client.close()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--native", required=True, type=Path, help="the game's executable")
    parser.add_argument("--game-dir", required=True, type=Path, help="the installed game")
    parser.add_argument("--scratch-root", type=Path, help="where the check's own folder is made")
    args = parser.parse_args(argv)
    if args.scratch_root:
        args.scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.scratch_root) as scratch:
        try:
            check(args.native, args.game_dir, Path(scratch))
        except AutomationFailure as failure:
            print(f"native-automation-screen-size: {failure}", file=sys.stderr)
            return 1
    print("native-automation-screen-size: the menus took the clicks where they are drawn, "
          "on the menus and in a match, after the Screen Size changed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
