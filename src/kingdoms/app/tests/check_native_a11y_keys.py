#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The accessibility keys through the running game.

The numpad presses a main-menu button. In a battle the focus ring is in the
frame and leaves with Escape, and the hold ring is in the frame while a
self-destruct waits, which then runs once. Pictures are written at the window
size named by --resolution.
"""

import argparse
import os
import re
import struct
import sys
import tempfile
import time
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import check_native_automation as automation  # noqa: E402
import check_native_fark as fark  # noqa: E402

Failure = fark.Failure
# SDL scancodes. The numpad names are the keypad, not the digit row.
F8 = 65
KP_2, KP_4, KP_5, KP_6, KP_8 = 90, 92, 93, 94, 96
CTRL, ESCAPE, TAB, D = fark.CTRL, fark.ESCAPE, fark.TAB, fark.D
SCALE = max(1.0, float(os.environ.get("OA_TEST_TIMEOUT_SCALE", "1")))
LIMIT = 90.0 * SCALE
FOCUS = re.compile(r"HUD focus BuildMenu (.+) (\d+),(\d+) (\d+)x(\d+)")
HOLD = re.compile(r"Hold ring (\d+)/1000")
KEYS = """oakeys: 1
id: a11y-keys-check
name: Accessibility keys check
version: "1"
author: {name: check}
description: Binds the battle focus for the running check.
tags: [accessibility]
base: oa-default
bindings:
  ui.hud-focus: ["@F8"]
"""
# The build grid is drawn for the selected monarch. The stock profile leaves
# the selection empty, so this check turns Select Commander at Start on.
MOD = """oamod: 1
id: a11y-keys-mod
name: Accessibility keys check
version: "1"
requires: {base: tak-30bb, catalogue: 1}
author: {name: check}
packaging: {revision: 1, date: 2026-12-29, packager: Open Annihilation}
hacks: {ui.select-commander-at-start: true}
"""


class Player(fark.Player):
    """A player that can hold a key down across frames."""

    def hold(self, *scancodes):
        self.client.ask(
            "input", events=[{"kind": "key_down", "scancode": code} for code in scancodes]
        )

    def release(self, *scancodes):
        self.client.ask(
            "input", events=[{"kind": "key_up", "scancode": code} for code in scancodes]
        )


def write_png(path, width, height, rgb):
    """Writes one RGB picture. The rows are packed with no padding."""

    def chunk(tag, data):
        return (
            struct.pack(">I", len(data))
            + tag
            + data
            + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        )

    raw = b"".join(b"\x00" + rgb[row * width * 3 : (row + 1) * width * 3] for row in range(height))
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw, 1))
        + chunk(b"IEND", b"")
    )


def fit_window(pixels, width, height, window, place):
    """Puts the frame on a picture of the window's size."""
    window_w, window_h = window
    if (width, height) == (window_w, window_h):
        return pixels, width, height
    canvas = bytearray(window_w * window_h * 3)
    if place and len(place) == 4 and place[2] == width and place[3] == height:
        left, top = place[0], place[1]
        if left >= 0 and top >= 0 and left + width <= window_w and top + height <= window_h:
            for row in range(height):
                start = ((top + row) * window_w + left) * 3
                canvas[start : start + width * 3] = pixels[row * width * 3 : (row + 1) * width * 3]
            return bytes(canvas), window_w, window_h
    for row in range(window_h):
        source_row = min(height - 1, row * height // window_h)
        for column in range(window_w):
            source_column = min(width - 1, column * width // window_w)
            at = (source_row * width + source_column) * 3
            into = (row * window_w + column) * 3
            canvas[into : into + 3] = pixels[at : at + 3]
    return bytes(canvas), window_w, window_h


def save_picture(client, path, window):
    """Saves the presented frame at the window's size and prints its path."""
    image, pixels = fark.pictured(client)
    fitted, width, height = fit_window(
        pixels, image["width"], image["height"], window, image.get("window_rect")
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    write_png(path, width, height, fitted)
    print(f"PICTURE {path.resolve()}", flush=True)
    return image, pixels


def crop(pixels, width, height, x, y, box_w, box_h):
    x, y = max(0, x), max(0, y)
    box_w = min(box_w, width - x)
    box_h = min(box_h, height - y)
    if box_w <= 0 or box_h <= 0:
        return b""
    rows = (pixels[(row * width + x) * 3 : (row * width + x + box_w) * 3] for row in range(y, y + box_h))
    return b"".join(rows)


def count_olive(pixels):
    """Pixels near the focus ring's light accent, after the frame's five-bit colour."""
    found = 0
    for index in range(0, len(pixels), 3):
        red, green, blue = pixels[index], pixels[index + 1], pixels[index + 2]
        if green > 180 and red > 130 and blue < 160 and green > red and green > blue + 25:
            found += 1
    return found


def count_accent(pixels):
    """Pixels near the hold ring's accent."""
    found = 0
    for index in range(0, len(pixels), 3):
        red, green, blue = pixels[index], pixels[index + 1], pixels[index + 2]
        if green > 150 and 90 < red < 210 and blue < 130 and green > blue + 40 and green > red:
            found += 1
    return found


def lines_of(player):
    player.game.take_output()
    return player.game.lines


def steer(player, rect):
    """Holds the numpad until the pointer sits inside the button."""
    x, y, width, height = rect
    target_x, target_y = x + width // 2, y + height // 2
    pad = 4 if width > 12 and height > 12 else 0
    held = set()
    deadline = time.monotonic() + LIMIT

    def set_held(want):
        for code in held - want:
            player.release(code)
        for code in want - held:
            player.hold(code)
        held.clear()
        held.update(want)

    pointer = player.screen()["pointer"]
    while time.monotonic() < deadline:
        pointer = player.screen()["pointer"]
        inside = (
            x + pad <= pointer["x"] <= x + width - 1 - pad
            and y + pad <= pointer["y"] <= y + height - 1 - pad
        )
        if inside:
            set_held(set())
            return pointer
        want = set()
        if pointer["x"] < target_x - 2:
            want.add(KP_6)
        elif pointer["x"] > target_x + 2:
            want.add(KP_4)
        if pointer["y"] < target_y - 2:
            want.add(KP_2)
        elif pointer["y"] > target_y + 2:
            want.add(KP_8)
        set_held(want)
        time.sleep(0.05)
    set_held(set())
    raise Failure(f"the numpad did not reach {rect}: {pointer}")


def menu_click(player, pictures, window):
    """Presses a main-menu button with the numpad and saves that press.

    Options stays on the main menu while it is held, and draws its pressed
    face. Play the Machine leaves on the press, so that click comes after the
    picture and is what opens the skirmish.
    """
    player.reach("mainmenu1", [])
    options = automation.find_control(player.client, "Options")
    steer(player, options["rect"])
    player.hold(KP_5)
    time.sleep(0.15)
    if player.screen()["screen"] != "mainmenu1":
        raise Failure("Options left the main menu before its pressed face could be pictured")
    save_picture(player.client, pictures / "menu-numpad.png", window)
    # A release on the button would open Options. The numpad starts slowly,
    # so a fixed wait can still be over the button when the key comes up.
    # Move until the pointer is above the button, then let the button go.
    player.hold(KP_8)
    above = time.monotonic() + LIMIT
    left_button = False
    while time.monotonic() < above:
        pointer = player.screen()["pointer"]
        if pointer["y"] < options["rect"][1]:
            left_button = True
            break
        time.sleep(0.05)
    player.release(KP_8)
    player.release(KP_5)
    if not left_button:
        raise Failure(f"the pointer stayed on Options: {player.screen()['pointer']}")
    if player.screen()["screen"] != "mainmenu1":
        raise Failure("releasing the numpad off Options left the main menu")
    play = automation.find_control(player.client, "PlayComputer")
    steer(player, play["rect"])
    player.hold(KP_5)
    time.sleep(0.2)
    player.release(KP_5)
    player.reach("battlemenusingle")


def focus_ring(player, pictures, window):
    """The ring is on a build button, then gone after Escape."""
    player.press("Play")
    player.reach("battle")
    player.until("panels", lambda shown: shown["tick"] > 5, seconds=LIMIT)
    player.hold(F8)
    player.release(F8)
    deadline = time.monotonic() + LIMIT
    found = None
    while time.monotonic() < deadline and found is None:
        for line in lines_of(player):
            match = FOCUS.search(line)
            if match:
                found = match
        if found is None:
            player.key(TAB)
            time.sleep(0.05)
    if found is None:
        said = [line for line in lines_of(player) if line.startswith("HUD focus")]
        raise Failure(f"no build button took the focus: {said[-12:]}")
    left, top, width, height = (int(found.group(index)) for index in range(2, 6))
    image, pixels = save_picture(player.client, pictures / "focus-build.png", window)
    shown = crop(
        pixels, image["width"], image["height"], left - 6, top - 6, width + 12, height + 12
    )
    focused = count_olive(shown)
    player.key(ESCAPE)
    time.sleep(0.3)
    image, pixels = fark.pictured(player.client)
    cleared = count_olive(
        crop(pixels, image["width"], image["height"], left - 6, top - 6, width + 12, height + 12)
    )
    print(f"focus pixels {focused} then {cleared}", flush=True)
    if focused < 4:
        raise Failure(f"the focus ring is not in the frame: {focused} olive pixels")
    if cleared > focused - 4:
        raise Failure(f"Escape left the focus ring: {focused} then {cleared}")


def hold_ring(player, pictures, window):
    """The ring shows while self-destruct waits, and the command runs once."""
    before = sum(1 for line in lines_of(player) if line.startswith("SelfDestruct for "))
    image, pixels = fark.pictured(player.client)
    quiet = count_accent(pixels)
    player.hold(CTRL)
    player.hold(fark.A)
    player.release(fark.A)
    player.hold(D)
    deadline = time.monotonic() + LIMIT
    saved = False
    while time.monotonic() < deadline:
        told = [int(match.group(1)) for line in lines_of(player) if (match := HOLD.search(line))]
        ran = sum(1 for line in player.game.lines if line.startswith("SelfDestruct for "))
        if told and 300 <= told[-1] <= 800 and ran == before and not saved:
            image, pixels = save_picture(player.client, pictures / "hold-ring.png", window)
            filled = count_accent(pixels)
            print(f"hold pixels {quiet} then {filled} at {told[-1]}/1000", flush=True)
            if filled < quiet + 8:
                raise Failure(f"the hold ring is not in the frame: {quiet} then {filled}")
            saved = True
        if ran > before:
            break
        time.sleep(0.03)
    player.release(D)
    player.release(CTRL)
    ran = sum(1 for line in lines_of(player) if line.startswith("SelfDestruct for "))
    if not saved:
        told = [line for line in player.game.lines if "Hold ring" in line or "SelfDestruct" in line]
        raise Failure(f"the hold ring was not seen half full: {told[-12:]}")
    if ran != before + 1:
        raise Failure(f"self-destruct ran {ran - before} times")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", required=True, type=Path)
    parser.add_argument("--resolution", required=True)
    parser.add_argument("--pictures", required=True, type=Path)
    args = parser.parse_args()
    window = tuple(int(part) for part in args.resolution.split("x"))
    kingdoms = os.environ["OA_KINGDOMS_GAME_DIR"]
    with tempfile.TemporaryDirectory(prefix="oa-a11y-keys-") as folder:
        scratch = Path(folder)
        keys = scratch / "oakeys.yaml"
        keys.write_text(KEYS, encoding="utf-8")
        mod = scratch / "mod"
        mod.mkdir()
        (mod / "oamod.yaml").write_text(MOD, encoding="utf-8")
        game = automation.Game(
            args.native,
            kingdoms,
            scratch,
            [
                "--game",
                "kingdoms",
                "--user-folder",
                str(scratch / "player"),
                "--resolution",
                args.resolution,
                "--keys",
                str(keys),
                "--mod-dir",
                str(mod),
            ],
            keeps_data=False,
            stored=(
                '"open-annihilation.access.pointer-keys" "1"\n'
                '"open-annihilation.access.hold-to-confirm" "1"\n'
                '"open-annihilation.access.long-press-ms" "1000"\n'
                '"open-annihilation.vertical-sync" "0"\n'
            ),
        )
        client = None
        try:
            client = fark.connect(game)
            player = Player(client, game)
            pictures = args.pictures
            menu_click(player, pictures, window)
            focus_ring(player, pictures, window)
            hold_ring(player, pictures, window)
            for path in sorted(pictures.glob("*.png")):
                print(f"PICTURE {path.resolve()}", flush=True)
            client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
            game.wait_end()
        except Exception:
            game.take_output()
            print("\n".join(game.lines[-40:]), file=sys.stderr)
            raise
        finally:
            if client is not None:
                client.close()
            game.stop()
    print(f"kingdoms a11y keys {args.resolution}: ok")


if __name__ == "__main__":
    main()
