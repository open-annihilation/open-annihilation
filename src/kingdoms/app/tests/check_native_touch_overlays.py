#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Drive a Kingdoms battle with a finger and with a gamepad.

Each screen (tablet, phone, pad) pins the whole snapshot. A grip is checked by
the report line that grip alone adds.
"""

import sys

from battle_steps import check, click, key

# Gilt 206, 173, 107, the colour the shared painter fills a Kingdoms control with.
GILT = (206, 173, 107)
# Whole pictures. Replaced from the first product run when the line says they differ.
TABLET = "5ac3fa74f70e4d2b5501573abc1c7e2d4b0c21d14a822b150d294fcc7f484877"
PHONE = "39c885203e8f162af78caa0b64ab1ad10a4a99dea6311b6b4c5f93b082e62cca"
PAD = "66730eba5b86144c483cb0c54b60c6f59d433108baeaf79b3b8d8891dfa9d97c"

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


def main():
    command = sys.argv[1:]
    wait = [None] * 4
    # MONARCH is at design 8,136 size 56 by 28. Its centre is 36,150.
    # MENU is 8,8 size 56 by 28: the scan wants gilt and a darker label pixel.
    check(
        command, "tablet finger", fixed_start() + wait + [finger(36, 150), None], TABLET,
        "OA screen oa_touch_tablet scale 1000", "Touch pinch zoom off", "Selected local units:",
        timeout=180, label_box=(8, 8, 56, 28, GILT),
    )
    # MENU opens the installed menu. Pad B is not rewritten, so the menu stays
    # and no Clear command is issued.
    check(
        command, "tablet menu", fixed_start() + wait + [finger(36, 22), pad("b")], None,
        "OA screen oa_touch_tablet scale 1000", "F2Menu at ",
        timeout=180, without=("UnitCommand Clear", "F2Menu closed"),
    )
    # The left-handed preference mirrors MENU.
    check(
        command, "left-handed finger", fixed_start() + wait + [finger(604, 150), None], None,
        "OA screen oa_touch_tablet scale 1000", "Selected local units:",
        timeout=180, label_box=(576, 8, 56, 28, GILT),
        preferences={"open-annihilation.touch-left-handed": "1"},
    )
    # A move with no grip has neither the queue bit nor a second queued order.
    check(
        command, "pad move",
        fixed_start() + wait + [pad("up"), key(109, 16), click(200, 200)], None,
        "OA screen oa_pad_hud scale 1000", "MOVE slot",
        timeout=180, without=("Order queue bit", "Order force bit", "Order queue count"),
    )
    # QUEUE (F13) is the shift bit on that same move.
    check(
        command, "pad queue",
        fixed_start() + wait + [pad("up"), key(109, 16), hold(*QUEUE), click(200, 200)], None,
        "OA screen oa_pad_hud scale 1000", "Order queue bit", "MOVE slot",
        timeout=180, without=("Order force bit", "Order queue count"),
    )
    # FORCE (F14) is Control on that same move. QUEUE's bit stays off.
    check(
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
    check(
        command, "pad queue keeps selection",
        fixed_start() + wait + [pad("up"), click(256, 185), hold(*QUEUE), click(256, 185)],
        None,
        "OA screen oa_pad_hud scale 1000", "Selected local units: 1.",
        timeout=180, without=("Selected local units: 0.",),
    )
    # The d-pad's down arrow gives no Kingdoms command, so it opens the pad
    # screen without selecting or moving the view. The monarch control and the
    # next-unit arrow would move the view away from the click.
    check(
        command, "pad add",
        fixed_start() + wait + [pad("down"), click(256, 185), None, hold(*ADD), click(256, 185)],
        None,
        "OA screen oa_pad_hud scale 1000", "Selected local units: 0.",
        timeout=180,
    )
    # R1 aims Stop. Cloak is not available to the monarch, so that wedge gives nothing.
    # The pad picture is this screen, with the order ring drawn as the last frame shows it.
    # The monarch can build, so HEAL is available.
    check(
        command, "pad and grip",
        fixed_start() + wait + [pad("up"), order_ring(320, 286), order_ring(246, 157)], PAD,
        "OA screen oa_pad_hud scale 1000", "UnitCommand Stop",
        timeout=180, label_box=(8, 397, 70, 28, GILT), without=("ToggleCloak",),
    )
    # 852 by 393 is a phone. The menu stays 640 by 480; the battle picture does not.
    check(
        command, "phone finger",
        fixed_start() + wait + [finger(400, 200), None], PHONE,
        "OA screen oa_touch_phone scale 818", "Touch pinch zoom off",
        timeout=180, label_box=(6, 178, 52, 27, GILT), snapshot=True, size=(852, 393),
        extra=("--resolution", "852x393", "--match-ticks", "1"),
    )


if __name__ == "__main__":
    main()
