#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Run installed Kingdoms menu and battle steps in an isolated offline profile."""

import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
import native_offline


def click(x, y):
    """Move before pressing and releasing at the same point."""
    return [{"kind": "pointer_move", "x": x, "y": y}, {"kind": "button_down"}, {"kind": "button_up"}]


def scrolled(x, y, notches):
    """Turn the wheel with the pointer at a point."""
    return [{"kind": "pointer_move", "x": x, "y": y}, {"kind": "wheel", "dx": 0, "dy": notches}]


def secondary(x, y):
    """Click with the secondary pointer button."""
    move, press, release = click(x, y)
    return [move, dict(press, button="right"), dict(release, button="right")]


def key(code, scan):
    """Press and release a keyboard key."""
    return [{"kind": kind, "keycode": code, "scancode": scan} for kind in ("key_down", "key_up")]


def typed(text):
    """Characters typed into the open line."""
    return [{"kind": "text", "text": text}]


def pad(button):
    """One press and release of a gamepad button."""
    return [{"kind": "pad_down", "button": button}, {"kind": "pad_up", "button": button}]


def fixed_start():
    """The presses that choose fixed starts for an Abnar battle, one entry a frame, before Play."""
    return [None, click(121, 298), click(564, 137), click(563, 432), None]


def environment_from(options, **variables):
    """This process's environment with more variables, and what `--set NAME=VALUE` and `--unset NAME` ask for."""
    environment = dict(os.environ, **variables)
    environment.pop("XDG_CONFIG_HOME", None)
    environment.pop("XDG_DATA_HOME", None)
    for index, word in enumerate(options):
        if word == "--set" and index + 1 < len(options):
            name, _, value = options[index + 1].partition("=")
            environment[name] = value
        if word == "--unset" and index + 1 < len(options):
            environment.pop(options[index + 1], None)
    return environment


def require_text(text, needles, label):
    """Leaves the check when a game's output lacks one of the needles."""
    missing = [needle for needle in needles if needle not in text]
    if missing:
        sys.exit(label + " missing " + ", ".join(missing) + "\n" + text)


def without_seed(command):
    """The command without its --seed, which a run with a window does not take."""
    at = command.index("--seed")
    return command[:at] + command[at + 2:]


def leave_battle(across=0, down=0):
    """Leave a battle as a player does: the menu's Exit, then Main Menu.

    The menu is centred in the play area. `across` and `down` move its
    buttons from where they are at 640x480.
    """
    return [key(1073741882, 58), click(256 + across, 204 + down), click(256 + across, 200 + down)]


# What --check-renderer-ladder reports where every renderer's picture is right:
# Software and Hardware 2D are the same, and Full 3D differs by its blends.
CARD_LADDER = "Renderer ladder: full-3d, 0 pixels outside the blend rule."
LADDER = ("Renderer ladder: software, 0 differing pixels.",
          "Renderer ladder: hardware-2d, 0 differing pixels.", CARD_LADDER)

# Software smooths a finished structure while this option is on, as it is by
# default, and the card does not. A scene that shows one keeps Software's
# picture with the option on, and compares the card with it off.
UNSMOOTHED = {r"VisualOptions\AntiAlias": 0}

# The most a channel can differ where the card blended what Software blended,
# and the share of pixels a model's edges may differ on besides.
BLEND_LEVELS = 38
MESH_SHARE = 0.005


def beside_software(name, picture, software):
    """Hold a window's picture from the card to the one Software drew."""
    columns, rows = map(int, picture.split(maxsplit=3)[1:3])
    if len(picture) != len(software) or picture.split(maxsplit=3)[:3] != software.split(maxsplit=3)[:3]:
        sys.exit(f"{name} has another size than Software's picture")
    apart = {at // 3 for at, (card, plain) in enumerate(zip(picture[-columns * rows * 3:],
                                                            software[-columns * rows * 3:]))
             if abs(card - plain) > BLEND_LEVELS}
    if len(apart) > columns * rows * MESH_SHARE:
        sys.exit(f"{name} differs from Software's picture on {len(apart)} pixels")
    print(f"{name}: {len(apart)} pixels beyond a blend's difference from Software")


# The display expands RGB565 samples with a zero low green bit.
DARIEN_FRAME = "316d9dfe8ae491ce6782b505640f03b2259dae35aead24e858a6780b09f332a0"


def darien_steps():
    """Choose Walk and start the first chapter of the Book of Darien."""
    shift_down, shift_up = key(1073742049, 225)
    player = click(199, 138) + [shift_down] + key(119, 26) + [shift_up]
    player += key(97, 4) + key(108, 15) + key(107, 14)
    door = click(320, 300)
    ok = click(501, 374)
    start = click(562, 431) + key(27, 41)  # Skip the chapter's films.
    return [door, player, ok, start]


def ppm_pixel(data, x, y):
    """Returns one RGB triple from a binary PPM written by the battle snapshot."""
    parts = data.split(b"\n", 3)
    if len(parts) < 4 or parts[0] != b"P6":
        raise SystemExit("snapshot is not a binary PPM")
    width, height = (int(word) for word in parts[1].split())
    if not (0 <= x < width and 0 <= y < height):
        raise SystemExit(f"pixel {x},{y} is outside {width}x{height}")
    index = (y * width + x) * 3
    body = parts[3]
    return tuple(body[index:index + 3])


# The memory of the smallest machine a battle runs on, in KiB.
SMALLEST_MACHINE = 256 * 1024


def private_memory(pid):
    """The memory a running process holds for itself alone, in KiB; zero where Linux does not tell."""
    try:
        status = Path(f"/proc/{pid}/status").read_text(encoding="utf-8")
    except OSError:
        return 0
    return sum(int(size) for size in re.findall(r"^(?:RssAnon|VmSwap):\s+(\d+) kB$", status, re.MULTILINE))


def watched_memory(child):
    """Wait for a game to end. Returns the most resident and the most private memory it held, in KiB."""
    resident, private, ended = 0, 0, 0
    if os.name == "nt":
        ended = None
        while ended is None:
            ended = child.poll()
            # Wine forgets the peak of a program that has ended.
            held = windows_memory(child)
            resident, private = max(resident, held[0]), max(private, held[1])
            time.sleep(0.01)
        return resident, private
    while not ended:
        private = max(private, private_memory(child.pid))
        time.sleep(0.01)
        ended, status, usage = os.wait4(child.pid, os.WNOHANG)
    child.returncode = os.waitstatus_to_exitcode(status)
    return usage.ru_maxrss, private


def windows_memory(child):
    """The most resident memory a program has held and its private memory, in KiB, as Windows counts them."""
    import ctypes
    from ctypes import wintypes

    sizes = ("PeakWorkingSetSize", "WorkingSetSize", "QuotaPeakPagedPoolUsage", "QuotaPagedPoolUsage",
             "QuotaPeakNonPagedPoolUsage", "QuotaNonPagedPoolUsage", "PagefileUsage", "PeakPagefileUsage",
             "PrivateUsage")

    class Counters(ctypes.Structure):
        _fields_ = [("cb", wintypes.DWORD), ("PageFaultCount", wintypes.DWORD),
                    *((name, ctypes.c_size_t) for name in sizes)]

    counters = Counters(cb=ctypes.sizeof(Counters))
    ask = ctypes.WinDLL("psapi").GetProcessMemoryInfo
    ask.argtypes = [wintypes.HANDLE, ctypes.POINTER(Counters), wintypes.DWORD]
    if not ask(int(child._handle), ctypes.byref(counters), counters.cb):
        return 0, 0
    return counters.PeakWorkingSetSize // 1024, counters.PrivateUsage // 1024


def measured_run(command, name, home, script, frames, *facts):
    """Play a script to its end with `home` as the player's folder.

    Returns the report, the most resident memory the game held and the most
    private memory it was seen to hold, in KiB. The first counts the mapped
    pages of the program and its libraries too, and how many of those are
    resident depends on what else the machine runs. The second does not, and is
    zero where the system does not tell.
    """
    inputs = home / "events.json"
    inputs.write_text(json.dumps(script), encoding="utf-8")
    profile = native_offline.ensure(home / "preferences.conf")
    output, errors = home / "report.txt", home / "errors.txt"
    with output.open("wb") as report_file, errors.open("wb") as error_file:
        child = subprocess.Popen(
            [*command, "--preferences-file", profile, "--frames", str(frames), "--input-events", inputs],
            env=dict(os.environ, HOME=os.fspath(home), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"),
            stdout=report_file, stderr=error_file)
        resident, private = watched_memory(child)
    report = output.read_bytes().decode("cp1252", errors="replace").replace("\r\n", "\n")
    if child.returncode:
        sys.exit(f"{name} exited {child.returncode}\n{report}\n{errors.read_bytes()!r}")
    for fact in facts:
        if fact not in report:
            sys.exit(f"{name} missing {fact!r}\n{report}")
    return report, resident, private


def dimmed(picture):
    """A snapshot's bytes at half their light, as a box in front leaves what is behind it."""
    head = picture[:len(picture) - len(picture.split(b"\n", 3)[-1])]
    halves = [value >> 4 for value in range(256)]
    return head + picture[len(head):].translate(bytes(half << 3 | half >> 2 for half in halves))


def check(command, name, steps, digest, *facts, moves=(), display=None, turned=False, snapshot=False,
          region=None, preferences=None, preferences_file=None, size=(640, 480), menu=None,
          timeout=60, pixel=None, without=(), extra=(), label_box=None, profile_home=None,
          pictures=None, ordered=(), links=(), notes=None, video_driver="dummy",
          cover=None):
    """Pin the entire native PPM and verify the matching report from this run.

    profile_home reuses one directory. The caller removes it.
    A list passed as `pictures` receives the snapshot's bytes.
    Each fact in `ordered` must follow the one before it in the report.
    `links` are the web addresses the run must ask to open, in order.
    A list passed as `notes` receives the lines the run wrote besides its
    report, which are otherwise refused.
    `video_driver` is SDL's: only one that can reach a graphics card draws a
    turned view on it.
    """
    folder = tempfile.mkdtemp() if profile_home is None else os.fspath(profile_home)
    try:
        home = Path(folder)
        picture = home / "frame.ppm"
        inputs = home / "events.json"
        events = [{"frame": i, "events": step} for i, step in enumerate(steps, 1) if step]
        script = {"steps": events}
        if menu:
            script["menu"] = menu
        if display:
            script.update(display)
        if moves:
            script["moves"] = [dict(tick=t, slot=slot, x=x, z=z) for t, slot, x, z in moves]
        inputs.write_text(json.dumps(script), encoding="utf-8")
        capture = ["--snapshot", picture] if (
            digest is not None or turned or snapshot or region or pixel is not None or
            label_box is not None) else []
        profile = native_offline.ensure(preferences_file or home / "preferences.conf")
        if preferences:
            with profile.open("a", encoding="utf-8") as file:
                for option, value in preferences.items():
                    print(json.dumps(option), json.dumps(str(value)), file=file)
        result = subprocess.run(
            [*command, *extra, "--preferences-file", profile,
             "--frames", str(len(steps)), "--input-events", inputs, *capture],
            env=dict(os.environ, HOME=folder, SDL_VIDEO_DRIVER=video_driver,
                     SDL_AUDIO_DRIVER="dummy"),
            capture_output=True, timeout=timeout, check=False,
        )
        report = result.stdout.decode("cp1252", errors="replace")
        errors = re.sub(rb"^open-annihilation: device budget: [^\n]*\n", b"", result.stderr,
                        count=1, flags=re.M)
        # The Library reads the listed recordings behind the menu.
        errors = re.sub(rb"^open-annihilation: library: index pass (?:started|stopped|read) [^\n]*\n", b"",
                        errors, flags=re.M)
        for address in links:
            line = f"open-annihilation: link: would open {address}\n".encode()
            if not errors.startswith(line):
                sys.exit(f"{name} did not ask to open {address}\n{report}\n{result.stderr!r}")
            errors = errors[len(line):]
        if notes is not None:
            notes.extend(errors.decode("utf-8", errors="replace").splitlines())
            errors = b""
        if result.returncode or errors:
            sys.exit(f"{name} exited {result.returncode}\n{report}\n{result.stderr!r}")
        for fact in facts:
            if fact not in report:
                sys.exit(f"{name} missing {fact!r}\n{report}")
        place = 0
        for fact in ordered:
            found = report.find(fact, place)
            if found < 0:
                sys.exit(f"{name} missing {fact!r} after offset {place}\n{report}")
            place = found + len(fact)
        for fact in without:
            if fact in report:
                sys.exit(f"{name} unexpectedly has {fact!r}\n{report}")
        if pixel is not None:
            x, y, expected = pixel
            actual = ppm_pixel(picture.read_bytes(), x, y)
            if actual != tuple(expected):
                sys.exit(f"{name} pixel {x},{y} is {actual}, expected {tuple(expected)}")
        if label_box is not None:
            box_x, box_y, box_w, box_h, gilt = label_box
            data = picture.read_bytes()
            filled = False
            lettered = False
            for y in range(box_y, box_y + box_h):
                for x in range(box_x, box_x + box_w):
                    sample = ppm_pixel(data, x, y)
                    if sample == tuple(gilt):
                        filled = True
                    elif sum(sample) + 80 < sum(gilt):
                        lettered = True
            if not filled or not lettered:
                sys.exit(f"{name} control {label_box[:4]} filled {filled} lettered {lettered}")
        if pictures is not None:
            pictures.append(picture.read_bytes())
        if turned or snapshot or region:
            from check_native_start import ppm_size, region_digest

            data = picture.read_bytes()
            if ppm_size(data) != size:
                sys.exit(f"{name} has the wrong picture size")
            if region:
                x, y, width, height, expected = region
                actual = region_digest(data, size[0], x, y, width, height)
                if actual != expected:
                    sys.exit(f"{name} region {region[:4]} has digest {actual}, expected {expected}")
        if digest is None:
            return report
        data = picture.read_bytes()
        if cover:
            from check_native_start import cover_band

            data = cover_band(data, *cover)
        actual = hashlib.sha256(data).hexdigest()
        if actual != digest:
            sys.exit(f"{name} frame {actual} differs from {digest}\n{report}")
        print(name, actual)
        return report
    finally:
        if profile_home is None:
            shutil.rmtree(folder, ignore_errors=True)
