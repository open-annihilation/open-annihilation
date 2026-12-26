#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive a Kingdoms battle with a finger, with the mouse and with a gamepad.

The tablet's and the pad's screens pin the whole snapshot. A grip is checked by
the report line that grip alone adds. The phone is a window of a phone's size,
opened as a player's is: a run without a window has no size to be a phone by.
"""

from concurrent.futures import ThreadPoolExecutor
import sys

from battle_steps import check, click, key, without_seed

# Gilt 206, 173, 107, the colour the shared painter fills a Kingdoms control with.
GILT = (206, 173, 107)
# Whole pictures. Replaced from the first product run when the line says they differ.
TABLET = "af88697991172c788a06dd0ea13268603e2c96f91f52c01111e19c273ef7d514"
PAD = "9360a975af4dc640b3e99b6c0d69213d895a8ff447c45f3c689d8f8bb5688d0e"

# Steam Input reports the grips as F13..F16.
QUEUE = (1073741928, 104)
FORCE = (1073741929, 105)
ADD = (1073741930, 106)


def fixed_start():
    """Select fixed starts before Play, as the other battle checks do."""
    return [None, click(121, 298), click(564, 137), click(563, 432), None]


def finger(x, y):
    """Touch and release one point."""
    return [{"kind": "finger_down", "x": x, "y": y}, {"kind": "finger_up", "x": x, "y": y}]


def held(x, y, frames):
    """Rest a finger on one point for some frames, then lift it there."""
    return [[{"kind": "finger_down", "x": x, "y": y}], *[None] * frames,
            [{"kind": "finger_up", "x": x, "y": y}]]


def windowed(command):
    """The same run in a window, whose size says whether it is a phone's."""
    return [word for word in without_seed(command) if word != "--headless-check"]


def pad(button):
    """Press and release one gamepad button."""
    return [{"kind": "pad_down", "button": button}, {"kind": "pad_up", "button": button}]


def hold(code, scan):
    """Hold a grip down. The battle reads it on the clicks that follow."""
    return [{"kind": "key_down", "keycode": code, "scancode": scan}]


def order_ring(x, y):
    """Open the order ring, aim one wedge, and release R1."""
    return [
        {"kind": "pointer_move", "x": 320, "y": 200},
        {"kind": "pad_down", "button": "rb"},
        {"kind": "pointer_move", "x": x, "y": y},
        {"kind": "pad_up", "button": "rb"},
    ]


def overlay_cases(command, wait):
    """The screens, their hands and the grips."""
    # MONARCH is at design 8,136 size 56 by 28. Its centre is 36,150.
    # MENU is 8,8 size 56 by 28: the scan wants gilt and a darker label pixel.
    yield lambda: check(
        command, "tablet finger", fixed_start() + wait + [finger(36, 150), None], TABLET,
        "OA screen oa_touch_tablet scale 1000", "Selected local units:",
        timeout=180, label_box=(8, 8, 56, 28, GILT),
    )
    # MENU opens the installed menu. Pad B is not rewritten, so the menu stays
    # and no Clear command is issued.
    yield lambda: check(
        command, "tablet menu", fixed_start() + wait + [finger(36, 22), pad("b")], None,
        "OA screen oa_touch_tablet scale 1000", "F2Menu at ",
        timeout=180, without=("UnitCommand Clear", "F2Menu closed"),
    )
    # The left-handed preference mirrors MENU.
    yield lambda: check(
        command, "left-handed finger", fixed_start() + wait + [finger(476, 150), None], None,
        "OA screen oa_touch_tablet scale 1000", "Selected local units:",
        timeout=180, label_box=(448, 8, 56, 28, GILT),
        preferences={"open-annihilation.touch-left-handed": "1"},
    )
    # A move with no grip has neither the queue bit nor a second queued order.
    yield lambda: check(
        command, "pad move",
        fixed_start() + wait + [pad("up"), key(109, 16), click(200, 200)], None,
        "OA screen oa_pad_hud scale 1000", "MOVE slot",
        timeout=180, without=("Order queue bit", "Order force bit", "Order queue count"),
    )
    # QUEUE (F13) is the shift bit on that same move.
    yield lambda: check(
        command, "pad queue",
        fixed_start() + wait + [pad("up"), key(109, 16), hold(*QUEUE), click(200, 200)], None,
        "OA screen oa_pad_hud scale 1000", "Order queue bit", "MOVE slot",
        timeout=180, without=("Order force bit", "Order queue count"),
    )
    # FORCE (F14) is Control on that same move. QUEUE's bit stays off.
    yield lambda: check(
        command, "pad force",
        fixed_start() + wait + [pad("up"), key(109, 16), hold(*FORCE), click(200, 200),
                                 click(280, 220)],
        None,
        "OA screen oa_pad_hud scale 1000", "Order force bit",
        timeout=180, without=("Order queue bit",),
    )
    # ADD (F15) is Shift for a selection click. The opening field has one local
    # unit, so Shift on the monarch toggles him out. QUEUE does not: it shifts
    # orders, not selection.
    yield lambda: check(
        command, "pad queue keeps selection",
        fixed_start() + wait + [pad("up"), click(256, 185), hold(*QUEUE), click(256, 185)],
        None,
        "OA screen oa_pad_hud scale 1000", "Selected local units: 1.",
        timeout=180, without=("Selected local units: 0.",),
    )
    # The d-pad's down arrow gives no Kingdoms command, so it opens the pad
    # screen without selecting or moving the view. The monarch control and the
    # next-unit arrow would move the view away from the click.
    yield lambda: check(
        command, "pad add",
        fixed_start() + wait + [pad("down"), click(256, 185), None, hold(*ADD), click(256, 185)],
        None,
        "OA screen oa_pad_hud scale 1000", "Selected local units: 0.",
        timeout=180,
    )
    # R1 aims Stop. Cloak is not available to the monarch, so that wedge gives nothing.
    # The pad picture is this screen, with the order ring drawn as the last frame shows it.
    # The monarch can build, so HEAL is available.
    yield lambda: check(
        command, "pad and grip",
        fixed_start() + wait + [pad("up"), order_ring(320, 286), order_ring(246, 157)], PAD,
        "OA screen oa_pad_hud scale 1000", "UnitCommand Stop",
        timeout=180, label_box=(8, 351, 70, 28, GILT), without=("ToggleCloak",),
    )


# The shortest hold delay Settings offers, and more of a window's frames than it lasts. A run
# without a window draws them faster than that.
HOLD = {"open-annihilation.touch-hold-delay": "250"}
HOLD_FRAMES = 60
# The monarch's button on the tablet's screen, and what it reports.
MONARCH = finger(36, 150)
SELECTED = "Selected local units: 1."
LOST = "Selected local units: 0."


def finger_cases(command, wait):
    """What a finger reaches on a tablet: speed, chat, the build buttons and the order ring."""
    start = fixed_start() + wait
    # SPEED opens Slower and Faster beside it, and both stay for the next press. A run without
    # a window keeps to one speed.
    faster, slower = finger(160, 110), finger(160, 62)
    yield lambda: check(
        windowed(command), "tablet speed", start + [finger(36, 86), faster, faster, slower, None], None,
        ordered=("IncreaseSpeed", "Game speed 11 ", "IncreaseSpeed", "Game speed 12 ",
                 "DecreaseSpeed", "Game speed 11 "),
        timeout=180, notes=[],
    )
    # The mouse presses the same buttons once they show.
    yield lambda: check(
        windowed(command), "tablet speed with the mouse",
        start + [finger(400, 40), click(36, 86), click(160, 110), None], None,
        ordered=("IncreaseSpeed", "Game speed 11 "), timeout=180, notes=[],
    )
    # CHAT opens the line, which takes the text and Enter.
    yield lambda: check(
        command, "tablet chat",
        start + [finger(36, 118), [{"kind": "text", "text": "+contour"}], key(13, 40), None], None,
        "Console command contour", timeout=180,
    )
    # The second build button was under a group's button, which asked for that group.
    for hand, over in (("right", 96), ("left", 416)):
        yield lambda hand=hand, over=over: check(
            command, f"tablet build buttons, {hand} hand",
            start + [finger(36 if hand == "right" else 476, 150), None, None, finger(over, 411), None],
            None, SELECTED, "Place ", timeout=180, without=("RetrieveSquad",),
            preferences={"open-annihilation.touch-left-handed": "0" if hand == "right" else "1"},
        )
    # A held finger keeps the selection and opens the ring. Its top wedge sends the monarch to
    # the held point.
    ring = start + [MONARCH, None, None, *held(200, 160, HOLD_FRAMES)]
    yield lambda: check(
        windowed(command), "tablet held finger", ring + [finger(200, 74), None], None,
        ordered=(SELECTED, "UnitCommand Move", "MOVE slot"), timeout=180, without=(LOST,),
        preferences=HOLD, notes=[],
    )
    # A press beside the ring closes it, and does no more.
    yield lambda: check(
        windowed(command), "tablet ring closed", ring + [finger(400, 40), None], None, SELECTED,
        timeout=180, without=(LOST, "UnitCommand", "MOVE slot"), preferences=HOLD, notes=[],
    )


def phone_cases(command, wait):
    """A window of a phone's size, whose battle is drawn at 1040 by 480 and shown whole."""
    start = fixed_start() + wait
    options = dict(timeout=180, snapshot=True, size=(852, 393),
                   extra=("--resolution", "852x393"), notes=[])
    # GUARD is at 8,149 size 64 by 42 of the frame, which the window shows at 393 to 480.
    yield lambda: check(
        windowed(command), "phone finger", start + [finger(400, 200), None], None,
        "Battle frame: 1040x480", "OA screen oa_touch_phone scale 1000",
        label_box=(10, 125, 46, 28, GILT), without=("OA screen oa_touch_tablet",), **options,
    )
    # MENU has the speed and the chat line.
    menu = finger(862, 29)
    yield lambda: check(
        windowed(command), "phone menu",
        start + [menu, finger(724, 134), finger(724, 86), finger(724, 182), None,
                 [{"kind": "text", "text": "+contour"}], key(13, 40), None], None,
        ordered=("IncreaseSpeed", "Game speed 11 ", "DecreaseSpeed", "Game speed 10 ",
                 "Console command contour"), **options,
    )
    # A held finger opens the ring here too, and Escape closes it without the battle's menu.
    yield lambda: check(
        windowed(command), "phone held finger",
        start + [*held(300, 240, HOLD_FRAMES), key(27, 41), None], None,
        "OA screen oa_touch_phone scale 1000", without=("F2Menu",), preferences=HOLD, **options,
    )


def hand_cases(command, wait):
    """Neither hand's buttons lie on the minimap or the side panel.

    The match draws both in the frame's last 128 columns, and nothing there has the gilt the
    buttons are filled with. MENU's place in each hand says that the buttons show.
    """
    def clear(run, size, frame, hand, menu):
        name = f"{size[0]}x{size[1]} {hand} hand"
        pictures = []
        check(run, name, fixed_start() + wait + [finger(frame[0] // 2, frame[1] // 4), None], None,
              timeout=180, size=size, extra=("--resolution", f"{size[0]}x{size[1]}"), notes=[],
              label_box=(*menu, GILT), pictures=pictures,
              preferences={"open-annihilation.touch-left-handed": "01"[hand == "left"]})
        body = pictures[0].split(b"\n", 3)[3]
        first = size[0] - 128 * size[0] // frame[0]
        gilt = [(x, y) for y in range(size[1]) for x in range(first, size[0])
                if body[(y * size[0] + x) * 3:(y * size[0] + x) * 3 + 3] == bytes(GILT)]
        if gilt:
            sys.exit(f"{name}: a button lies on the minimap or the side panel at {gilt[0]}")

    # MENU for the right hand and for the left, in the window's pixels. Only a window is a phone.
    for run, size, frame, right, left in (
            (command, (640, 480), (640, 480), (8, 8, 56, 28), (448, 8, 56, 28)),
            (windowed(command), (852, 393), (1040, 480), (672, 8, 67, 32), (8, 8, 67, 32)),
            (command, (1024, 768), (1024, 768), (12, 12, 89, 44), (718, 12, 89, 44)),
            (command, (1366, 1024), (1366, 1024), (16, 16, 112, 56), (982, 16, 112, 56))):
        for hand, menu in (("right", right), ("left", left)):
            yield lambda case=(run, size, frame, hand, menu): clear(*case)


def main():
    command = sys.argv[1:]
    wait = [None] * 4
    jobs = [*overlay_cases(command, wait), *finger_cases(command, wait),
            *phone_cases(command, wait), *hand_cases(command, wait)]
    with ThreadPoolExecutor(max_workers=4) as pool:
        for done in [pool.submit(job) for job in jobs]:
            done.result()


if __name__ == "__main__":
    main()
