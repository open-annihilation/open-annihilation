# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Plays a TCP/IP battle room between games of this machine for the checks that need one."""
import contextlib
import json
import re
import time

import check_native_automation as automation
import native_check
from native_offline import Failure, preferences_text, RUNNER

ADDRESS = "127.0.0.1"
# Seconds a game may take to print a line the check waits for, or to end.
LINE_TIMEOUT = 120
# Seconds a driven match may take to pass the integrity report.
MATCH_TIMEOUT = 300
# The tick at which a disagreement would be reported. The match plays past it.
INTEGRITY_TICK = 600
INTEGRITY = re.compile(r"multiplayer: integrity game data ([0-9a-f]{16})")


def free_port():
    """Returns a free UDP port of every address, which is what a host binds."""
    return native_check.free_port("0.0.0.0")


class Game(native_check.Running):
    """A running game with preferences, user and data folders of its own.

    Preferences already at preferences_file(workdir, name) are kept. served
    gives the game an automation endpoint.
    """

    def __init__(self, native, game_dir, workdir, name, arguments, *, user_folder=None, served=True,
                 skip_intro=True, timeout=LINE_TIMEOUT, piped=None):
        workdir.mkdir(parents=True, exist_ok=True)
        self.preferences = preferences_file(workdir, name)
        if not self.preferences.exists():
            self.preferences.write_text(preferences_text(), encoding="utf-8")
        user_folder = user_folder or workdir / f"{name}-user"
        data = workdir / f"{name}.data"
        for folder in (user_folder, data):
            folder.mkdir(parents=True, exist_ok=True)
        command = [*RUNNER, str(native), "--game-dir", str(game_dir), "--mute",
                   *(["--skip-intro"] if skip_intro else []),
                   "--preferences-file", str(self.preferences), "--user-folder", str(user_folder),
                   "--data-dir", str(data)]
        self.fark_file = None
        if served:
            self.fark_file = workdir / f"{name}-fark" / "automation.json"
            self.fark_file.parent.mkdir(parents=True, exist_ok=True)
            command += ["--fark", "--fark-file", str(self.fark_file)]
        super().__init__(name, [*command, *arguments], cwd=workdir, timeout=timeout,
                         piped=piped)


class LoggedGame(Game):
    """A game without an automation endpoint that logs to a folder of its own."""

    def __init__(self, native, game_dir, workdir, name, arguments, **options):
        self.logs = workdir / f"{name}-log"
        self.logs.mkdir()
        super().__init__(native, game_dir, workdir, name, ["--log-dir", str(self.logs), *arguments],
                         served=False, **options)

    def log_text(self):
        """Returns the text of every log file written so far."""
        return "\n".join(path.read_text(encoding="utf-8", errors="replace")
                         for path in sorted(self.logs.glob("*.log")))

    def wait_in_log(self, wanted):
        """Waits for a line of the log. The output ending is not the end of the log; the game's end is."""
        deadline = time.monotonic() + self.timeout
        while True:
            ended = self.process.poll() is not None
            if wanted in self.log_text():
                return
            if ended or time.monotonic() >= deadline:
                raise Failure(f"{self.name} never logged: {wanted}\n{self.log_text()}\n{self.output()}")
            time.sleep(0.2)


def preferences_file(workdir, name):
    """Returns where the game of that name keeps its preferences."""
    return workdir / f"{name}.conf"


def open_client(game):
    """Waits for a game's automation endpoint and returns a client that has said hello."""
    if game.fark_file is None:
        raise Failure(f"{game.name} has no automation endpoint")
    deadline = time.monotonic() + game.timeout
    while not game.fark_file.is_file():
        game.drain()
        if game.process.poll() is not None:
            raise Failure(f"{game.name} ended before it served automation")
        if time.monotonic() >= deadline:
            raise Failure(f"{game.name} wrote no automation file")
        time.sleep(0.1)
    return automation.connect(json.loads(game.fark_file.read_text(encoding="utf-8")), game.name)


@contextlib.contextmanager
def clients_of(*games):
    """Yields a client of each game, and closes them all."""
    with contextlib.ExitStack() as opened:
        yield [opened.enter_context(contextlib.closing(open_client(game))) for game in games]


def control_named(client, name):
    """Returns the shown control of that name, or nothing."""
    for control in client.request("controls").get("controls", []):
        if control.get("name", "").lower() == name.lower():
            return control
    return None


def room_picture(client):
    """Returns the seated players, START and the last chat, for a failure in the room."""
    room = client.request("room")
    players = [{key: player.get(key) for key in ("slot", "ready", "team")}
               for player in room.get("players") or []]
    start = control_named(client, "START")
    shown = {key: start.get(key) for key in ("enabled", "visible")} if start is not None else None
    return {"players": players, "start": shown, "chat": (room.get("chat") or [])[-4:]}


def wait_enabled(client, name, screen):
    """Waits until a control is shown and enabled."""
    deadline = time.monotonic() + LINE_TIMEOUT
    while time.monotonic() < deadline:
        if client.request("screen").get("screen") == screen:
            control = control_named(client, name)
            if control is not None and control.get("enabled"):
                return
        time.sleep(0.1)
    raise Failure(f"{screen} never enabled {name}: {room_picture(client)}")


def click_enabled(client, name):
    """Clicks a control of the battle room once it is enabled."""
    wait_enabled(client, name, "mp_battleroom")
    automation.click_control(client, name, "mp_battleroom")


def click_ready(client):
    """Clicks this machine's own READY and waits until its player is ready."""
    slot = client.request("room").get("local_slot")
    click_enabled(client, f"READY{slot}")
    deadline = time.monotonic() + LINE_TIMEOUT
    while time.monotonic() < deadline:
        for player in client.request("room").get("players") or []:
            if player.get("slot") == slot and player.get("ready"):
                return
        time.sleep(0.1)
    raise Failure(f"READY{slot} did not ready the local player: {room_picture(client)}")


def start_match(host, *guests):
    """Readies every machine's player through its client, the host's last, and presses START.

    START stays gray until every seated player is ready and every machine's
    rules are the host's.
    """
    for client in (host, *guests):
        automation.wait_screen(client, "mp_battleroom")
    for client in (*guests, host):
        click_ready(client)
    click_enabled(host, "START")


def play_match(*games):
    """Starts a match from the room, the host first, plays it past the report and quits every game."""
    with clients_of(*games) as clients:
        start_match(*clients)
        deadline = time.monotonic() + MATCH_TIMEOUT
        room_deadline = time.monotonic() + LINE_TIMEOUT
        ticks = [0]
        while min(ticks) <= INTEGRITY_TICK:
            for game in games:
                game.drain()
            shown = [client.request("screen") for client in clients]
            ticks = [screen.get("tick") or 0 for screen in shown]
            names = [screen.get("screen") for screen in shown]
            if names[0] == "mp_battleroom" and time.monotonic() > room_deadline:
                raise Failure(f"START left the host in the battle room: {room_picture(clients[0])}")
            if "main_menu" in names:
                raise Failure(f"the match returned to the menu on {names}")
            if time.monotonic() > deadline:
                raise Failure(f"the match reached ticks {ticks} on {names}, not past {INTEGRITY_TICK}")
            time.sleep(0.2)
        for game in games:
            game.drain()
            if any("reports VerCheck issues" in line for line in game.lines):
                raise Failure(f"{game.name} reported VerCheck issues")
        for client in clients:
            client.request("quit")
    for game in games:
        game.wait_end()


def same_integrity(*games):
    """Returns the game-data digest every machine logged."""
    digests = []
    for game in games:
        found = game.found(INTEGRITY)
        if not found:
            raise Failure(f"{game.name} logged no integrity digest")
        digests.append(found[-1].group(1))
    if len(set(digests)) != 1:
        raise Failure(f"the machines logged different integrity digests {digests}")
    return digests[0]
