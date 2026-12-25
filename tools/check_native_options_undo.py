#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Undo Changes puts back every setting of each Options page.

The game runs on the dummy SDL drivers with its sound on, as the CD music runs
only then, from a fresh preferences file, on a copy of the installation made
of links so that its music folder is the check's own. SOUND, MUSIC, INTERFACE
and VISUALS are opened from Single player's Options, and in a skirmish from
the in-game menu. On each page every setting is changed and Undo Changes
pressed, one setting at a time and then all of them together; the page must
show what it opened with, and still show it when it is opened again.

The Music page is tried with CD Music on and off, and with and without music:

- without music its track is NO DISC, whatever the mode comes to;
- with music each track has the kind it had after Undo Changes, and after
  Cancel.

A Screen Size with one size to offer has nothing to change, and is passed by.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys
import tempfile
import time

import check_native_options_pages as pages
from check_native_options_pages import Failure, click, require, shown_controls, wait_screen

# Each page's settings by record name; one a screen does not show is passed by.
SETTINGS = {
    "SOUND": ("FXVOL", "SPEECH", "MODE"),
    "MUSIC": ("MUSICVOL", "TRACKTYPE", "TRACKMODE", "NOTRAK"),
    "SPEEDS": ("GAME", "SCREEN", "UNITCHAT", "LEFTCLICK", "MAXLINES", "TXTSCROL"),
    "VISUALS": ("VIDSLDR", "GAMMA", "ANTI", "BSHADOWS", "SHADING"),
}
TRANSPORT = ("CDPREV", "CDSTOP", "CDPLAY", "CDNEXT", "TRACKNUM")
# What a control shows of its setting.
SHOWN = ("text", "value", "enabled")
MUSIC_OFF = '"Total Annihilation|musicmode" "0"\n'
NO_DISC = "NO DISC"
MODES = 4
# The files of a disc's audio tracks: its data track, 1, has none and is not counted.
TRACK_FILES = ("2.mp3", "3.mp3", "4.mp3")
TRACKS = len(TRACK_FILES)
SLIDER_PRESSES = 40
# Long enough for the page's own steps, one a frame, to have run.
SETTLE_SECONDS = 0.1


def page_state(client, tab):
    """What the page's settings show, by name."""
    controls = shown_controls(client)
    names = SETTINGS[tab] + (TRANSPORT if tab == "MUSIC" else ())
    state = {
        name: tuple(controls[name].get(key) for key in SHOWN)
        for name in names
        if name in controls
    }
    require(len(state) > 1, f"{tab} shows no settings: {', '.join(controls)}")
    return state


def press_slider(client, name, right):
    """Presses the arrow at one end of a slider."""
    left, top, wide, high = [int(value) for value in shown_controls(client)[name]["rect"]]
    x = left + wide - 5 if right else left + 4
    y = top + high // 2
    client.call("ui.drag", {"x0": x, "y0": y, "x1": x, "y1": y, "space": "game"})


def change(client, tab, name):
    """Changes one setting. Returns False when the page has nothing to change."""
    before = page_state(client, tab)
    if name not in before or not before[name][SHOWN.index("enabled")]:
        return False
    control = shown_controls(client)[name]
    if control.get("kind") != "slider":
        click(client, name)
        require(page_state(client, tab)[name] != before[name], f"{tab}: {name} did not change")
        return True
    if control.get("min") == control.get("max"):
        return False
    for right in (True, False):
        for _ in range(SLIDER_PRESSES):
            press_slider(client, name, right)
            moved = page_state(client, tab)[name]
            if abs(moved[SHOWN.index("value")] - before[name][SHOWN.index("value")]) >= 5:
                return True
    require(name == "VIDSLDR", f"{tab}: {name}'s arrows did not move it")
    return False


def require_undone(client, tab, before, changed):
    """Presses Undo Changes: the page shows what it opened with."""
    click(client, "UNDO")
    time.sleep(SETTLE_SECONDS)
    after = page_state(client, tab)
    wrong = [f"{name} {before[name]} -> {after.get(name)}" for name in before
             if after.get(name) != before[name]]
    require(not wrong, f"{tab}: Undo Changes after {', '.join(changed)} left {'; '.join(wrong)}")


def check_page(client, tab, open_page):
    """Undoes each setting of a page alone, then all of them, and opens it again."""
    open_page(tab)
    before = page_state(client, tab)
    changed = []
    for name in SETTINGS[tab]:
        if change(client, tab, name):
            require_undone(client, tab, before, [name])
            changed.append(name)
    require(len(changed) > 0, f"{tab}: no setting could be changed")
    together = [name for name in SETTINGS[tab] if change(client, tab, name)]
    # CD Music that was off leaves the page's other settings grey until it is on.
    together += [
        name for name in SETTINGS[tab] if name not in together and change(client, tab, name)
    ]
    require_undone(client, tab, before, together)
    open_page("SOUND" if tab != "SOUND" else "MUSIC")
    open_page(tab)
    require(page_state(client, tab) == before, f"{tab} opens on other settings after Undo Changes")
    print(f"native-options-undo: {tab}: {', '.join(changed)} undone, and "
          f"{', '.join(together)} together", flush=True)


def check_modes_without_disc(client):
    """Without music the page says NO DISC in every mode, twice round."""
    for _ in range(2 * MODES):
        click(client, "TRACKMODE")
        time.sleep(SETTLE_SECONDS)
        controls = shown_controls(client)
        require(
            controls["TRACKNUM"].get("text") == NO_DISC,
            f"without music the mode {controls['TRACKMODE'].get('text')} shows track "
            f"{controls['TRACKNUM'].get('text')!r}, not {NO_DISC}",
        )


def track_kinds(client):
    """Each track's kind by its number, stepping once round the disc.

    Turns CD Music on first where it is off, as the transport is grey then.
    """
    if not shown_controls(client)["CDNEXT"].get("enabled"):
        click(client, "NOTRAK")
    kinds = {}
    for _ in range(TRACKS):
        click(client, "CDNEXT")
        controls = shown_controls(client)
        kinds[controls["TRACKNUM"].get("text")] = controls["TRACKTYPE"].get("text")
    tracks = [str(track + 1) for track in range(TRACKS)]
    require(sorted(kinds) == tracks, f"the disc's tracks are {sorted(kinds)}, not {tracks}")
    return kinds


def check_track_kinds(client, open_options, open_page):
    """Undo Changes and Cancel put every track's kind back."""
    for button in ("UNDO", "CANCEL"):
        open_page("MUSIC")
        before = track_kinds(client)
        for _ in range(TRACKS):
            click(client, "CDNEXT")
            click(client, "TRACKTYPE")
        changed = track_kinds(client)
        require(
            all(changed[track] != before[track] for track in before),
            f"TRACKTYPE left {changed} of {before}",
        )
        click(client, button)
        if button == "CANCEL":
            wait_screen(client, "single_player")
            open_options()
            open_page("MUSIC")
        after = track_kinds(client)
        require(after == before, f"{button} left the tracks' kinds {after}, not {before}")
    print("native-options-undo: the tracks' kinds undone and cancelled")


def walk(client, disc, music_on, whole):
    """The menus' pages, and a skirmish's when whole is set."""

    def open_options():
        click(client, "Options")
        wait_screen(client, "options")

    def open_page(tab):
        click(client, tab)
        wait_screen(client, tab.lower())
        time.sleep(SETTLE_SECONDS)

    def open_match_page(tab):
        click(client, tab)
        wait_screen(client, "match", "RESTORE")
        time.sleep(SETTLE_SECONDS)

    wait_screen(client, "main_menu")
    click(client, "SINGLE")
    wait_screen(client, "single_player")
    open_options()
    open_page("MUSIC")
    controls = shown_controls(client)
    track = controls["TRACKNUM"].get("text")
    require(track == ("1" if disc else NO_DISC), f"MUSIC opens on track {track!r}")
    require(
        bool(controls["CDPLAY"].get("enabled")) == music_on,
        f"CDPLAY is {'' if music_on else 'not '}grey with CD Music {'on' if music_on else 'off'}",
    )
    for tab in pages.TABS if whole else ("MUSIC",):
        check_page(client, tab, open_page)
    open_page("MUSIC")
    if disc:
        check_track_kinds(client, open_options, open_page)
    else:
        if not music_on:
            click(client, "NOTRAK")
        check_modes_without_disc(client)
    click(client, "CANCEL")
    wait_screen(client, "single_player")
    if whole:
        click(client, "Skirmish")
        wait_screen(client, "skirmish")
        click(client, "Start")
        wait_screen(client, "match", wait_ms=pages.MATCH_WAIT_MS)
        client.call("ui.key", {"action": "game.menu", "phase": "tap"})
        wait_screen(client, "match", "OK")
        # O is the in-game menu's Options button.
        client.call("ui.key", {"chord": "O", "phase": "tap"})
        wait_screen(client, "match", "PREV")
        for tab in pages.TABS:
            check_page(client, tab, open_match_page)
        open_match_page("MUSIC")
        check_modes_without_disc(client)
    client.call("game.quit")


def linked_installation(game_dir, folder, disc):
    """A copy of the installation made of links, with music of its own or none."""
    folder.mkdir()
    for entry in game_dir.iterdir():
        if entry.name.lower() != "music":
            (folder / entry.name).symlink_to(entry, target_is_directory=entry.is_dir())
    if disc:
        # The page names and sorts the tracks; none is played, so none needs a sound.
        (folder / "music").mkdir()
        for name in TRACK_FILES:
            (folder / "music" / name).write_bytes(name.encode())
    return folder


def check_start(native, game_dir, root, disc, music_on):
    """Starts one game and walks its pages. Returns what went wrong, or None."""
    name = f"{'with' if disc else 'without'} music, CD Music {'on' if music_on else 'off'}"
    try:
        with tempfile.TemporaryDirectory(prefix="options-undo-", dir=root) as work:
            pages.launch(
                native,
                linked_installation(game_dir, Path(work) / "game", disc),
                Path(work),
                lambda client: walk(client, disc, music_on, whole=music_on and not disc),
                choices="" if music_on else MUSIC_OFF,
                sound=True,
            )
    except (Failure, subprocess.TimeoutExpired, OSError) as error:
        return f"{name}: {error}"
    print(f"native-options-undo: {name}: ok", flush=True)
    return None


def main():
    """Walks the pages with and without music, with CD Music on and off, side by side."""
    parser = argparse.ArgumentParser()
    parser.add_argument("--native", required=True)
    parser.add_argument("--game-dir", required=True)
    parser.add_argument("--scratch-root", required=True)
    args = parser.parse_args()
    root = Path(args.scratch_root)
    root.mkdir(parents=True, exist_ok=True)
    game_dir = Path(args.game_dir).resolve()
    with ThreadPoolExecutor(max_workers=4) as starts:
        results = [
            starts.submit(check_start, Path(args.native), game_dir, root, disc, music_on)
            for disc in (False, True)
            for music_on in (True, False)
        ]
    wrong = [result.result() for result in results if result.result() is not None]
    require(not wrong, "\n".join(wrong))
    print("native-options-undo: ok")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (Failure, subprocess.TimeoutExpired, OSError) as error:
        print(f"native-options-undo: {error}", file=sys.stderr)
        sys.exit(1)
