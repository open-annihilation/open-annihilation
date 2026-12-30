#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A Kingdoms recording's card, markers and Director.

Who won is the match's result, written on the timeline. This check reads
that. It does not decide the winner a second time.

The end-screen capture is a .tkd. One monarch falls, the battle goes on,
and the other monarch falls as it ends. Comma and period land on the
earlier fall, which has another marker after it. The second-out relay is
a .cgr1, and the pass imports a .tkd of the same battle beside it. Both
timelines name the same length and the same winner.

The bar shows the marks. Camera offers Director, and Director moves the
view to a fight. The end card names the winner and the length. The end
state's unit digest matches the pass with Director on and with it left off.
"""

import base64
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import time
import zlib

ROOT = Path(__file__).resolve().parents[4]
sys.path.insert(0, str(ROOT / "tools"))
import check_native_automation as automation  # noqa: E402
import check_native_automation_hit_areas as hits  # noqa: E402
from check_native_automation_frame import frame as take_frame  # noqa: E402
import native_offline  # noqa: E402

Failure = automation.AutomationFailure
PREFIX = "oa.replay-viewer."
# Scancodes. Comma and period are the marker keys; K pauses; B pins the bar.
# The arrows scroll the battlefield.
COMMA, PERIOD, PAUSE, PIN = 54, 55, 14, 5
CTRL, END = 224, 77
RIGHT, LEFT, DOWN, UP = 79, 80, 81, 82
MOVE = 16


def clock(tick):
    """The bar's clock for a tick: minutes, a colon, and two second digits."""
    seconds = tick // 30
    return f"{seconds // 60}:{seconds % 60:02d}"


def fail(text):
    sys.exit(text)


def run(command, extra, folder, timeout):
    """One headless launch, with its own home and preferences."""
    folder.mkdir(parents=True, exist_ok=True)
    preferences = native_offline.ensure(folder / "preferences.conf")
    env = native_offline.quiet_environment(HOME=str(folder))
    args = [
        *command, "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"],
        "--user-folder", str(folder / "user"), "--preferences-file", str(preferences), *extra]
    return subprocess.run(
        args, env=env, capture_output=True, text=True, timeout=timeout, check=False)


def require_run(result, label):
    if result.returncode:
        fail(
            f"{label} exited {result.returncode}\n"
            f"{result.stdout[-2500:]}\n{result.stderr[-2500:]}")
    return result


def png_bytes(width, height, rgb):
    """An RGB picture as a PNG, each row stored with the none filter."""
    def chunk(tag, data):
        body = tag + data
        return (
            struct.pack(">I", len(data)) + body
            + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF))

    raw = b"".join(b"\x00" + rgb[row * width * 3:(row + 1) * width * 3] for row in range(height))
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
        + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def downscale(rgb, width, height, across=160):
    """A nearest-neighbour shrink, so a log can carry the picture."""
    step = max(1, (width + across - 1) // across)
    out_w, out_h = width // step, height // step
    rows = []
    for y in range(out_h):
        start = (y * step) * width
        row = b"".join(rgb[(start + x * step) * 3:(start + x * step) * 3 + 3] for x in range(out_w))
        rows.append(row)
    return out_w, out_h, b"".join(rows)


def save_picture(home, name, message, rgb):
    """Writes the frame and prints a small copy. A blank frame fails."""
    image = message["image"]
    width, height = image["width"], image["height"]
    path = home / "pictures" / f"{name}.png"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png_bytes(width, height, rgb))
    small_w, small_h, small = downscale(rgb, width, height)
    colours = {small[at:at + 3] for at in range(0, len(small), 3)}
    if len(colours) < 8:
        fail(f"{name} is blank ({width}x{height}, {len(colours)} colours)")
    encoded = base64.b64encode(png_bytes(small_w, small_h, small)).decode("ascii")
    print(f"index picture {name}: {width}x{height} {path}")
    print(f"index picture-b64 {name}: {encoded}")
    return path


def listed(client):
    return {control["name"]: control for control in client.request("controls").get("controls", [])}


def ask(client, op, **fields):
    answer = client.request(op, **fields)
    if not answer.get("ok"):
        raise Failure(f"{op} was refused: {answer}")
    return answer


def press(client, *scancodes):
    ask(client, "input", events=(
        [{"kind": "key_down", "scancode": code} for code in scancodes]
        + [{"kind": "key_up", "scancode": code} for code in reversed(scancodes)]))


def connect(game):
    endpoint = game.endpoint()
    client = automation.Client(endpoint["address"])
    hello = client.request("hello", versions=[1], client="index", token=endpoint["token"])
    if hello.get("version") != 1:
        raise Failure(f"hello was answered {hello}")
    return client


def wait_screen(client, name, seconds):
    deadline = time.monotonic() + seconds
    shown = ask(client, "screen")
    while shown.get("screen") != name:
        if time.monotonic() > deadline:
            raise Failure(f"the screen stayed {shown.get('screen')}")
        time.sleep(0.05)
        shown = ask(client, "screen")
    return shown


def wait_until(client, what, met, seconds):
    deadline = time.monotonic() + seconds
    shown = ask(client, "screen")
    while not met(shown):
        if time.monotonic() > deadline:
            raise Failure(f"no {what} within {seconds:.0f} s: tick {shown.get('tick')}")
        time.sleep(0.05)
        shown = ask(client, "screen")
    return shown


def marker_clock(client, previous=None):
    """The timeline's left clock, after a key has been taken."""
    deadline = time.monotonic() + 5
    while True:
        text = listed(client).get(PREFIX + "timeline", {}).get("text", "")
        if " / " in text:
            left = text.split(" / ", 1)[0]
            if previous is None or left != previous:
                return left
        if time.monotonic() > deadline:
            if " / " not in text:
                raise Failure(f"the timeline reads {text!r}")
            return text.split(" / ", 1)[0]
        time.sleep(0.05)


def walk_markers(client, fight_clock, length_clock):
    """Period reaches the fight, leaves it, and comma comes back."""
    press(client, PIN)
    press(client, PAUSE)
    left = marker_clock(client)
    for _ in range(30):
        if left == fight_clock and left != length_clock:
            break
        if left == length_clock:
            fail("period reached the end before a marker in the middle")
        press(client, PERIOD)
        left = marker_clock(client, left)
    else:
        fail(f"period never reached {fight_clock}; the timeline is at {left}")
    for _ in range(10):
        press(client, PERIOD)
        left = marker_clock(client, left)
        if left != fight_clock:
            break
    else:
        fail("period did not leave the marker")
    for _ in range(10):
        press(client, COMMA)
        left = marker_clock(client, left)
        if left == fight_clock:
            return
    fail(f"comma did not return to {fight_clock}; the timeline is at {left}")


def camera_point(shown):
    camera = shown.get("camera")
    if not isinstance(camera, dict) or "x" not in camera or "y" not in camera:
        raise Failure(f"the battle has no camera: {shown}")
    return int(camera["x"]), int(camera["y"])


def apart(left, right):
    return max(abs(left[0] - right[0]), abs(left[1] - right[1]))


def step_away(client, origin):
    """Holds an arrow until the view has left the fight it was already on."""
    for code in (RIGHT, LEFT, DOWN, UP):
        ask(client, "input", events=[{"kind": "key_down", "scancode": code}])
        deadline = time.monotonic() + 3
        moved = origin
        try:
            while apart(moved, origin) < 64:
                if time.monotonic() > deadline:
                    break
                time.sleep(0.05)
                moved = camera_point(ask(client, "screen"))
        finally:
            ask(client, "input", events=[{"kind": "key_up", "scancode": code}])
        if apart(moved, origin) >= 64:
            return moved
    raise Failure(f"the arrows did not move the view from {origin}")


def digest_of(text):
    found = re.search(r"^Unit digest ([0-9a-f]+) of (\d+) units", text, re.M)
    if not found:
        return None
    return found.group(1), int(found.group(2))


def index_recording(command, recording, timeline_path, folder):
    """Plays the recording to its timeline and returns the timeline and the end digest."""
    result = require_run(
        run(
            command,
            ["--replay-index", str(recording), "--output", str(timeline_path)],
            folder, 240),
        f"index {recording.name}")
    if not timeline_path.is_file() or timeline_path.stat().st_size == 0:
        fail(f"the index pass wrote no timeline for {recording.name}\n{result.stdout[-2000:]}")
    timeline = json.loads(timeline_path.read_text(encoding="utf-8"))
    ended = re.search(r"Recording ended at tick (\d+),", result.stdout)
    digest = digest_of(result.stdout)
    if not ended or digest is None:
        fail(f"the index pass did not finish {recording.name}\n{result.stdout[-2000:]}")
    length = int(timeline["length"]["ticks"])
    if length != int(ended.group(1)):
        fail(f"{recording.name} length is {length}, the recording ended at {ended.group(1)}")
    winners = timeline.get("result", {}).get("winners") or []
    if not winners:
        fail(f"{recording.name} names no winner: {timeline.get('result')}")
    return timeline, digest


def card_for(timeline):
    """The end card: the winner's name, 'won', and the length's clock."""
    by_number = {player["number"]: player["name"] for player in timeline["players"]}
    names = []
    for number in timeline["result"]["winners"]:
        if number not in by_number:
            fail(f"winner {number} is not a player: {timeline['players']}")
        names.append(by_number[number])
    length = int(timeline["length"]["ticks"])
    return ", ".join(names) + " won\n" + clock(length)


def middle_marker(timeline):
    """A marker with another marker after it, on a different clock from the end.

    A monarch's death on the end tick is the end of a battle that ends that
    way. Comma and period need a marker before that.
    """
    length = int(timeline["length"]["ticks"])
    # A death on the end tick is the end. One before it, with that death
    # still ahead, is the marker comma and period can stand on.
    body = [marker for marker in timeline["markers"] if marker["kind"] not in ("start", "end")]
    for marker in body:
        if marker["tick"] >= length or clock(marker["tick"]) == clock(length):
            continue
        if any(other["tick"] > marker["tick"] for other in body):
            return marker["tick"]
    fail(
        f"no marker sits between the start and a later marker: "
        f"{[(marker['kind'], marker['tick']) for marker in timeline['markers']]}")


def same_battle(left, right, label):
    """The two timelines are one battle: length, winner, and markers."""
    def signature(timeline):
        return (
            int(timeline["length"]["ticks"]),
            list(timeline["result"]["winners"]),
            timeline["result"].get("by"),
            [(marker["kind"], marker["tick"]) for marker in timeline["markers"]],
        )

    if signature(left) != signature(right):
        fail(f"{label} timelines differ: {signature(left)} and {signature(right)}")


def watch(command, home, recording, resolution, fight_clock, length_clock, card, direct, pictures,
          catch_up):
    """Plays the recording. Returns the end digest. pictures saves the four views."""
    native = Path(command[0])
    game_dir = os.environ["OA_KINGDOMS_GAME_DIR"]
    # The suffix is part of the name: watch.cgr1 and the .tkd beside it share a stem.
    work = home / f"view-{recording.name}-{resolution}-{'on' if direct else 'off'}"
    work.mkdir(parents=True, exist_ok=True)
    game = automation.Game(
        native, game_dir, work,
        ["--game", "kingdoms", "--user-folder", str(work / "player"),
         "--play-demo", str(recording), "--resolution", resolution],
        keeps_data=False)
    client = None
    try:
        client = connect(game)
        wait_screen(client, "battle", 180)
        if fight_clock is not None:
            walk_markers(client, fight_clock, length_clock)
            last = None

            def settled(shown):
                nonlocal last
                tick = shown.get("tick")
                ready = clock(tick) == fight_clock and tick == last
                last = tick
                return ready

            wait_until(client, f"the marker at {fight_clock}", settled, catch_up)
            if pictures:
                message, pixels = take_frame(client)
                save_picture(home, f"{resolution}-timeline", message, pixels)
        else:
            press(client, PIN)
        if direct:
            # The picture may already sit on the fight, as when a monarch
            # dies where the view was. A paused battle does not scroll, so
            # let it run, leave that place, and pause again. Director then
            # brings the view back.
            press(client, PAUSE)
            free = step_away(client, camera_point(ask(client, "screen")))
            press(client, PAUSE)
            hits.click_named(client, PREFIX + "camera")
            item = listed(client).get(PREFIX + "camera-item.1", {})
            if "Director" not in item.get("text", ""):
                raise Failure(f"Camera's second row is {item.get('text')!r}, not Director")
            if pictures:
                message, pixels = take_frame(client)
                save_picture(home, f"{resolution}-camera", message, pixels)
            hits.click_named(client, PREFIX + "camera-item.1")
            deadline = time.monotonic() + 30
            moved = free
            while apart(moved, free) < MOVE:
                if time.monotonic() > deadline:
                    raise Failure(f"Director left the view at {free}, now {moved}")
                time.sleep(0.05)
                moved = camera_point(ask(client, "screen"))
            if pictures:
                message, pixels = take_frame(client)
                save_picture(home, f"{resolution}-director", message, pixels)
            print(f"director {recording.name} {resolution}: view {free} -> {moved}")
        press(client, CTRL, END)
        wait_until(
            client, "the end card",
            lambda shown: PREFIX + "watch-again" in listed(client), catch_up)
        end_text = listed(client).get(PREFIX + "end-card", {}).get("text", "")
        if end_text != card:
            raise Failure(f"the end card is {end_text!r}, not {card!r}")
        if pictures:
            message, pixels = take_frame(client)
            save_picture(home, f"{resolution}-end", message, pixels)
        digest = ask(client, "match", state_hash=True).get("unit_digest", "")
        found = re.search(r"Unit digest ([0-9a-f]+) of (\d+) units", digest)
        if not found:
            raise Failure(f"the end has no unit digest: {digest!r}")
        client.send_raw(automation.encode({"id": client.next_id + 1, "op": "quit"}))
        game.wait_end()
        return found.group(1), int(found.group(2))
    except Exception:
        game.take_output()
        print("\n".join(game.lines[-40:]), file=sys.stderr)
        raise
    finally:
        if client is not None:
            client.close()
        game.stop()


def require_digest(label, watched, expected):
    if watched != expected:
        fail(
            f"{label} digest {watched[0]} of {watched[1]} units, "
            f"the pass had {expected[0]} of {expected[1]}")


def flag(argv, name):
    if name not in argv:
        return None
    at = argv.index(name)
    if at + 1 >= len(argv):
        fail(f"{name} needs a value")
    return argv[at + 1]


def main(argv):
    if "--" not in argv or "--home" not in argv:
        fail("pass --home and the game after --")
    home = Path(flag(argv, "--home"))
    converter = flag(argv, "--converter")
    old_game = flag(argv, "--old")
    command = argv[argv.index("--") + 1:]
    if not command:
        fail("the game command is missing")
    if converter is None:
        fail("pass --converter, the program that turns a capture into a recording")
    shutil.rmtree(home, ignore_errors=True)
    home.mkdir(parents=True)
    corpus = Path(os.environ["OA_KINGDOMS_CORPUS_DIR"])

    relay = home / "relay" / "watch.cgr1"
    relay.parent.mkdir(parents=True)
    shutil.copyfile(
        corpus / "relay" / "513a65dedcef72" / "513a65dedcef72-second-out.rec.zst", relay)
    relay_timeline, relay_digest = index_recording(
        command, relay, home / "relay" / "watch.timeline.json", home / "index-relay")
    imported = relay.with_suffix(".tkd")
    if not imported.is_file():
        fail("the pass did not write a .tkd beside the relay")
    played = home / "played" / "watch.tkd"
    played.parent.mkdir(parents=True)
    shutil.copyfile(imported, played)
    played_timeline, played_digest = index_recording(
        command, played, home / "played" / "watch.timeline.json", home / "index-played")
    same_battle(relay_timeline, played_timeline, "the relay and its .tkd")
    if relay_digest != played_digest:
        fail(f"the relay digest {relay_digest} and the .tkd digest {played_digest} differ")
    relay_card = card_for(relay_timeline)
    shown = relay_card.replace(chr(10), " / ")
    print(f"relay: {shown} digest {relay_digest[0]} of {relay_digest[1]}")

    capture = corpus / "captures" / "end-screen" / "host.pcap"
    ended = home / "end" / "end.tkd"
    ended.parent.mkdir(parents=True)
    converted = subprocess.run(
        [converter, str(capture), str(ended)],
        capture_output=True, text=True, timeout=120, check=False)
    if converted.returncode or not ended.is_file():
        fail(
            f"the capture was not made a recording, exit {converted.returncode}\n"
            f"{converted.stdout[-1000:]}\n{converted.stderr[-1000:]}")
    end_timeline, end_digest = index_recording(
        command, ended, home / "end" / "end.timeline.json", home / "index-end")
    end_card = card_for(end_timeline)
    fight = middle_marker(end_timeline)
    fight_clock, length_clock = clock(fight), clock(int(end_timeline["length"]["ticks"]))
    print(f"end-screen: {end_card.replace(chr(10), ' / ')} marker {fight} ({fight_clock})")

    if old_game is not None:
        refused = run(
            [old_game, "--game", "kingdoms"],
            ["--replay-index", str(relay), "--output", str(home / "old.timeline.json")],
            home / "old", 60)
        text = refused.stdout + refused.stderr
        if refused.returncode != 2 or "--replay-index" not in text:
            fail(
                f"the old viewer exited {refused.returncode}, "
                f"not a refusal of --replay-index\n{text[-1500:]}")
        print("old viewer: refused --replay-index, exit 2")

    for resolution in ("640x480", "1920x1080"):
        on = watch(
            command, home, ended, resolution, fight_clock, length_clock, end_card,
            direct=True, pictures=True, catch_up=180)
        require_digest(f"end-screen {resolution} director on", on, end_digest)
        off = watch(
            command, home, ended, resolution, None, length_clock, end_card,
            direct=False, pictures=False, catch_up=180)
        require_digest(f"end-screen {resolution} director off", off, end_digest)
        print(f"end-screen {resolution}: digest {on[0]} of {on[1]} units, director on and off")

    relay_length = clock(int(relay_timeline["length"]["ticks"]))
    deaths = [
        marker["tick"] for marker in relay_timeline["markers"] if marker["kind"] == "commander_death"]
    if not deaths:
        fail(f"the relay has no monarch marker: {relay_timeline['markers']}")
    relay_fight = clock(deaths[0])
    on = watch(
        command, home, relay, "640x480", relay_fight, relay_length, relay_card,
        direct=True, pictures=False, catch_up=400)
    require_digest("relay director on", on, relay_digest)
    off = watch(
        command, home, relay, "640x480", None, relay_length, relay_card,
        direct=False, pictures=False, catch_up=400)
    require_digest("relay director off", off, relay_digest)
    played_off = watch(
        command, home, played, "640x480", None, relay_length, relay_card,
        direct=False, pictures=False, catch_up=400)
    require_digest("imported .tkd director off", played_off, played_digest)
    print("kingdoms replay index: card, markers and director ok")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
