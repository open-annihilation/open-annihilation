#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Choose a screen size and a renderer as a player does, and hold the game to them.

Every run has a window on the dummy display, 1024x768, and is driven by input
events alone. The size is moved on the game's own Options page and on
Settings' Graphics page; the next battle must be drawn at it, showing more of
the same map. Each renderer Settings offers must be the one the battle names
and the one Settings says is asked for. --resolution must win for its run and
change nothing stored. With --game-dir, the size and the window's place must
also survive going to the other game and back.

With --card, battles larger than the old limit of the card's picture are drawn
in Full 3D and held to Software's. Then the card is made to fail while a battle
is in play: Software must draw on, Settings must say so, and the renderer
records beside the player's preferences must hold the failure. With Enhanced
anti-aliasing on, Settings and the graphics log must name the samples the card
drew, at the map's scale and zoomed out, and under Software where they work.

--video-driver and --render-driver open the windows on another display and
draw them with another driver. On a Linux machine whose graphics card has no
screen, `--video-driver offscreen --render-driver opengl` draws them on the
card, and the failure is then recorded against that driver. Name the driver
SDL itself picks there: the run that keeps records leaves the choice to SDL.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

from battle_steps import CARD_LADDER, check, click
from check_native_camera import SETTLE, turn
from check_native_overlay import F1, GEAR, OK, SHORTCUT, SKIRMISH, Shown

ROOT = Path(__file__).resolve().parents[4]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "src" / "app" / "automation" / "tests")]
import check_native_automation as automation
import check_native_game_switch_roundtrip as roundtrip
import native_offline

SIZE_KEY = '"open-annihilation.screen-size"'
PLACE_KEY = '"open-annihilation.window-place"'
RENDERER_KEY = '"open-annihilation.renderer"'
SMOOTHING_KEY = '"open-annihilation.anti-aliasing"'
LAST_GAME = '"open-annihilation.last-game"'
# The game's own Options page, on the menu's 640x480 canvas: the button that
# opens it, the Visual tab, the size slider's arrow and OK. The arrow stops at
# the largest size, the display's own.
VISUAL = [click(553, 434), click(425, 125)]
LARGER = click(394, 201)
OPTIONS_OK = click(500, 368)
LARGEST = [*VISUAL, LARGER * 8, OPTIONS_OK]
LEAVE = click(87, 432)
BOOKS = click(544, 36)
GRAPHICS = "settings.nav.graphics"
SLIDER = "settings.screen-size"
STRIP = "settings.renderer"
PLAY_TA = "library.games.totala.play"
# What each renderer's row says here: the named render driver keeps the card
# out of use, but for a run that takes it for one that can draw the battle.
UNUSED = "Not in use: the environment names a driver."
RENDERERS = {
    "software": ("Software", "Software: the processor draws every frame."),
    "hardware-2d": ("Hardware 2D", UNUSED),
    "full-3d": ("Full 3D", "Full 3D in use: the card draws the view."),
}


# What Enhanced anti-aliasing's row says at 2x: of a battle the card drew, and of one the
# processor did.
DRAWN_FINER = "In 3D the card draws 2x2 samples a pixel and scales them down for smoother edges."
CARD_ONLY = "Works in 3D: the graphics card draws the view finer for smoother edges."

# The display the windows open on and the driver that draws them.
DRIVERS = {"SDL_VIDEO_DRIVER": "dummy", "SDL_RENDER_DRIVER": "software"}


def environment(home):
    """The surroundings of one run, its files all under one folder."""
    return dict(os.environ, HOME=str(home), CFFIXED_USER_HOME=str(home),
                XDG_DATA_HOME=str(home / "offline-data"), XDG_CONFIG_HOME=str(home / "config"),
                SDL_AUDIO_DRIVER="dummy", OA_NOTE_LIBRARY="1", **DRIVERS)


def write_steps(home, steps):
    """Writes the input, one step a frame."""
    path = home / "events.json"
    path.write_text(json.dumps({"steps": [
        {"frame": frame, "events": events} for frame, events in enumerate(steps, 2) if events
    ]}), encoding="utf-8")
    return path


def window_sizes(report):
    """The sizes the games' windows opened at, in order."""
    return re.findall(r"^open-annihilation: window: (\d+x\d+) on a 1024x768 desktop", report, re.M)


def own_preferences(home):
    """Where the game keeps the player's own preferences in one home."""
    if sys.platform == "darwin":
        folders = home / "Library" / "Application Support"
        return folders / "net.coreprime.open-annihilation" / "preferences.conf"
    return home / "config" / "open-annihilation" / "preferences.conf"


class Player:
    """One player's preferences, kept from run to run."""

    def __init__(self, game, folder, keep, name, *stored, own_profile=False):
        self.game = game
        self.home = Path(folder)
        self.keep = keep
        self.name = name
        self.own_profile = own_profile
        self.preferences = own_preferences(self.home) if own_profile else self.home / "preferences.conf"
        self.preferences.parent.mkdir(parents=True, exist_ok=True)
        self.preferences.write_text(
            native_offline.preferences_text() + "".join(line + "\n" for line in stored),
            encoding="utf-8")

    def stored(self, name):
        """The stored line of one setting, or None."""
        for line in self.preferences.read_text(encoding="utf-8").splitlines():
            if line.startswith(name + " "):
                return line.removeprefix(name + " ").strip('"')
        return None

    def play(self, what, steps, *arguments, game=("--game", "kingdoms")):
        """Runs the steps and returns what the window showed at the end."""
        name = f"{self.name}, {what}"
        picture = self.home / "window.ppm"
        picture.unlink(missing_ok=True)
        command = [self.game, *game, "--skip-intro", "--mute", *arguments,
                   "--input-events", write_steps(self.home, steps),
                   "--frames", str(len(steps) + 3), "--snapshot", picture]
        options = dict(env=environment(self.home), capture_output=True, text=True, errors="replace",
                       timeout=120, check=False)
        if self.own_profile:
            # A run with a named driver keeps no records of drivers.
            del options["env"]["SDL_RENDER_DRIVER"]
            options["env"][native_offline.OWN_PROFILE] = "1"
        else:
            command += ["--preferences-file", self.preferences]
        run = subprocess.run(command, **options)
        if run.returncode or not picture.is_file():
            sys.exit(f"{name}: exit status {run.returncode}\n{run.stdout}{run.stderr}")
        drawn = picture.read_bytes()
        if self.keep:
            (self.keep / (re.sub(r"[^\w]+", "-", name) + ".ppm")).write_bytes(drawn)
        shown = Shown(name, run.stdout, drawn)
        shown.values = dict(re.findall(r"^Dialog value (\S+) (.+)$", run.stdout, re.M))
        return shown

    def battle(self, what, before, size, *arguments):
        """Plays a skirmish after some steps and holds its frame to a size."""
        shown = self.play(what, [*before, *SKIRMISH, None, None], *arguments)
        width, height = size
        # The panel and the bar keep their sizes, so the map takes the rest.
        area = f"Play area: {width - 128}x{height - 48} pixels."
        if shown.size != size or area not in shown.report:
            shown.fail(f"the battle is not drawn at {size}: snapshot {shown.size}, no {area!r}")
        frames = re.findall(r"^Battle frame: (\d+)x(\d+)$", shown.report, re.M)
        last = tuple(int(side) for side in frames[-1]) if frames else (640, 480)
        if last != size:
            shown.fail(f"the report names {frames}, not {size}")
        print(f"{shown.name}: {width}x{height}")
        return shown


def seeded(player):
    """The first tick of the same skirmish without a window, at the stored size."""
    return player.play("seeded", [*SKIRMISH, None, None], "--headless-check", "--seed", "7")


def map_rows(shown, left, top, width, height):
    """The colours of a rectangle of the snapshot, a row at a time."""
    stride = 3 * shown.size[0]
    return [shown.pixels[y * stride + 3 * left:y * stride + 3 * (left + width)]
            for y in range(top, top + height)]


def shows_more_map(small, large):
    """The small battle's map lies, pixel for pixel, inside the large one's."""
    across, down = small.size[0] - 128, small.size[1] - 48
    # Clear of the edges, where the fog and the panel's frame end differently.
    margin = 32
    wanted = map_rows(small, margin, margin, across - 2 * margin, down - 2 * margin)
    rows = map_rows(large, 0, 0, large.size[0] - 128, large.size[1] - 48)
    middle = len(wanted) // 2
    for y in range(middle, len(rows) - len(wanted) + middle + 1):
        x = rows[y].find(wanted[middle])
        while x >= 0:
            if x % 3 == 0 and all(
                    rows[y - middle + at][x:x + len(line)] == line for at, line in enumerate(wanted)):
                print(f"{large.name}: the smaller battle's map lies at {x // 3},{y - middle}")
                return
            x = rows[y].find(wanted[middle], x + 1)
    large.fail(f"the map of {small.name} is not in this one's")


def check_sizes(game, keep):
    """The game's own page, then Settings' slider, then --resolution over both."""
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "options page")
        player.battle("first battle", [], (640, 480))
        small = seeded(player)
        # Opening the page and pressing OK is no choice of a size.
        player.play("untouched", [*VISUAL, OPTIONS_OK])
        if player.stored(SIZE_KEY) is not None:
            sys.exit(f"an untouched slider stored {player.stored(SIZE_KEY)}")
        player.battle("1024x768", LARGEST, (1024, 768))
        shows_more_map(small, seeded(player))
        if player.stored(SIZE_KEY) != "1024x768":
            sys.exit(f"the options page stored {player.stored(SIZE_KEY)}")
        # The next start opens at it, and --resolution is for one run.
        player.battle("next start", [], (1024, 768))
        before = player.preferences.read_bytes()
        player.battle("--resolution", [], (800, 600), "--resolution", "800x600")
        if player.preferences.read_bytes() != before:
            sys.exit("--resolution changed the preferences")

    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "Settings")
        opened = player.play("open", [GEAR])
        # The row lies below the page's first screenful.
        graphics = [*opened.press(GRAPHICS), {"kind": "pointer_move", "x": 392, "y": 240}]
        graphics += [{"kind": "wheel", "dx": 0, "dy": -1}] * 8
        page = player.play("graphics", [GEAR, graphics])
        if page.values.get(SLIDER) != "640 x 480":
            page.fail(f"the slider opens at {page.values.get(SLIDER)}")
        if not 100 < page.place(SLIDER)[1] < page.place(OK)[1] - 20:
            page.fail(f"the slider is out of view at {page.place(SLIDER)}")
        # The knob goes to the press, here near the right end of the track,
        # which leaves the last two fifths of the row to the value's text.
        x, y, width, height = page.place(SLIDER)
        end = {"x": x + width * 3 // 5, "y": y + height // 2, "space": "window"}
        press = [{"kind": kind, **end} for kind in ("pointer_move", "button_down", "button_up")]
        choose = [GEAR, graphics, press]
        chosen = player.play("slider", choose)
        if chosen.values.get(SLIDER) != "1024 x 768":
            chosen.fail(f"the slider's last stop is {chosen.values.get(SLIDER)}")
        player.battle("1024x768", [*choose, opened.press(OK)], (1024, 768))
        shows_more_map(small, seeded(player))
        if player.stored(SIZE_KEY) != "1024x768":
            sys.exit(f"Settings stored {player.stored(SIZE_KEY)}")


def check_renderer(game, keep, word):
    """Settings picks a renderer; the battle and Settings over it agree."""
    caption, status = RENDERERS[word]
    before = "hardware-2d" if word == "software" else "software"
    with tempfile.TemporaryDirectory() as folder:
        # Full 3D takes the display's own renderer for a card that can draw it.
        capable = ("--force-capable",) if word == "full-3d" else ()
        player = Player(game, folder, keep, word, f'{RENDERER_KEY} "{before}"')
        opened = player.play("open", [GEAR])
        page = player.play("graphics", [GEAR, opened.press(GRAPHICS)])
        offered = [name.removeprefix(STRIP + ".") for name in page.controls
                   if name.startswith(STRIP + ".")]
        if offered != list(RENDERERS):
            page.fail(f"Settings offers {offered}")
        choose = [GEAR, opened.press(GRAPHICS), page.press(f"{STRIP}.{word}")]
        chosen = player.play("chosen", choose)
        if chosen.values.get(STRIP) != caption:
            chosen.fail(f"the strip shows {chosen.values.get(STRIP)}, not {caption}")
        accept = [*choose, opened.press(OK)]
        fought = player.battle("battle", accept, (640, 480), *capable)
        lines = re.findall(r"^Renderer: (\S+) \(", fought.report, re.M)
        if lines != [word]:
            fought.fail(f"the battle names {lines}, not {word}")
        if player.stored(RENDERER_KEY) != word:
            fought.fail(f"{player.stored(RENDERER_KEY)} is stored")
        # Settings over the battle, on the page it was left on.
        steps = [*SKIRMISH, None, F1, SHORTCUT, opened.press(GRAPHICS)]
        over = player.play("status", steps, *capable)
        last = over.report.rsplit("Dialog oa_settings", 1)[-1]
        if over.values.get(STRIP) != caption or f"Dialog line {status}" not in last:
            over.fail(f"Settings shows {over.values.get(STRIP)}, not {caption} with {status!r}")
        print(f"{over.name}: {caption}, {status}")
        return fought


class Session:
    """One process that goes from game to game, watched by nobody but this check.

    It takes no --frames, --snapshot or --resolution, so it keeps the
    window's place as a player's run does.
    """

    def __init__(self, player, game_dir, game, steps):
        self.home = player.home
        self.name = player.name
        endpoint = self.home / "automation.json"
        endpoint.unlink(missing_ok=True)
        text = player.preferences.read_text(encoding="utf-8")
        text = re.sub(rf"^{LAST_GAME} .*\n", "", text, flags=re.M) + f'{LAST_GAME} "{game}"\n'
        player.preferences.write_text(text, encoding="utf-8")
        self.log = self.home / "session.log"
        with self.log.open("w", encoding="utf-8") as out:
            self.process = subprocess.Popen(
                [player.game, "--game-dir", str(game_dir), "--skip-intro", "--mute",
                 "--preferences-file", str(player.preferences), "--fark", "--fark-file",
                 str(endpoint), "--input-events", str(write_steps(self.home, steps))],
                cwd=self.home, env=dict(environment(self.home), OA_GAME_DIR=str(game_dir)),
                stdout=out, stderr=subprocess.STDOUT)
        self.client = None
        try:
            deadline = time.monotonic() + roundtrip.START_TIMEOUT
            while not endpoint.is_file():
                if self.process.poll() is not None or time.monotonic() > deadline:
                    raise roundtrip.Failure(f"no endpoint, exit status {self.process.poll()}")
                time.sleep(0.05)
            address = json.loads(endpoint.read_text(encoding="utf-8"))
            self.client = automation.Client(address["address"])
            self.client.sock.settimeout(roundtrip.STEP_TIMEOUT)
            hello = self.client.request("hello", versions=[1], client="display",
                                        token=address["token"])
            if not hello.get("ok"):
                raise roundtrip.Failure(f"hello refused: {hello}")
            roundtrip.wait_for_screen(self.client, "main_menu", roundtrip.STEP_TIMEOUT)
        except Exception as error:
            self.stop(error)

    def report(self):
        """What the process has written."""
        return self.log.read_text(encoding="utf-8", errors="replace")

    def stop(self, error):
        """Ends the process and the check."""
        self.process.kill()
        self.process.wait()
        sys.exit(f"{self.name}: {error}\n{self.report()[-4000:]}")

    def through_kingdoms(self):
        """Goes from Total Annihilation to Kingdoms, whose own input returns here."""
        try:
            roundtrip.switch_ta_to_kingdoms(self.client)
            roundtrip.wait_for_screen(self.client, "main_menu", roundtrip.STEP_TIMEOUT)
        except Exception as error:
            self.stop(error)

    def quit(self):
        """Quits from the menu and returns the sizes the windows opened at."""
        try:
            self.client.send_raw(automation.encode({"id": self.client.next_id + 1, "op": "quit"}))
            status = self.process.wait(timeout=roundtrip.EXIT_TIMEOUT)
            self.client.close()
        except Exception as error:
            self.stop(error)
        if status:
            sys.exit(f"{self.name}: exit status {status}\n{self.report()[-4000:]}")
        return window_sizes(self.report())


def play_other(player, game_dir, size):
    """The steps from Kingdoms' menu to the other game, in a window of a size."""
    with tempfile.TemporaryDirectory() as folder:
        probe = Player(player.game, folder, None, player.name + ", Library",
                       f'{LAST_GAME} "kingdoms"')
        # Naming the game on the command line would lock the Library's rows.
        books = probe.play(size, [BOOKS], "--resolution", size, game=("--game-dir", game_dir))
    return [BOOKS, books.press(PLAY_TA)]


def check_place(game, game_dir, keep):
    """A remembered place holds in both games, byte for byte."""
    place = "window 800x600 at 40,30 on 0,0,1024,768"
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "remembered place", f'{PLACE_KEY} "{place}"')
        session = Session(player, game_dir, "kingdoms", play_other(player, game_dir, "800x600"))
        session.through_kingdoms()
        sizes = session.quit()
        if sizes != ["800x600"] * 4 or player.stored(PLACE_KEY) != place:
            sys.exit(f"{player.name}: {sizes}, {player.stored(PLACE_KEY)}\n{session.report()}")
        # The battle follows the window's remembered size, too.
        player.battle("battle", [], (800, 600))
        print(f"{player.name}: {sizes}, {place}")


def check_size_through_games(game, game_dir, keep):
    """A size chosen in Kingdoms is the other game's as well, there and back."""
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "chosen size")
        steps = [*LARGEST, None, *play_other(player, game_dir, "1024x768")]
        session = Session(player, game_dir, "kingdoms", steps)
        session.through_kingdoms()
        sizes = session.quit()
        if sizes != ["640x480"] + ["1024x768"] * 3 or player.stored(SIZE_KEY) != "1024x768":
            sys.exit(f"{player.name}: {sizes}, {player.stored(SIZE_KEY)}\n{session.report()}")
        print(f"{player.name}: {sizes}, {player.stored(PLACE_KEY)}")


def player_leaves(player, steps):
    """A player's own run of Kingdoms, which takes the steps and then Exit."""
    run = subprocess.run(
        [player.game, "--game", "kingdoms", "--skip-intro", "--mute", "--preferences-file",
         player.preferences, "--input-events", write_steps(player.home, [*steps, LEAVE])],
        env=environment(player.home), capture_output=True, text=True, errors="replace",
        timeout=120, check=False)
    if run.returncode or window_sizes(run.stdout) != ["640x480"]:
        sys.exit(f"{player.name}: exit status {run.returncode}\n{run.stdout}{run.stderr}")


def check_place_kept(game, keep):
    """Kingdoms by itself keeps the place of the window a player resized."""
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "kept place")
        player_leaves(player, [*LARGEST, None])
        place = player.stored(PLACE_KEY)
        if not place or not place.startswith("window 1024x768 at "):
            sys.exit(f"{player.name}: stored as {place}")
        print(f"{player.name}: {place}")


def check_first_start(game, game_dir, keep):
    """Kingdoms' own first size is not a choice, and leaves the other game's alone."""
    with tempfile.TemporaryDirectory() as folder:
        untouched = Player(game, folder, keep, "other game alone")
        alone = Session(untouched, game_dir, "totala", []).quit()
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "first start")
        player_leaves(player, [])
        if player.stored(PLACE_KEY) is not None:
            sys.exit(f"{player.name}: the first start stored {player.stored(PLACE_KEY)}")
        sizes = Session(player, game_dir, "totala", []).quit()
        if sizes != alone or len(sizes) != 1:
            sys.exit(f"{player.name}: the other game opened at {sizes}, not {alone}")
        print(f"{player.name}: no place stored, the other game opens at {sizes[0]}")


CARD_SCENE = re.compile(r"^Card scene: (\d+)x(\d+), (\d+) terrain quads, (\d+) sprites, (\d+) meshes, "
                        r"(\d+) shadows, (\d+) shroud tiles\.$", re.M)


def check_card_size(game, keep, size):
    """A skirmish the card draws at a size in play, and one held to Software's picture there."""
    asked = "{}x{}".format(*size)
    # A run without a window has a limit of its own.
    plain = tuple(min(side, 2048) for side in size)
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, f"full-3d at {asked}", f'{RENDERER_KEY} "full-3d"')
        fought = player.battle("battle", [], size, "--resolution", asked, "--force-capable")
        lines = re.findall(r"^Renderer: (\S+) \(", fought.report, re.M)
        if lines != ["full-3d"]:
            fought.fail(f"the battle names {lines}, not full-3d")
        if f"Battle frame: {asked}" not in fought.report.splitlines():
            fought.fail(f"the battle's frame is not {asked}")
        report = check([game, "--game", "kingdoms", "--headless-check", "--skip-intro", "--mute",
                        "--terrain", "Castle", "--resolution", "{}x{}".format(*plain), "--seed", "7", "--match-ticks",
                        "100", "--renderer=full-3d", "--check-renderer-ladder"],
                       f"compared at {plain}", [None], None, CARD_LADDER, snapshot=True, size=plain)
    # The commander and its shadow stand on the ground under the fog.
    for told, wanted in ((fought.report, size), (report, plain)):
        drawn = [tuple(map(int, found)) for found in CARD_SCENE.findall(told)]
        if len(drawn) != 1 or drawn[0][:2] != wanted or 0 in drawn[0]:
            sys.exit(f"{player.name}: the card's scenes are {drawn}\n{told}")
        print(f"{player.name}: {drawn[0]}")


def check_smoothing(game, keep):
    """Enhanced anti-aliasing's row says what the card drew, zoomed out too, and where the level works."""
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "smoothing", f'{SMOOTHING_KEY} "2"')
        opened = player.play("open", [GEAR])
        over = [F1, SHORTCUT, opened.press(GRAPHICS)]
        for what, renderer, steps, hint in (
                ("card", "full-3d", [None], DRAWN_FINER),
                ("card, zoomed out", "full-3d", [turn(-2), *SETTLE], DRAWN_FINER),
                ("software", "software", [None], CARD_ONLY)):
            shown = player.play(what, [*SKIRMISH, *steps, *over], f"--renderer={renderer}",
                                "--force-capable")
            last = " ".join(re.findall(r"^Dialog line (.+)$",
                                       shown.report.rsplit("Dialog oa_settings", 1)[-1], re.M))
            if hint not in last:
                shown.fail(f"Settings does not say {hint!r}")
            told = re.findall(r"^open-annihilation: graphics: full tier: anti-aliasing 2x2 ",
                              shown.report, re.M)
            if len(told) != (renderer == "full-3d"):
                shown.fail(f"the graphics log names the samples {len(told)} times")
            print(f"{shown.name}: {hint}")


def check_card_failure(game, keep):
    """The card fails in play: Software draws on, Settings tells, and the record stays."""
    with tempfile.TemporaryDirectory() as folder:
        player = Player(game, folder, keep, "failing card", own_profile=True)
        opened = player.play("open", [GEAR])
        records = player.preferences.with_name("renderer-state.conf")
        steps = [*SKIRMISH, *[None] * 12, F1, SHORTCUT, opened.press(GRAPHICS)]
        # A run that input drives reads no settings the player stored.
        asked = "--renderer=full-3d", "--force-capable"
        capable = player.play("no failure", steps, *asked)
        shown = player.play("failure", steps, *asked, "--fail-full-3d-check")
        for run, wanted, status in (
                (capable, ["full-3d"], "Full 3D in use: the card draws the view."),
                (shown, ["full-3d", "software"], "Not in use: an error stopped it for this run.")):
            lines = re.findall(r"^Renderer: (\S+) \(", run.report, re.M)
            last = run.report.rsplit("Dialog oa_settings", 1)[-1]
            if lines != wanted or f"Dialog line {status}" not in last:
                run.fail(f"drawn by {lines}, not {wanted} with {status!r}")
        told = "the card stopped drawing the battle (SDL_RenderGeometryRaw: failed as asked); Software draws it"
        if shown.report.count(told) != 1 or told in capable.report:
            shown.fail("the failure is not told once")
        kept = records.read_text(encoding="utf-8") if records.is_file() else ""
        # The strike stands against the driver that drew the window.
        struck = re.escape(DRIVERS["SDL_RENDER_DRIVER"])
        if not re.search(rf'^"strike\.{struck}" "card SDL_RenderGeometryRaw ', kept, re.M):
            shown.fail(f"the renderer records hold {kept!r}")
        print(f"{player.name}: {kept.splitlines()[-1]}")


def main():
    """Run every part, three at a time."""
    reader = argparse.ArgumentParser(description=__doc__)
    reader.add_argument("--keep", type=Path, help="a folder for the windows' pictures")
    reader.add_argument("--game-dir", type=Path, help="Total Annihilation, for the switches")
    reader.add_argument("--card", action="store_true", help="check battles on the card alone")
    reader.add_argument("--video-driver", default=DRIVERS["SDL_VIDEO_DRIVER"],
                        help="SDL's video driver for the windows, as offscreen where a card has no display")
    reader.add_argument("--render-driver", default=DRIVERS["SDL_RENDER_DRIVER"],
                        help="SDL's render driver for the windows, as opengl for a graphics card")
    reader.add_argument("game", help="open-annihilation")
    options = reader.parse_args()
    DRIVERS.update(SDL_VIDEO_DRIVER=options.video_driver, SDL_RENDER_DRIVER=options.render_driver)
    if options.keep:
        options.keep.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(max_workers=3) as pool:
        if options.card:
            parts = [pool.submit(check_card_size, options.game, options.keep, size)
                     for size in ((1280, 1024), (2560, 1440))]
            parts += [pool.submit(part, options.game, options.keep)
                      for part in (check_card_failure, check_smoothing)]
        else:
            parts = [pool.submit(part, options.game, options.keep)
                     for part in (check_sizes, check_place_kept)]
            parts += [pool.submit(check_renderer, options.game, options.keep, word)
                      for word in RENDERERS]
        if options.game_dir:
            parts += [pool.submit(part, options.game, options.game_dir, options.keep)
                      for part in (check_place, check_size_through_games, check_first_start)]
    failures = [part.exception() for part in parts if part.exception()]
    if failures:
        sys.exit("\n\n".join(str(failure) for failure in failures))


if __name__ == "__main__":
    main()
