#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check the battle room's mutator layer on two programs.

Each game runs as a program of its own through its main loop on the dummy SDL
drivers, over 127.0.0.1, at a DirectPlay port of the check's own
(--dplay-port). The host is started with --mutator on ridge-tough. A joiner
whose user folder lacks that package makes the host keep START waiting,
lacking at position 0, does not reread the Mutators folder on every frame, and
reads the host-mutator fetch state once a frame. A joiner who has the package
builds the same layer. Both programs then play a match, driven through the
automation endpoint, past the integrity report, and log the same game-data
digest. A match with no mutator logs a different digest, the same on both
machines. A mutator that changes nothing is built once. A hacks-only mutator
the plain game refuses stays built, names the dropped position, and allows
START. An installed copy named by id, with an origin record, builds the same
layer on both; the host's Mutators button counts it, and the room's chat
names it by its name, not its id, without the picker opening. Two machines whose mutators.clash-default differ,
with ridge-commander-copy (its manifest names no clash mode, and it clones
onto ARMCOM), build the same layer and play the host's mode: Add on the host
reaches the guest as Add, and a guest whose own default is Add still plays the
host's Replace. After the host starts with ridge-tough, its preferences hold
that multiplayer set and the guest's hold none. A room that never starts, and
a match with no mutator, store nothing. The host's next battle room opens the
picker on that set, with the remembered hint.
"""
import hashlib
from pathlib import Path
import re
import shutil
import tempfile
import time

import check_native_automation as automation
import native_check
import native_offline
from native_offline import Failure
from native_room import (ADDRESS, click_enabled, clients_of, control_named, free_port, Game, LINE_TIMEOUT,
                         play_match, preferences_file, same_integrity, start_match)

# Frames a joiner runs before it ends by itself: enough to join and exchange
# presence many times over.
JOIN_FRAMES = "900"
BUILT = re.compile(
    r"open-annihilation: mutators: room built \d+ in \d+ ms "
    r"loadout ([0-9a-f]{16}) layer ([0-9a-f]{16}) "
    r"mutators ([0-9a-f]{16}) dropped (\d+|none)"
)
MULTIPLAYER_SET = "open-annihilation.mutators.multiplayer"
REMEMBERED_HINT = "last multiplayer set"
ROOM = 'multiplayer: in the battle room of "Open Room" as '
RESOLVE = "open-annihilation: mutators: room resolve "
FETCH_READS = re.compile(
    r"open-annihilation: host mutators: read (\d+) times in (\d+) ticks, at most (\d+) in a tick"
)
PACKAGE_FILES = ("oamut.yaml", "mutator.lua")
NOOP_LUA = (
    "-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT\n"
    "-- SPDX-License-Identifier: GPL-3.0-only\n"
    "\n"
    "function mutate(ctx)\n"
    "  return {\n"
    "    units = function(units, ctx)\n"
    "    end\n"
    "  }\n"
    "end\n"
)
# min 15 and max 5 break the profile's min <= max rule, so the hack is refused
# and the mutator fails alone. A game without a mod still resolves hacks
# against the base profile, so a value the profile accepts would apply.
# ridge-commander-copy names no clash mode and clones onto an existing unit.
RENAMED_NOTE = "ridge-commander-copy renamed ARMCOM to ARMCOM_2"
REPLACED_NOTE = "ridge-commander-copy replaced ARMCOM from the game"
HACKS_LUA = (
    "-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT\n"
    "-- SPDX-License-Identifier: GPL-3.0-only\n"
    "\n"
    "function mutate(ctx)\n"
    "  return { hacks = { [\"console.game-speed-range\"] = { min = 15, max = 5 } } }\n"
    "end\n"
)


def built_lines(lines):
    """Returns every room-built line."""
    return [line for line in lines if "open-annihilation: mutators: room built " in line]


def wait_built(game):
    """Waits until the game has built its room's mutators."""
    game.wait_until("room built", lambda lines: any(map(BUILT.search, lines)))


def wait_start_allowed(game, wanted):
    """Waits until the last word on START is that the mutators allow it."""
    def allowed(lines):
        said = [line for line in lines if line.startswith("multiplayer: mutators ")]
        return said[-1:] == ["multiplayer: mutators allow START"]

    game.wait_until(wanted, allowed)


def install_package(source, user_folder, origin_sha=None):
    """Copies ridge-tough into the user's Mutators folder.

    With origin_sha, writes the origin record an install writes, naming that
    SHA-256. Without it, the folder is the same kind of package a path on
    --mutator resolves.
    """
    package = source / "tests" / "data" / "mutators" / "packages" / "ridge-tough"
    destination = user_folder / "Mutators" / "ridge-tough"
    destination.mkdir(parents=True, exist_ok=True)
    for name in PACKAGE_FILES:
        shutil.copyfile(package / name, destination / name)
    if origin_sha is not None:
        (destination / ".oa-origin.yaml").write_text(
            "oa-origin: 1\n"
            "origin: file\n"
            f'sha256: "{origin_sha}"\n'
            'installed: "2026-01-01"\n',
            encoding="utf-8")


def package_sha256(source):
    """A SHA-256 both installs can name. It covers the package's two files."""
    package = source / "tests" / "data" / "mutators" / "packages" / "ridge-tough"
    digest = hashlib.sha256()
    for name in PACKAGE_FILES:
        digest.update((package / name).read_bytes())
    return digest.hexdigest()


def write_package(folder, package_id, layer, lua):
    """Writes a one-layer package the check's games can share."""
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "oamut.yaml").write_text(
        "oamut: 1\n"
        f"id: {package_id}\n"
        f'name: "{package_id}"\n'
        'version: "1.0"\n'
        "author:\n"
        '  name: "Ridge Maker"\n'
        'tags: ["gameplay"]\n'
        'works-with: ["*"]\n'
        f"layers: [\"{layer}\"]\n",
        encoding="utf-8")
    (folder / "mutator.lua").write_text(lua, encoding="utf-8")


def copy_package(folder, user_folder, package_id):
    """Installs a hand-written package as a folder, with no origin record."""
    destination = user_folder / "Mutators" / package_id
    if destination.exists():
        shutil.rmtree(destination)
    shutil.copytree(folder, destination)


def write_clash_default(path, mode):
    """Writes mutators.clash-default before the game reads its preferences."""
    path.write_text(
        native_offline.preferences_text() +
        f'"mutators.clash-default" "{mode}"\n',
        encoding="utf-8",
    )


def host_game(native, game_dir, workdir, name, user_folder, port, mutator, served=False,
              clash=None):
    """Starts a host. mutator is a --mutator value, or None for a plain room."""
    user_folder.mkdir(parents=True, exist_ok=True)
    if clash is not None:
        write_clash_default(preferences_file(workdir, name), clash)
    arguments = ["--dplay-port", str(port), "--host", "--player-name", "Hoster",
                 "--game-name", "Open Room"]
    if mutator is not None:
        arguments.extend(["--mutator", mutator])
    return Game(native, game_dir, workdir, name, arguments, user_folder=user_folder, served=served)


def joiner_game(native, game_dir, workdir, name, user_folder, port, frames=JOIN_FRAMES,
                served=False, clash=None):
    """Starts a joiner. frames None keeps it until the check quits it."""
    user_folder.mkdir(parents=True, exist_ok=True)
    if clash is not None:
        write_clash_default(preferences_file(workdir, name), clash)
    arguments = ["--dplay-port", str(port), "--join", ADDRESS, "--player-name", "Visitor"]
    if frames is not None:
        arguments.extend(["--frames", frames])
    return Game(native, game_dir, workdir, name, arguments, user_folder=user_folder, served=served)


def wait_mutators(game, count, name, mutator_id):
    """Waits until the game's Mutators button counts the room's set and the
    room's chat names it.

    The button reads "Mutators"; its automation text counts the set, "Mutators
    · N on" for N mutators on. The line the room posts when its list is turned
    on names each by its name, never by its id. Returns the button's text and
    that line.
    """
    text = None
    turned_on = []
    with clients_of(game) as (client,):
        deadline = time.monotonic() + LINE_TIMEOUT
        while time.monotonic() < deadline:
            control = control_named(client, "oa.mutators")
            text = control.get("text") if control is not None else None
            chat = client.request("room").get("chat") or []
            turned_on = [line for line in chat if "turned on mutators" in line]
            named = [line for line in turned_on if name in line and mutator_id not in line]
            if text == f"Mutators · {count} on" and named:
                return text, named[-1]
            time.sleep(0.1)
    raise Failure(
        f"{game.name}'s Mutators button reads {text!r}, not 'Mutators · {count} on', or its "
        f"turned-on lines {turned_on!r} do not name {name} by its name")


def require_same_build(host, visitor):
    """Returns the two room-built matches when they name the same digests."""
    host_built, guest_built = (game.found(BUILT)[-1:] for game in (host, visitor))
    if not host_built or not guest_built or host_built[0].groups() != guest_built[0].groups():
        raise Failure(
            "the host and the joiner did not log the same loadout, layer and mutator digests"
        )
    return host_built[0], guest_built[0]


def confirm_clash_mode(host, visitor, note, other):
    """Starts the match and waits until both machines log the host's clash mode.

    `note` is the line the host's mode writes. `other` is the line the other
    mode would write. Both machines must log `note` and neither may log `other`.
    """
    with clients_of(host, visitor) as (host_client, guest_client):
        start_match(host_client, guest_client)
        deadline = time.monotonic() + LINE_TIMEOUT
        while time.monotonic() < deadline:
            host.drain()
            visitor.drain()
            if any(other in line for line in host.lines + visitor.lines):
                raise Failure(f"a machine played the other clash mode: {other}")
            if (any(note in line for line in host.lines) and
                    any(note in line for line in visitor.lines)):
                host_client.request("quit")
                guest_client.request("quit")
                break
            time.sleep(0.2)
        else:
            raise Failure(f"the match did not log the host's clash mode: {note}")
    host.wait_end()
    visitor.wait_end()


def preferences_text(path):
    """The preferences file's text, or empty when the game wrote none."""
    if not path.is_file():
        return ""
    return path.read_text(encoding="utf-8")


def require_remembered(path):
    """The host's preferences name ridge-tough as the multiplayer set."""
    text = preferences_text(path)
    if MULTIPLAYER_SET not in text or "ridge-tough" not in text:
        raise Failure(f"{path.name} does not hold the multiplayer set ridge-tough")


def require_not_remembered(path, why):
    """The preferences file does not hold a multiplayer set."""
    if MULTIPLAYER_SET in preferences_text(path):
        raise Failure(why)


def open_remembered_picker(native, game_dir, workdir, source, preferences, user_folder):
    """Starts another battle room on the host's preferences and opens the picker.

    The room has no mutator on the command line, so the picker offers the set
    the last start stored, with the remembered hint, and ridge-tough is on.
    """
    install_package(source, user_folder)
    port = free_port()
    shutil.copyfile(preferences, preferences_file(workdir, "remembered-host"))
    host = host_game(
        native, game_dir, workdir, "remembered-host", user_folder, port, None,
        served=True)
    with native_check.stopped_at_end() as games:
        games.append(host)
        host.wait_for(ROOM + "Hoster")
        with clients_of(host) as (client,):
            automation.wait_screen(client, "mp_battleroom")
            click_enabled(client, "oa.mutators")
            deadline = time.monotonic() + LINE_TIMEOUT
            hint = None
            switch = None
            while time.monotonic() < deadline:
                hint = control_named(client, "oa.mutators.hint")
                switch = control_named(client, "oa.mutators.row.ridge-tough.switch.on")
                if (hint is not None and REMEMBERED_HINT in (hint.get("text") or "") and
                        switch is not None and switch.get("checked")):
                    break
                time.sleep(0.1)
            else:
                shown = hint.get("text") if hint is not None else None
                raise Failure(
                    "the next battle room did not open the picker on the remembered "
                    f"multiplayer set ({shown})"
                )
            client.request("quit")
        host.wait_end()


def check(native, game_dir, workdir, source):
    """Runs the rooms; raises Failure when a game differs.

    Returns the lines the success report prints.
    """
    evidence = []
    with native_check.stopped_at_end() as games:
        port = free_port()
        host = host_game(native, game_dir, workdir, "lacking-host", workdir / "lacking-host-user",
                         port, str(source / "tests" / "data" / "mutators" / "packages" /
                                   "ridge-tough"))
        games.append(host)
        host.wait_for(ROOM + "Hoster")
        wait_built(host)
        joined_at = time.monotonic()
        lacking = joiner_game(native, game_dir, workdir, "lacking-joiner",
                              workdir / "lacking-joiner-user", port)
        games.append(lacking)
        lacking.wait_for(ROOM + "Visitor")
        host.wait_until(
            "START held because the joiner lacks position 0",
            lambda lines: any(
                "mutators hold START: lacking" in line and "position 0" in line for line in lines
            ),
        )
        lacking.wait_end()
        host.stop()
        lacking.drain()
        # The guest keeps a failed resolve for a second, so it resolves about
        # once a second while it lacks the mutator, however slowly the build
        # runs; once a frame would be many times more.
        seconds = time.monotonic() - joined_at
        resolves = sum(1 for line in lacking.lines if RESOLVE in line)
        if resolves == 0 or resolves > int(seconds) + 5:
            raise Failure(
                f"the joiner resolved the missing mutator {resolves} times in {seconds:.0f} s"
            )
        # One read a frame. The joiner counts its reads in a line a second;
        # a tick that read twice without a press means the fetch ran again
        # inside a frame.
        counts = [
            tuple(int(value) for value in found.groups())
            for found in (FETCH_READS.search(line) for line in lacking.lines)
            if found is not None
        ]
        reads = sum(count[0] for count in counts)
        ticks = sum(count[1] for count in counts)
        most = max((count[2] for count in counts), default=0)
        if reads == 0 or most > 1 or reads > ticks:
            raise Failure(
                f"the joiner read the host's mutators {reads} times in {ticks} ticks, "
                f"at most {most} in a tick"
            )
        hold = next(line for line in host.lines if "mutators hold START: lacking" in line)
        evidence.append(hold)
        evidence.append(
            f"open-annihilation: host mutators: read {reads} times in {ticks} ticks, "
            f"at most {most} in a tick"
        )
        require_not_remembered(
            host.preferences, "a battle room that never started stored the multiplayer set"
        )
        require_not_remembered(
            lacking.preferences, "a guest that never started stored the multiplayer set"
        )

        port = free_port()
        built_host_user = workdir / "built-host-user"
        built_joiner_user = workdir / "built-joiner-user"
        install_package(source, built_joiner_user)
        host = host_game(
            native, game_dir, workdir, "built-host", built_host_user, port,
            str(source / "tests" / "data" / "mutators" / "packages" / "ridge-tough"),
            served=True)
        games.append(host)
        host.wait_for(ROOM + "Hoster")
        wait_built(host)
        visitor = joiner_game(
            native, game_dir, workdir, "built-joiner", built_joiner_user, port, frames=None,
            served=True)
        games.append(visitor)
        visitor.wait_for(ROOM + "Visitor")
        wait_built(visitor)
        wait_start_allowed(host, "START allowed after the joiner built")
        host.wait_until(
            "unit sync complete",
            lambda lines: any(line == "multiplayer: unit sync OK" for line in lines),
        )
        host_built, guest_built = require_same_build(host, visitor)
        evidence.append(host_built.group(0))
        evidence.append(guest_built.group(0))
        play_match(host, visitor)
        mutated = same_integrity(host, visitor)
        evidence.append(f"multiplayer: integrity game data {mutated}")
        evidence.append(f"multiplayer: integrity game data {mutated}")
        require_remembered(host.preferences)
        require_not_remembered(
            visitor.preferences, "the guest's preferences hold the multiplayer set"
        )
        remembered = host.preferences
        remembered_user = built_host_user
        open_remembered_picker(native, game_dir, workdir, source, remembered, remembered_user)
        evidence.append("mutator room check: the next battle room offers the remembered set")

        port = free_port()
        host = host_game(
            native, game_dir, workdir, "plain-host", workdir / "plain-host-user", port, None,
            served=True)
        games.append(host)
        host.wait_for(ROOM + "Hoster")
        visitor = joiner_game(
            native, game_dir, workdir, "plain-joiner", workdir / "plain-joiner-user", port,
            frames=None, served=True)
        games.append(visitor)
        visitor.wait_for(ROOM + "Visitor")
        play_match(host, visitor)
        plain = same_integrity(host, visitor)
        if plain == mutated:
            raise Failure(
                "a match with no mutator logged the same game-data digest as ridge-tough"
            )
        require_not_remembered(
            host.preferences, "a match with no mutator stored the multiplayer set"
        )
        require_not_remembered(
            visitor.preferences, "a guest of a match with no mutator stored the multiplayer set"
        )
        evidence.append(f"multiplayer: integrity game data {plain}")
        evidence.append(f"multiplayer: integrity game data {plain}")

        noop = workdir / "packages" / "noop-units"
        write_package(noop, "noop-units", "units", NOOP_LUA)
        port = free_port()
        noop_joiner = workdir / "noop-joiner-user"
        copy_package(noop, noop_joiner, "noop-units")
        host = host_game(native, game_dir, workdir, "noop-host", workdir / "noop-host-user", port,
                         str(noop))
        games.append(host)
        host.wait_for(ROOM + "Hoster")
        visitor = joiner_game(native, game_dir, workdir, "noop-joiner", noop_joiner, port)
        games.append(visitor)
        visitor.wait_for(ROOM + "Visitor")
        wait_built(visitor)
        wait_start_allowed(host, "START allowed for a mutator that changes nothing")
        visitor.wait_end()
        host.stop()
        host.drain()
        visitor.drain()
        if len(built_lines(host.lines)) != 1 or len(built_lines(visitor.lines)) != 1:
            raise Failure(
                "a mutator that changes nothing was built "
                f"{len(built_lines(host.lines))} and {len(built_lines(visitor.lines))} times"
            )
        evidence.extend(built_lines(host.lines))
        evidence.extend(built_lines(visitor.lines))

        hacks = workdir / "packages" / "hacks-only"
        write_package(hacks, "hacks-only", "hacks", HACKS_LUA)
        port = free_port()
        hacks_joiner = workdir / "hacks-joiner-user"
        copy_package(hacks, hacks_joiner, "hacks-only")
        host = host_game(native, game_dir, workdir, "hacks-host", workdir / "hacks-host-user",
                         port, str(hacks))
        games.append(host)
        host.wait_for(ROOM + "Hoster")
        visitor = joiner_game(native, game_dir, workdir, "hacks-joiner", hacks_joiner, port)
        games.append(visitor)
        visitor.wait_for(ROOM + "Visitor")
        wait_built(visitor)
        wait_start_allowed(host, "START allowed after a refused hack")
        host_built, guest_built = require_same_build(host, visitor)
        if host_built.group(4) != "0":
            raise Failure(
                f"the refused hack was dropped at {host_built.group(4)}, not position 0"
            )
        visitor.wait_end()
        host.stop()
        evidence.append(host_built.group(0))
        evidence.append(guest_built.group(0))

        origin = package_sha256(source)
        port = free_port()
        id_host_user = workdir / "id-host-user"
        id_joiner_user = workdir / "id-joiner-user"
        install_package(source, id_host_user, origin)
        install_package(source, id_joiner_user, origin)
        host = host_game(native, game_dir, workdir, "id-host", id_host_user, port, "ridge-tough",
                         served=True)
        games.append(host)
        host.wait_for(ROOM + "Hoster")
        wait_built(host)
        visitor = joiner_game(native, game_dir, workdir, "id-joiner", id_joiner_user, port)
        games.append(visitor)
        visitor.wait_for(ROOM + "Visitor")
        wait_built(visitor)
        wait_start_allowed(host, "START allowed for an installed id")
        host_built, guest_built = require_same_build(host, visitor)
        # The host never opened the picker, yet its button counts the
        # installed copy and its room's chat names it by its name, not by
        # the id it was started with.
        button_text, turned_on = wait_mutators(host, 1, "Ridge Tough", "ridge-tough")
        visitor.wait_end()
        host.stop()
        evidence.append(host_built.group(0))
        evidence.append(guest_built.group(0))
        evidence.append(
            f"mutator room check: the host's Mutators button after --mutator counts "
            f"{button_text!r}, and its chat {turned_on!r}")

        commander = source / "tests" / "data" / "mutators" / "packages" / "ridge-commander-copy"
        for name, host_mode, guest_mode, note, other in (
            ("clash-add", "add", "replace", RENAMED_NOTE, REPLACED_NOTE),
            ("clash-replace", "replace", "add", REPLACED_NOTE, RENAMED_NOTE),
        ):
            port = free_port()
            host_user = workdir / f"{name}-host-user"
            guest_user = workdir / f"{name}-joiner-user"
            copy_package(commander, host_user, "ridge-commander-copy")
            copy_package(commander, guest_user, "ridge-commander-copy")
            host = host_game(
                native, game_dir, workdir, f"{name}-host", host_user, port,
                "ridge-commander-copy", served=True,
                clash=host_mode)
            games.append(host)
            host.wait_for(ROOM + "Hoster")
            wait_built(host)
            visitor = joiner_game(
                native, game_dir, workdir, f"{name}-joiner", guest_user, port, frames=None,
                served=True, clash=guest_mode)
            games.append(visitor)
            visitor.wait_for(ROOM + "Visitor")
            wait_built(visitor)
            wait_start_allowed(host, f"START allowed when the host's clash mode is {host_mode}")
            host_built, guest_built = require_same_build(host, visitor)
            evidence.append(host_built.group(0))
            evidence.append(guest_built.group(0))
            confirm_clash_mode(host, visitor, note, other)
            evidence.append(note)
            evidence.append(note)
    return evidence


def main():
    args = native_check.arguments(
        __doc__, source={"type": Path, "required": True, "help": "the engine source tree"})
    with tempfile.TemporaryDirectory(prefix="native-net-room-mutators-", dir=args.scratch_root) as scratch:
        evidence = check(args.native, args.game_dir, Path(scratch), args.source)
    for line in evidence:
        print(line)
    print("room mutators check: a joiner without ridge-tough held START at position 0, and a "
          "joiner with it built the same loadout and layer; the host then allowed START, both "
          "integrity lines matched, and a match with no mutator logged a different digest; "
          "two machines whose clash defaults differ played the host's mode, and a host set "
          "to Add reached the guest as Add; the host's preferences held ridge-tough "
          "and the next battle room offered that set, and the guest's held none")


if __name__ == "__main__":
    native_check.run(main, "room mutators check")
