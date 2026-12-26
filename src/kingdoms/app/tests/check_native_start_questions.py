#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Use the choices Kingdoms gives when a game or some of its content cannot start."""

from contextlib import closing, contextmanager
import os
from pathlib import Path
import re
import signal
import sys
import tempfile
import time

from check_native_fark import CTRL, ENTER, Failure, Player, automation, connect, expect, hits, listed
from check_native_library import MOD
from check_native_mod_unit import extract
from check_native_pickers import install
from native_registry import disabled_registries


# A script may read the map as soon as it starts.
READS_MAP = """return {start = function(game)
    assert(game.map.world_width > 0)
end}
"""


class Session:
    """A player with one preferences file and one user folder across game starts."""

    def __init__(self, home, native, tool, size):
        self.home, self.native, self.tool, self.size = home, native, tool, size
        self.user = home / "user"
        self.mod = self.user / "Mods" / "tak-ridge"
        self.mod.mkdir(parents=True)
        (self.mod / "oamod.yaml").write_text(MOD, encoding="utf-8")
        disabled_registries(self.user / "Registries.yaml")
        self.profile = home / "player.conf"
        self.profile.write_text(automation.PREFERENCES, encoding="utf-8")

    @contextmanager
    def run(self, *args, video="dummy"):
        """The temporary work folder keeps a new endpoint apart from an interrupted one's."""
        with tempfile.TemporaryDirectory(dir=self.home) as work:
            game = automation.Game(
                self.native, os.environ["OA_KINGDOMS_GAME_DIR"], Path(work),
                ["--game", "kingdoms", "--resolution", self.size, "--user-folder", str(self.user),
                 "--preferences-file", str(self.profile), *args], profile=False,
                variables={"SDL_VIDEO_DRIVER": video, "HOME": str(self.home), "XDG_DATA_HOME": str(self.home / "data"),
                           "XDG_CONFIG_HOME": str(self.home / "config")})
            try:
                with closing(connect(game)) as client:
                    player = Player(client, game)
                    player.reach("mainmenu1")
                    yield player
            except Failure as error:
                game.take_output()
                raise Failure(f"{error}\n" + "\n".join(game.lines[-8:])) from error
            finally:
                game.stop()


def answer(player, button, *words):
    """Read the explanation and click the actual button where it was drawn."""
    name = "oa." + button
    body = name.rsplit(".", 1)[0] + ".body"
    controls = listed(player.client)
    if body not in controls:
        raise Failure(f"expected {body}, saw {player.screen()}")
    text = controls[body]["text"]
    for word in words:
        expect(f"{word!r} in {text!r}", word in text, True)
    expect(name + " offered", controls[name]["enabled"], True)
    hits.click_named(player.client, name)
    expect(name + " closed", name in listed(player.client), False)


def battle(player):
    """Wait for the started game to run."""
    player.until("running battle", lambda s: s["screen"] == "battle" and s["tick"] > 5)


def load(player):
    player.press("PlayComputer")
    player.reach("battlemenusingle")
    player.press("LoadSkirmish")
    hits.click_named(player.client, "LoadGame")


def save(player, session):
    player.key(CTRL, 22)  # Ctrl+S
    player.reach("battle", ["savegame"])
    player.key(9)  # F, the saved game's name
    player.key(ENTER)
    player.reach("battle", [])
    expect("saved skirmish", (session.user / "Saves" / "f.tak").is_file(), True)


def saved_game(session, brain):
    """Save a live battle, then take its brain away or switch its mod off."""
    if brain:
        install(session.user, brain=True)
        package = session.user / "Brains" / "ridge-walker"
        script = package / "brain.lua"
        script.write_text(READS_MAP, encoding="utf-8")
        session.profile.write_text(automation.PREFERENCES +
                                   '"open-annihilation.brain.default" "ridge-walker"\n', encoding="utf-8")
    with session.run(*([] if brain else ["--mod-dir", str(session.mod)])) as player:
        player.press("PlayComputer")
        player.reach("battlemenusingle")
        player.press("Play")
        battle(player)
        save(player, session)
    if brain:
        with session.run() as player:
            load(player)
            battle(player)
            load_in_battle(player, None)
        package.rename(session.home / "away")
    else:
        # --base-game chose this run's mod, so the question must not offer another.
        with session.run("--base-game") as player:
            load(player)
            expect("offer to switch", "oa.load-save.turn-on" in listed(player.client), False)
            answer(player, "load-save.cancel", "Tak Ridge", "This run names its content")
            expect("mod stored", "tak-ridge" in session.profile.read_text(encoding="utf-8"), False)
    with session.run() as player:
        load(player)
        answer(player, "prompt.back" if brain else "load-save.cancel",
               "Ridge Walker" if brain else "Tak Ridge")
        player.reach("battlemenusingle", ["loadgame"])
        player.press("LoadGame")
        if brain:
            answer(player, "prompt.load-built-in", "Ridge Walker")
        else:
            answer(player, "load-save.turn-on", "Tak Ridge")
            expect("mod enabled", "tak-ridge" in session.profile.read_text(encoding="utf-8"), True)
        battle(player)
        if brain:
            load_in_battle(player)
            # The manifest is readable, but opening the seat runs a faulty script.
            (session.home / "away").rename(package)
            script.write_text('return {start = function() error("Cannot start") end}\n', encoding="utf-8")
            load_in_battle(player, "Could not start Ridge Walker")
    if brain:
        with session.run() as player:
            load(player)
            answer(player, "prompt.back", "Could not start Ridge Walker")
            player.reach("battlemenusingle", ["loadgame"])
            player.press("LoadGame")
            answer(player, "prompt.load-built-in", "Could not start Ridge Walker")
            battle(player)


def load_in_battle(player, reason="not installed here"):
    """The battle's menu holds the battle still until the question is answered.

    With no reason the brain is ready, and nothing is asked."""
    player.key(58)  # F1, the battle's menu
    held = player.reach("battle", ["f2menu"])["tick"]
    player.press("LoadGame")
    player.reach("battle", ["loadgame"])
    hits.click_named(player.client, "LoadGame")
    if reason is None:
        player.reach("battle", [])
        battle(player)
        return
    time.sleep(0.5)
    answer(player, "prompt.back", "Ridge Walker", reason)
    expect("tick behind the question", player.reach("battle", ["loadgame"])["tick"], held)
    hits.click_named(player.client, "LoadGame")
    answer(player, "prompt.load-built-in", "Ridge Walker")
    battle(player)


def system_quit(session):
    """SDL delivers SIGTERM as Quit. A shown window asks, unlike the dummy driver."""
    with session.run(video="offscreen") as player:
        player.press("PlayComputer")
        player.reach("battlemenusingle")
        player.press("Play")
        battle(player)
        player.game.process.send_signal(signal.SIGTERM)
        player.until("quit question", lambda _: "oa.close-battle.cancel" in listed(player.client))
        answer(player, "close-battle.cancel", "skirmish", "unsaved")
        battle(player)


def choose_mutator(player, remembered=False):
    player.press("PlayComputer")
    player.reach("battlemenusingle")
    hits.click_named(player.client, "oa.mutators")
    if not remembered:
        hits.click_named(player.client, "oa.mutators.row.keep-range")
        hits.click_named(player.client, "oa.mutators.row.keep-range.switch.on")
    hits.click_named(player.client, "oa.mutators.use")
    player.press("Play")


def stopped(session):
    """Back keeps the setup. Starting without the faulty mutator plays the battle."""
    install(session.user, brain=False)
    script = session.user / "Mutators" / "keep-range" / "mutator.lua"
    script.write_text('function mutate(ctx) return { units = function() error("Broken range") end } end\n',
                      encoding="utf-8")
    with session.run() as player:
        choose_mutator(player)
        answer(player, "prompt.back", "Keep Range", "Broken range")
        player.press("Play")
        answer(player, "prompt.start-without", "Keep Range")
        battle(player)
    with session.run() as player:
        choose_mutator(player, remembered=True)
        answer(player, "prompt.back", "Keep Range", "Broken range")


def interrupted(session):
    """Check both decisions about the remembered set and interrupt a restarted save."""
    install(session.user, brain=False)
    for keep in (True, False):
        with session.run() as player:
            choose_mutator(player, remembered=not keep)
            battle(player)
            if keep:
                save(player, session)
            # Session.run stops the process without sending Quit.
        with session.run() as player:
            answer(player, "prompt.keep-it" if keep else "prompt.forget-it", "Keep Range")
            stored = session.profile.read_text(encoding="utf-8")
            expect("remembered mutators", "open-annihilation.kingdoms.mutators.skirmish" in stored, keep)
    with session.run() as player:
        load(player)
        battle(player)
        player.key(58)  # F1
        player.reach("battle", ["f2menu"])
        player.press("Exit")
        player.press("Restart")
        player.reach("battle", [])
        battle(player)
    with session.run() as player:
        answer(player, "prompt.keep-it", "Keep Range")
        stored = session.profile.read_text(encoding="utf-8")
        expect("Restart left the set forgotten", "open-annihilation.kingdoms.mutators.skirmish" in stored, False)


def switch(session):
    """The profile cannot be replaced, or the advertised mod has become unreadable."""
    with session.run() as player:
        for name in ("oa.button", "oa.library.tab.mods", "oa.library.row.tak-ridge"):
            hits.click_named(player.client, name)
        for writable in (False, True):
            if writable:
                (session.mod / "oamod.yaml").write_text("oamod: 99\n", encoding="utf-8")
            else:
                session.profile.unlink()
                session.profile.mkdir()
            hits.click_named(player.client, "oa.library.action.play-now")
            answer(player, "prompt.ok", "SWITCH MOD")
            expect("returned to Library", "oa.library.close-x" in listed(player.client), True)
            if not writable:
                session.profile.rmdir()
                session.profile.write_text(automation.PREFERENCES, encoding="utf-8")


def missing_units(session):
    """The mod requests a monarch that is not among its units."""
    path = session.mod / "gamedata" / "sidedata.tdf"
    path.parent.mkdir()
    extract(session.tool, Path(os.environ["OA_KINGDOMS_GAME_DIR"]), "gamedata/sidedata.tdf", path)
    path.write_bytes(re.sub(rb"(?i)(commander\s*=\s*)\w+", rb"\1ZZKING", path.read_bytes(), count=1))
    with session.run("--mod-dir", str(session.mod)) as player:
        player.press("PlayComputer")
        player.reach("battlemenusingle")
        player.press("Play")
        expect("open mod folder", listed(player.client)["oa.notice.open"]["enabled"], True)
        answer(player, "notice.ok", "Tak Ridge", "ZZKING")
        player.reach("battlemenusingle")


def language(session):
    """The pack is gone and downloads are disabled."""
    session.profile.write_text(automation.PREFERENCES + '"open-annihilation.language" "zh-Hans"\n',
                               encoding="utf-8")
    with session.run() as player:
        expect("download off", listed(player.client)["oa.language-notice.download"]["enabled"], False)
        answer(player, "language-notice.use-english", "简体中文", "English")
        player.reach("mainmenu1", [])


def main(native, tool, size):
    checks = {"brain": lambda s: saved_game(s, True), "mod": lambda s: saved_game(s, False),
              "stopped": stopped, "interrupted": interrupted, "switch": switch,
              "missing units": missing_units, "language": language}
    if sys.platform.startswith("linux"):
        checks["system quit"] = system_quit
    failures = []
    for name, check in checks.items():
        with tempfile.TemporaryDirectory() as folder:
            try:
                check(Session(Path(folder), native, tool, size))
            except (Failure, KeyError, OSError) as error:
                failures.append(f"{name}: {error}")
            else:
                print(f"{size} {name} passed", flush=True)
    if failures:
        sys.exit("\n".join(failures))


if __name__ == "__main__":
    main(*sys.argv[1:])
