#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Get the host's packages and update a guest's or host's own mutator from a local registry."""

from contextlib import ExitStack, closing
import json
from pathlib import Path
import shutil
import sys
import tempfile

from check_native_map_packs import map_source, publish
from check_native_lan_captures import map_package
from check_native_library_registry import (
    BOOKS, GET, MAPS, MUTATOR, MUTATOR_RANGE, MUTATOR_TITLE, REFRESH, OneRun, Shelf, environment, packs,
    publish_update, room_packages)
from check_native_pickers import MATCH, room_player
from check_native_fark import ENTER, ESCAPE, TAB, Failure, expect, hits, listed
import kingdoms_lan as lan

MUTATORS = "oa.mutators"
TIP = "oa.battleroom.tip.line.0"
HOME = 74
UPDATED_RANGE = 80
NARROWEST_STRIP = 288  # under the map's name


def room_button(host):
    """Read the card, move away, and reach the same button without the pointer."""
    point = hits.centre(listed(host.client)[MUTATORS])
    hits.send(host.client, [hits.at_window("pointer_move", point)], "hover Mutators")
    try:
        host.until("Mutators tip", lambda _: listed(host.client).get(TIP, {}).get("text"), seconds=10)
        tip = listed(host.client)[TIP]["text"]
    except Failure:
        tip = ""
    hits.send(host.client, [hits.at_window("pointer_move", hits.AWAY)], "leave Mutators")
    for _ in range(len(listed(host.client)) + 2):
        host.key(TAB)
        if listed(host.client).get(MUTATORS, {}).get("focused"):
            break
    else:
        raise Failure(f"Tab never focused Mutators. Hover tip: {tip!r}")
    host.key(ENTER)
    host.until("mutator picker", lambda _: "oa.mutators.cancel" in listed(host.client))
    hits.click_named(host.client, "oa.mutators.cancel")
    expect("Mutators tip", bool(tip), True)
    print("Tab and Enter opened Mutators. Hover tip:", tip, flush=True)


def retry_mutator(host, guest, registry, button):
    """Withhold the package file until the guest sees the retry question."""
    waiting = "oa.mutators.waiting"
    host.until("host waiting", lambda _: listed(host.client).get(waiting, {}).get("text"))
    expect("guest ready line", bool(listed(guest.client)["oa.get-mutators-ready"]["text"]), True)
    served = next(name for name in registry.state.fetched if name.endswith(".oamut"))
    package = registry.served / "v1" / "p" / served
    away = package.rename(package.with_suffix(".held"))
    try:
        hits.click_named(guest.client, button)
        guest.until("retry question", lambda _: "oa.prompt.retry" in listed(guest.client))
        controls = listed(guest.client)
        expect("cancel offered", controls["oa.prompt.cancel"]["enabled"], True)
        expect("reason for retry", bool(controls["oa.prompt.body"]["text"]), True)
        print("Guest offered Retry and Cancel. Retrying.", flush=True)
    finally:
        away.rename(package)
    hits.click_named(guest.client, "oa.prompt.retry")


def get(guest, button, names, manifest, host=None, registry=None):
    """Check the guest's actual offer, press it and wait for the release to be installed."""
    guest.until(button, lambda _: listed(guest.client).get(button, {}).get("enabled"), seconds=12)
    line = listed(guest.client)[button + "-text"]
    if not line["visible"] or not any(name.lower() in line["text"].lower() for name in names):
        raise Failure(f"{button} did not name {names}: {line}")
    expect(f"{manifest} already installed", manifest.exists(), False)
    if host:
        retry_mutator(host, guest, registry, button)
    else:
        hits.click_named(guest.client, button)
    guest.until(f"{button} progress", lambda _: listed(guest.client).get(button + "-progress", {}).get("visible"),
                seconds=10)
    # Beside the bar, a line in the room's narrowest strip holds a name and how much arrived.
    bar = listed(guest.client)[button + "-progress"]["rect"]
    if bar[2] > NARROWEST_STRIP // 3:
        raise Failure(f"{button}'s bar leaves its line too little room: {bar}")
    guest.until(f"{button} finished", lambda _: manifest.is_file() and button not in listed(guest.client))
    guest.until("guest in the room", lambda _: MUTATORS in listed(guest.client))
    print(button, line["text"], "showed progress and installed", manifest.name, flush=True)


def install_from_file(installed, folder):
    """Give the guest the host's release as a player who opened the file has it: with no registry."""
    shutil.copytree(installed, folder)
    record = folder / ".oa-origin.yaml"
    lines = record.read_text(encoding="utf-8").replace("origin: catalogue", "origin: file").splitlines()
    kept = [line for line in lines if not line.startswith(("registry:", "catalogue-id:", "release:"))]
    # As the game writes it: a line feed ends each line on Windows too.
    record.write_text("".join(line + "\n" for line in kept), encoding="utf-8", newline="\n")


def ready_with_file(host, guest):
    """The host picks the pack's map, and the guest, who has that release from a file, marks itself ready."""
    def told(count):
        guest.game.take_output()
        return sum("Kingdoms host loadout:" in line for line in guest.game.lines) >= count

    guest.until("host's first record", lambda _: told(1))
    host.click(140, 434)
    host.key(HOME)
    host.click(502, 411)
    guest.until("host's record with its pack", lambda _: told(2))
    expect("no offer", "oa.get-map" in listed(guest.client), False)
    guest.click(*lan.JOIN_BUTTONS[-1])

    def ready(_):
        guest.game.take_output()
        return any(line.startswith("Kingdoms room ") and f"@{MAPS} players" in line for line in guest.game.lines)

    guest.until("guest ready on a pack from a file", ready, seconds=20)
    print("A guest with the host's release from a file was ready.", flush=True)


def wait_for_agreement(host):
    """Wait until the host has the guest's answer to its list."""
    def agreed(_):
        host.game.take_output()
        return "Kingdoms guest loadout agrees" in host.game.lines

    host.until("guest agreement", agreed)


def check(game, root, user, registry, size, pair, case):
    """Play each case in a fresh room, so an early departure cannot hide another fault."""
    folder = root / size / case
    if case == "stock":
        command = [game, "--game", "kingdoms", "--skip-intro", "--mute", "--resolution", size]
        problem, paths = map_package(command, folder, pair)
        if problem:
            lan.fail(problem, paths)
        print("The guest named the missing map and took the file from its host.", flush=True)
        return

    def homes_for(user):
        return {key: value for key, value in environment(user.parent).items()
                if key in ("HOME", "CFFIXED_USER_HOME", "XDG_DATA_HOME", "XDG_CONFIG_HOME")}

    addresses = lan.addresses(pair)
    with ExitStack() as cleanup:
        options = ("--mutator", MUTATOR) if case == "mutator" else ()
        host = room_player(cleanup, game, folder / "host", user, size, "host", addresses, *options,
                           homes=homes_for(user))
        host.until("host room", lambda _: MUTATORS in listed(host.client))
        # The 4:3 room is centred between the window's side bars.
        rect = [0, 0, 640, 480] if size == "640x480" else [240, 0, 1440, 1080]
        expect("host picture", host.client.canvas["rect"], rect)
        if case == "keys":
            room_button(host)
            return

        shelf = Shelf(game, folder / "library", None)
        if case == "file":
            install_from_file(user / "Maps" / MAPS, shelf.user / "Maps" / MAPS)
        else:
            registry.add_to(shelf.user)
            shelf.walk("guest catalogue", BOOKS, REFRESH)
        guest = room_player(cleanup, game, folder / "guest", shelf.user, size, "guest", addresses,
                            "--data-dir", str(shelf.data), homes=homes_for(shelf.user))
        try:
            if case == "map":
                guest.until("guest room", lambda _: MUTATORS in listed(guest.client))
                host.click(140, 434)
                host.key(HOME)
                host.click(502, 411)
                get(guest, "oa.get-map", (MAPS, "Glen", "Ridge Isles"), shelf.user / "Maps" / MAPS / "oamap.yaml")
            elif case == "file":
                guest.until("guest room", lambda _: MUTATORS in listed(guest.client))
                ready_with_file(host, guest)
            else:
                get(guest, "oa.get-mutators", (MUTATOR, MUTATOR_TITLE),
                    shelf.user / "Mutators" / MUTATOR / "oamut.yaml", host, registry)
                wait_for_agreement(host)
                host.until("waiting line gone", lambda _: "oa.mutators.waiting" not in listed(host.client))
            expect("guest picture", guest.client.canvas["rect"], rect)
        except Failure:
            for player in (host, guest):
                player.game.take_output()
                print({k: c["text"] for k, c in listed(player.client).items() if k.startswith("oa.")}, flush=True)
                useful = [line for line in player.game.lines if " frame " not in line]
                print("\n".join(useful[-22:]), flush=True)
            raise


def guest_update(game, root, installed, registry, release, command):
    """Update a personal choice in another player's room, then play it without choosing again."""
    folder = root / ("command" if command else "picker")
    shelf = Shelf(game, folder / "guest", None)
    registry.add_to(shelf.user)
    host_user = root / "packages"
    other = "wide-range"
    for source in (installed, host_user / "Mutators" / other):
        shutil.copytree(source, shelf.user / "Mutators" / source.name)
    addresses = lan.addresses(11 if command else 10)
    options = ("--mutator", MUTATOR) if command else ()
    with ExitStack() as cleanup:
        host = room_player(cleanup, game, folder / "host", host_user, "1280x960", "host", addresses,
                           "--mutator", other)
        host.until("host room", lambda _: MUTATORS in listed(host.client))
        run = cleanup.enter_context(OneRun(shelf, *options, addresses=addresses))
        run.connect()
        guest = run.player
        if not command:
            guest.press("PlayComputer")
            guest.reach("battlemenusingle")
            run.press("mutators", f"mutators.row.{MUTATOR}.switch.on", "mutators.use")
            guest.press("Previous")
            guest.reach("mainmenu1", [])

        opponent, update, join, _ = lan.JOIN_BUTTONS
        guest.click(*opponent)
        guest.reach("selectgame")
        guest.click(*update)
        guest.reach("selectgame")
        guest.client.ask("input", events=lan.type_keys("\tguest"))
        guest.click(*join)
        guest.reach("battlemenumulti")
        wait_for_agreement(host)
        run.update_mutator("room")
        guest.reach("battlemenumulti")
        run.press("mutators")
        run.ready("mutators.done")
        controls = listed(run.client)
        for name in (MUTATOR, other):
            switch = controls[f"oa.mutators.row.{name}.switch.on"]
            expect(f"guest sees {name}", (switch["checked"], switch["enabled"]), (name == other, False))
        run.press("mutators.done")
        guest.click(77, 435)
        guest.reach("selectgame")
        guest.key(ESCAPE)
        guest.reach("mainmenu1", [])
        guest.press("PlayComputer")
        guest.reach("battlemenusingle")
        guest.press("Play")
        guest.reach("battle")
        run.game.take_output()
        played = [(int(reach), item["id"], item["version"], item["sha256"])
                  for reach, loadout in MATCH.findall("\n".join(run.game.lines))
                  for item in json.loads(loadout)["mutators"]]
        print(folder.name, "room kept", other, "next skirmish", played, flush=True)
        expect("guest's next skirmish", played, [(UPDATED_RANGE, MUTATOR, release["version"], release["sha256"])])
        run.quit()


def host_update(game, root, installed, registry):
    """A host updates the mutator its command line named, and the guest hears of the new release."""
    folder = root / "host-update"
    shelf = Shelf(game, folder / "host", None)
    registry.add_to(shelf.user)
    guest_user = folder / "guest" / "user"
    for user in (shelf.user, guest_user):
        shutil.copytree(installed, user / "Mutators" / MUTATOR)
    addresses = lan.addresses(12)
    with ExitStack() as cleanup:
        run = cleanup.enter_context(OneRun(shelf, "--mutator", MUTATOR, addresses=(addresses[0],) * 2))
        run.connect()
        opponent, host_game, _ = lan.HOST_BUTTONS
        run.player.click(*opponent)
        run.player.reach("selectgame")
        run.player.click(*host_game)
        run.player.reach("hostgame")
        run.client.ask("input", events=lan.type_keys("\t\thost\tmatch\r"))
        run.player.reach("battlemenumulti")
        guest = room_player(cleanup, game, folder / "guest", guest_user, "1280x960", "guest", addresses)
        wait_for_agreement(run.player)
        run.update_mutator("room")

        def told(_):
            guest.game.take_output()
            return f"This machine has another release of the host's mutator {MUTATOR}." in guest.game.lines

        guest.until("the host's new release", told, seconds=20)
        print("The host's update reached its guest.", flush=True)


def main(tool, game, root):
    """Install both releases on the host only and use isolated guest folders."""
    mutator = next(package for package in room_packages(root / "packages") if package[1] == "oamut")
    with closing(packs.PackRegistry(tool, root / "registry", others=(mutator,))) as registry:
        publish(registry, map_source(tool, root), 1)
        host = Shelf(game, root / "host", None)
        registry.add_to(host.user)
        for kind, package in (("mutators", MUTATOR), ("maps", MAPS)):
            host.walk(f"installed {package}", BOOKS, REFRESH, f"library.tab.{kind}",
                      f"library.row.{packs.REGISTRY}.{package}", GET)
            expect(f"host installed {package}", (host.user / kind.capitalize() / package).is_dir(), True)
        failures = []
        cases = ["keys", "map", "file", "mutator"]
        if sys.platform != "win32":  # The stock transfer check uses symbolic links.
            cases.append("stock")
        for index, size in enumerate(("640x480", "1920x1080")):
            for pair, case in enumerate(cases, len(cases) * index):
                print(size, case, flush=True)
                try:
                    check(game, root, host.user, registry, size, pair, case)
                except Failure as error:
                    failures.append(f"{size} {case}: {error}")
                    print(failures[-1], flush=True)
        script = mutator[0] / "mutator.lua"
        rules = script.read_text(encoding="utf-8")
        script.write_text(rules.replace(f"range = {MUTATOR_RANGE}", f"range = {UPDATED_RANGE}"), encoding="utf-8")
        release = publish_update(registry, MUTATOR)
        for command in (False, True):
            try:
                guest_update(game, root, host.user / "Mutators" / MUTATOR, registry, release, command)
            except Failure as error:
                failures.append(f"guest update {'command' if command else 'picker'}: {error}")
                print(failures[-1], flush=True)
        try:
            host_update(game, root, host.user / "Mutators" / MUTATOR, registry)
        except Failure as error:
            failures.append(f"host update: {error}")
            print(failures[-1], flush=True)
        if failures:
            sys.exit("\n".join(failures))


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-room-missing-") as scratch:
        main(*sys.argv[1:], Path(scratch))
