#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The Options pages as the original draws them, from the menus and in a match.

The game runs on the dummy SDL drivers, started with --mcp, in a 640x480
window, from a fresh preferences file. Each Options page merges a sub-panel
into the tabs' panel, and the merge draws the panel as its first draw does:
the sub-panel's buttons and labels lose the colour their file gives them
(15, a row of the light table) and are drawn plain, never lit. The tab whose
page is open shows pressed.

From the main menu, Single player's Options opens SOUND, MUSIC, INTERFACE and
VISUALS in turn, and in a skirmish F2's in-game menu does the same through
its Options button. Each page is shot with the pointer parked away from the
panel, and the pictures are kept with --pictures when it is given. On each
screen:

- the open tab's picture differs from the same tab's on another page, and
  each other tab's is the same on every page;
- in the menus, SOUND's Sound Test is the BUTTONS0 frame the tabs' own
  Restore Defaults shows: the rows above and below their captions match;
- on MUSIC, the condition button TRACKTYPE, whose five stages commongui has
  no art of their own for, shows the four-stage art TRACKMODE shows, never a
  plain bevel: the rows above and below their captions match, left of the
  lamps that show their stages;
- in the match, Restore Defaults and Undo Changes show the same frame on
  every page. INTERFACE's sub-panel gives its records no colour, so its two
  are drawn plain whatever the merge does, and the others match them above
  and below their captions, where the quick key each page gives them is not
  underlined.

Update checks stay off, so the game does not contact a catalogue.
"""
import argparse
import base64
import json
import os
from pathlib import Path
import queue
import shlex
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zlib
import native_offline

RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))
START_TIMEOUT = 120
STEP_TIMEOUT = 45
END_TIMEOUT = 60
WAIT_MS = 20000
MATCH_WAIT_MS = 90000
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
# The tabs, by record name, in the order they are opened. SPEEDS is INTERFACE.
TABS = ("SOUND", "MUSIC", "SPEEDS", "VISUALS")
# Where the pointer rests while a page is shot: the bottom-right corner of the
# battlefield, away from both screens' panels.
PARKED = (630, 470)
# Rows of a 20-high button at its top and at its bottom that its caption,
# centred down it, and the caption's quick-key underline leave clear.
FRAME_ROWS = 3
# Columns at the right of a four-stage button its lamps take, the one lit
# showing its stage.
LAMP_COLUMNS = 40


class Failure(Exception):
    """The native check failed."""


def read_pipe(pipe, into):
    """Reads lines from a pipe into a queue until the pipe closes."""
    for line in pipe:
        into.put(line)
    into.put(None)


class _Stderr:
    """A queue-like sink that keeps stderr lines on a list."""

    def __init__(self, lines):
        self._lines = lines

    def put(self, line):
        """Keeps one line. None is the end of the pipe."""
        if line is not None:
            self._lines.append(line)


def require(condition, message):
    """Raises Failure when a condition does not hold."""
    if not condition:
        raise Failure(message)


class Client:
    """One request, then its answer. A notice in between is skipped."""

    def __init__(self, process, lines, stderr_lines):
        self.process = process
        self.lines = lines
        self.stderr_lines = stderr_lines
        self.next_id = 0

    def tail(self):
        """The end of the game's standard error, for a failure."""
        return "".join(self.stderr_lines)[-2000:]

    def next_message(self, timeout):
        """Returns the next JSON object, skipping blank lines."""
        deadline = time.monotonic() + timeout
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise Failure(f"no MCP message arrived\n{self.tail()}")
            try:
                line = self.lines.get(timeout=remaining)
            except queue.Empty:
                raise Failure(f"no MCP message arrived\n{self.tail()}") from None
            if line is None:
                raise Failure(f"standard output closed before a message\n{self.tail()}")
            text = line.strip()
            if not text:
                continue
            try:
                return json.loads(text)
            except json.JSONDecodeError as error:
                raise Failure(f"standard output was not JSON: {text!r}") from error

    def send(self, message):
        """Writes one JSON-RPC message and a newline."""
        self.process.stdin.write(json.dumps(message) + "\n")
        self.process.stdin.flush()

    def request(self, method, params=None, timeout=STEP_TIMEOUT):
        """Sends one request and returns the result, skipping notices."""
        self.next_id += 1
        ident = self.next_id
        message = {"jsonrpc": "2.0", "id": ident, "method": method}
        if params is not None:
            message["params"] = params
        self.send(message)
        while True:
            answer = self.next_message(timeout)
            if answer.get("method"):
                continue
            require(answer.get("id") == ident, f"{method} answered {answer}")
            if "error" in answer:
                raise Failure(f"{method} failed: {answer['error']}\n{self.tail()}")
            return answer.get("result") or {}

    def call(self, name, arguments=None, timeout=STEP_TIMEOUT):
        """Calls one tool and returns its result. A tool error fails the check."""
        params = {"name": name}
        if arguments is not None:
            params["arguments"] = arguments
        result = self.request("tools/call", params, timeout)
        if result.get("isError"):
            raise Failure(f"{name} failed: {text_of(result)}\n{self.tail()}")
        return result

    def body(self, name, arguments=None, timeout=STEP_TIMEOUT):
        """Calls one tool and parses its text as JSON."""
        raw = text_of(self.call(name, arguments, timeout))
        try:
            return json.loads(raw)
        except json.JSONDecodeError as error:
            raise Failure(f"{name} did not answer JSON: {raw!r}") from error


def text_of(result):
    """Returns the text of a tool result's first content block."""
    content = result.get("content") or [{}]
    return content[0].get("text") or ""


def leaves(tree):
    """The controls of a tree, groups left out, in the order the tree lists them."""
    found = []

    def walk(node):
        if node.get("group"):
            for child in node.get("children") or []:
                walk(child)
        else:
            found.append(node)

    for root in tree.get("roots") or []:
        walk(root)
    return found


def screen_name(body):
    """The screen a ui.screen, ui.tree or ui.wait answer names."""
    if isinstance(body, dict) and isinstance(body.get("screen"), dict):
        return body["screen"].get("screen")
    if isinstance(body, dict):
        return body.get("screen")
    return None


def wait_screen(client, name, control=None, wait_ms=WAIT_MS):
    """Waits until that screen is shown, with that control when one is named."""
    arguments = {"screen": name, "timeout_ms": wait_ms}
    if control is not None:
        arguments["control"] = control
    body = client.body("ui.wait", arguments, START_TIMEOUT)
    require(body.get("ok") is True, f"waiting for {name} {control or ''} answered {body}")
    require(screen_name(body) == name, f"the screen is {screen_name(body)}, not {name}")


def shown_controls(client):
    """The shown controls by name: the first of each name the tree lists."""
    tree = client.body("ui.tree")
    found = {}
    for leaf in leaves(tree):
        name = str(leaf.get("name") or "")
        if name and leaf.get("visible") and name not in found:
            found[name] = leaf
    return found


def click(client, name):
    """Clicks the shown control of that name."""
    controls = shown_controls(client)
    require(name in controls, f"no shown control {name}; controls: {', '.join(list(controls)[:24])}")
    client.call("ui.click", {"name": controls[name]["name"]})


def png_pixels(data):
    """The size and RGB pixels of a PNG: 8-bit RGB, not interlaced, rows unfiltered."""
    if not data.startswith(PNG_SIGNATURE):
        raise Failure("the picture does not start with PNG's signature")
    at, header, image_data = len(PNG_SIGNATURE), None, b""
    while at + 12 <= len(data):
        length = int.from_bytes(data[at:at + 4], "big")
        kind, body = data[at + 4:at + 8], data[at + 8:at + 8 + length]
        crc_at = at + 8 + length
        if zlib.crc32(kind + body) != int.from_bytes(data[crc_at:crc_at + 4], "big"):
            raise Failure(f"the picture's {kind!r} chunk fails its CRC")
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            image_data += body
        at += 12 + length
    if header is None or header[2:4] != (8, 2) or header[6] != 0:
        raise Failure(f"the picture's header is {header}, not 8-bit RGB without interlacing")
    width, height = header[0], header[1]
    rows = zlib.decompress(image_data)
    stride = width * 3 + 1
    if len(rows) != stride * height or any(rows[row * stride] != 0 for row in range(height)):
        raise Failure("the picture's rows are not stored unfiltered")
    pixels = b"".join(rows[row * stride + 1:(row + 1) * stride] for row in range(height))
    return width, height, pixels


class Page:
    """One page shot: its picture and its controls' rectangles."""

    def __init__(self, name, raw, controls):
        self.name = name
        self.raw = raw
        self.width, self.height, self.pixels = png_pixels(raw)
        self.controls = controls

    def rect(self, name):
        """The window rectangle of a shown control: left, top, width, height."""
        leaf = self.controls.get(name)
        require(leaf is not None, f"{self.name} shows no {name}")
        rect = leaf.get("window_rect") or leaf.get("rect")
        require(isinstance(rect, list) and len(rect) == 4, f"{self.name}'s {name} has rect {rect}")
        return [int(value) for value in rect]

    def block(self, rect, rows=None, columns=None):
        """The pixels of a rectangle, row by row: all of them, or of some rows,
        and of its first columns."""
        left, top, wide, high = rect
        picked = range(high) if rows is None else rows
        across = wide if columns is None else columns
        out = bytearray()
        for offset in picked:
            row = top + offset
            require(0 <= row < self.height, f"{self.name}: row {row} is off the picture")
            require(
                0 <= left and left + across <= self.width,
                f"{self.name}: columns {left} to {left + across - 1} are off the picture",
            )
            at = (row * self.width + left) * 3
            out += self.pixels[at:at + across * 3]
        return bytes(out)


def shoot(client, name, pictures):
    """Parks the pointer, shoots the presented picture and reads the controls."""
    client.call("ui.pointer", {"x": PARKED[0], "y": PARKED[1], "space": "game"})
    result = client.call("capture.screenshot", {"source": "presented"})
    content = result.get("content") or []
    require(len(content) >= 2, f"a picture answered {content}")
    image = content[1]
    require(image.get("mimeType") == "image/png", f"the picture type is {image.get('mimeType')}")
    raw = base64.b64decode(image.get("data") or "")
    page = Page(name, raw, shown_controls(client))
    require(
        (page.width, page.height) == (640, 480),
        f"{name} was shot {page.width}x{page.height}, not 640x480",
    )
    if pictures is not None:
        (pictures / f"{name}.png").write_bytes(raw)
    return page


def check_tabs(pages, where):
    """The open tab differs from itself on another page; the others never change."""
    for tab in TABS:
        rect = pages[tab].rect(tab)
        for other in TABS:
            if other == tab:
                continue
            here = pages[tab].block(rect)
            there = pages[other].block(pages[other].rect(tab))
            require(
                here != there,
                f"{where}: {tab} looks the same with its page open as with {other}'s: "
                "the open tab is not drawn pressed",
            )
    for tab in TABS:
        shown = [pages[page].block(pages[page].rect(tab)) for page in TABS if page != tab]
        require(
            all(block == shown[0] for block in shown),
            f"{where}: {tab} changes between the pages it is not open on",
        )


def frame_rows(height):
    """The rows of a button at its top and bottom that its caption leaves clear."""
    return list(range(FRAME_ROWS)) + list(range(height - FRAME_ROWS, height))


def check_condition_art(page, where):
    """MUSIC's TRACKTYPE shows the four-stage art TRACKMODE shows."""
    mode = page.rect("TRACKMODE")
    condition = page.rect("TRACKTYPE")
    require(
        condition[2:] == mode[2:],
        f"{where}: TRACKTYPE is {condition[2]}x{condition[3]}, TRACKMODE {mode[2]}x{mode[3]}",
    )
    rows = frame_rows(mode[3])
    columns = mode[2] - LAMP_COLUMNS
    require(
        page.block(condition, rows, columns) == page.block(mode, rows, columns),
        f"{where}: TRACKTYPE is not drawn with TRACKMODE's four-stage art",
    )


def check_menu_pages(pages):
    """The menus' Options: the tabs, SOUND's Sound Test drawn plain, MUSIC's art."""
    check_tabs(pages, "the menus' Options")
    check_condition_art(pages["MUSIC"], "the menus' MUSIC")
    sound = pages["SOUND"]
    test = sound.rect("TEST")
    restore = sound.rect("RESTORE")
    require(
        test[2:] == restore[2:],
        f"Sound Test is {test[2]}x{test[3]} and Restore Defaults {restore[2]}x{restore[3]}",
    )
    rows = frame_rows(test[3])
    require(
        sound.block(test, rows) == sound.block(restore, rows),
        "the menus' Sound Test is not the frame Restore Defaults shows: it is drawn lit",
    )


def check_match_pages(pages):
    """The match's Options: the tabs, MUSIC's art and the pages' buttons drawn plain."""
    check_tabs(pages, "the in-game Options")
    check_condition_art(pages["MUSIC"], "the in-game MUSIC")
    plain = pages["SPEEDS"]
    for button in ("RESTORE", "UNDO"):
        rows = frame_rows(plain.rect(button)[3])
        reference = plain.block(plain.rect(button), rows)
        for tab in TABS:
            page = pages[tab]
            require(
                page.rect(button) == plain.rect(button),
                f"{tab}'s {button} is at {page.rect(button)}, INTERFACE's at {plain.rect(button)}",
            )
            require(
                page.block(page.rect(button), rows) == reference,
                f"{tab}'s {button} differs from INTERFACE's: it is drawn lit",
            )


def open_pages(client, prefix, pictures, wait):
    """Opens each tab's page in turn and shoots it."""
    pages = {}
    for tab in TABS:
        click(client, tab)
        wait(tab)
        pages[tab] = shoot(client, f"{prefix}-{tab.lower()}", pictures)
    return pages


def drive(client, pictures):
    """The menus' Options pages, then a skirmish's."""
    wait_screen(client, "main_menu")
    click(client, "SINGLE")
    wait_screen(client, "single_player")
    click(client, "Options")
    wait_screen(client, "options")
    # Each of the menus' pages is a screen of its own, named after its tab.
    menu_pages = open_pages(
        client, "menu-options", pictures, lambda tab: wait_screen(client, tab.lower())
    )
    check_menu_pages(menu_pages)
    click(client, "CANCEL")
    wait_screen(client, "single_player")
    click(client, "Skirmish")
    wait_screen(client, "skirmish")
    click(client, "Start")
    wait_screen(client, "match", wait_ms=MATCH_WAIT_MS)
    client.call("ui.key", {"action": "game.menu", "phase": "tap"})
    wait_screen(client, "match", "OK")
    # O is the in-game menu's Options button.
    client.call("ui.key", {"chord": "O", "phase": "tap"})
    wait_screen(client, "match", "PREV")
    match_pages = open_pages(
        client, "match-options", pictures, lambda tab: wait_screen(client, "match", "RESTORE")
    )
    check_match_pages(match_pages)
    client.call("game.quit")


def launch(native, game_dir, workdir, walk, choices="", sound=False, mix=None, arguments=()):
    """Starts the game from a fresh preferences file and gives its client to walk.

    choices is added to the preferences and arguments to the command line. With
    sound the game is not muted, and plays on the dummy audio driver: the CD
    music runs only then. With sound and mix, the disk driver writes what is
    heard to that file instead, 16-bit stereo at 44,100 Hz, as it is played.
    """
    preferences = workdir / "options.PREFERENCES"
    preferences.write_text(native_offline.preferences_text() + choices, encoding="utf-8")
    log_dir = workdir / "logs"
    user_folder = workdir / "user"
    log_dir.mkdir()
    user_folder.mkdir(exist_ok=True)
    environment = dict(
        os.environ,
        SDL_VIDEO_DRIVER="dummy",
        SDL_AUDIO_DRIVER="dummy" if mix is None else "disk",
        SDL_RENDER_DRIVER="software",
    )
    if mix is not None:
        environment["SDL_AUDIO_DISK_OUTPUT_FILE"] = str(mix)
    process = subprocess.Popen(
        [
            *RUNNER,
            str(native),
            "--game-dir",
            str(game_dir),
            "--skip-intro",
            *([] if sound else ["--mute"]),
            "--mcp",
            "--resolution",
            "640x480",
            "--preferences-file",
            str(preferences),
            "--log-dir",
            str(log_dir),
            "--user-folder",
            str(user_folder),
            *arguments,
        ],
        cwd=workdir,
        env=environment,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        errors="replace",
    )
    stdout_lines = queue.Queue()
    stderr_lines = []
    threading.Thread(target=read_pipe, args=(process.stdout, stdout_lines), daemon=True).start()
    threading.Thread(
        target=read_pipe, args=(process.stderr, _Stderr(stderr_lines)), daemon=True
    ).start()
    try:
        client = Client(process, stdout_lines, stderr_lines)
        client.request(
            "initialize",
            {
                "protocolVersion": "2025-06-18",
                "capabilities": {},
                "clientInfo": {"name": "native-options-pages", "version": "0"},
            },
            START_TIMEOUT,
        )
        client.send({"jsonrpc": "2.0", "method": "notifications/initialized"})
        walk(client)
        code = process.wait(timeout=END_TIMEOUT)
        require(code == 0, f"the game exited {code}\n{client.tail()}")
    finally:
        if process.poll() is None:
            process.kill()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                pass
        if process.stdin is not None:
            process.stdin.close()


def main():
    """Walks the pages from a folder of their own."""
    parser = argparse.ArgumentParser()
    parser.add_argument("--native", required=True)
    parser.add_argument("--game-dir", required=True)
    parser.add_argument("--scratch-root", required=True)
    parser.add_argument("--pictures", help="a folder to keep the pages' pictures in")
    args = parser.parse_args()
    root = Path(args.scratch_root)
    root.mkdir(parents=True, exist_ok=True)
    pictures = None
    if args.pictures:
        pictures = Path(args.pictures)
        if pictures.exists():
            shutil.rmtree(pictures)
        pictures.mkdir(parents=True)
    with tempfile.TemporaryDirectory(prefix="options-pages-", dir=root) as work:
        launch(
            Path(args.native),
            Path(args.game_dir),
            Path(work),
            lambda client: drive(client, pictures),
        )
    print("native-options-pages: ok")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (Failure, subprocess.TimeoutExpired, OSError, zlib.error) as error:
        print(f"native-options-pages: {error}", file=sys.stderr)
        sys.exit(1)
