#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check --mutator on a headless skirmish.

The game plays two commanders. With no mutator their health is neither 4000
nor 1234 nor 2000. ridge-tough sets both to 4000, and ridge-tough:health=2000
sets both to 2000, the number the option writes (1234 is not on that
option's step). ridge-tough then ridge-tougher leaves 5000, and the reverse
order leaves 4000. A missing id, an option the package does not have, a
mutator listed twice, a prerequisite that is not above it and two mutators
that conflict end with status 2, one refusal line and no match.
ridge-commander-boom ends with a non-zero status, a line naming the mutator
and its error, and no match. ridge-warp, whose hack is refused, above
ridge-commander-boom also ends with no match, and the start failure names
ridge-commander-boom, not ridge-warp. --no-mutators plays the stock health and
logs the refusal once. A match with mutators leaves no crash record and
writes no remembered set. A record planted beside the preferences is
logged once and deleted. A campaign start that the mutators refuse names
ridge-commander-boom and leaves no crash record. ridge-commander-copy, whose
manifest names no clash mode, clones CORCOM onto ARMCOM: with
mutators.clash-default=add in the preferences the copy takes a private name,
one note names the rename and both commanders keep their stock health; without
the key the copy replaces ARMCOM, whose commander then holds 4321, and no
rename is noted. ridge-roll sets both commanders' health from its random
draw. With ridge-aside, whose hack is refused, the start runs again from
ridge-roll alone: the commanders' health matches a skirmish of ridge-roll
by itself. A network game hosted with both records ridge-roll alone, the
host's commander holds that same health, and strict playback of the
recording rebuilds the recorded unit definitions. A list that applied in
full is not run again.
"""
from pathlib import Path
import re
import shutil
import tempfile
import time

import native_check
import native_offline
from native_offline import Failure
from native_recording import recording_sectors
from native_room import ADDRESS, clients_of, free_port, Game, start_match

PREPARED = "Offline match world prepared"
START_FAILED = "Skirmish start failed: "
UNIT_LINE = re.compile(r"^tick=(\d+) slot=\d+ type=\d+ owner=(\d+) .* health=(-?\d+)")
RUN_TIMEOUT = 300
# The preference that sets the clash mode a mutator's manifest leaves unset.
CLASH_DEFAULT = "mutators.clash-default"
# The health ridge-commander-copy gives its copy of CORCOM.
COPY_HEALTH = 4321
RENAMED_NOTE = "ridge-commander-copy renamed ARMCOM to ARMCOM_2"
REPLACED_NOTE = "ridge-commander-copy replaced ARMCOM from the game on "
# Canonical loadout text for ridge-tough 1.0. The crash record stores this
# text; the next start names the id and the version and does not resolve it.
TOUGH_LOADOUT = (
    '{"mutators":[{"clashes":"replace","folder":false,"id":"ridge-tough","options":{},'
    '"sha256":"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",'
    '"version":"1.0"}],"oaloadout":1}'
)
# Logged when a start or a room runs the pipeline again from the applied list.
RESEED = "mutators: seeded again from the mutators that applied, because "
# ridge-roll draws this into both commanders' health. ridge-aside's hack is
# refused, so it fails alone and the seed is ridge-roll's.
ROLL_ID = "ridge-roll"
ASIDE_ID = "ridge-aside"
ROLL_SHA = "a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90"
ASIDE_SHA = "b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90a1"
MUTATORS_SECTOR = 0x4F414D31
# Playback's unit table when every recorded definition is here and no other.
SAME_UNIT_TABLE = re.compile(
    r"^demo unit table: (\d+) recorded, \1 matched, 0 missing, 0 extra here$"
)
# Seconds a hosted game may take to reach a line, or to end.
ROOM_TIMEOUT = 120
ROLL_LUA = """-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

function mutate(ctx)
  return {
    units = function(units, ctx)
      units:where { commander = true }:set { maxdamage = 1000 + math.random(1, 5000) }
    end
  }
end
"""
# min 15 and max 5 break the profile's min <= max rule, so the hack is refused
# and the mutator fails alone.
ASIDE_LUA = """-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

function mutate(ctx)
  return { hacks = { ["console.game-speed-range"] = { min = 15, max = 5 } } }
end
"""


def run(native, game_dir, workdir, name, mutators, extra=()):
    """Runs one headless start. Returns the status and the output lines."""
    units = workdir / f"{name}.units"
    chosen = [word for value in mutators for word in ("--mutator", value)]
    result = native_check.play(
        native, game_dir, workdir, name, "--headless-check", "--match-ticks", 2, "--seed", 1,
        "--trace-digest", workdir / f"{name}.trace", "--trace-units", units, *extra, *chosen,
        status=None, timeout=RUN_TIMEOUT)
    return result.returncode, native_check.printed(result).splitlines(), units


def commanders(units_path, lines):
    """The two commanders' health at the earliest traced tick."""
    if not units_path.is_file():
        raise Failure("the units trace was not written")
    text = units_path.read_text(encoding="utf-8", errors="replace")
    found = []
    earliest = None
    for line in text.splitlines():
        match = UNIT_LINE.match(line)
        if match is None:
            continue
        tick = int(match.group(1))
        if earliest is None or tick < earliest:
            earliest = tick
            found = [(int(match.group(2)), int(match.group(3)))]
        elif tick == earliest:
            found.append((int(match.group(2)), int(match.group(3))))
    if len(found) != 2:
        print("\n".join(lines))
        raise Failure(f"the first tick has {len(found)} units, not two commanders")
    owners = {owner for owner, _health in found}
    if len(owners) != 2:
        raise Failure("the two commanders do not belong to two players")
    health = sorted(health for _owner, health in found)
    return health[0], health[1]


def host_commander(units_path, lines):
    """The host's commander's health at the earliest tick it is traced.

    The host is player 0. The other player's commander reaches the host some
    ticks later, as a remote unit whose health the host does not keep.
    """
    if not units_path.is_file():
        raise Failure("the units trace was not written")
    text = units_path.read_text(encoding="utf-8", errors="replace")
    found = []
    earliest = None
    for line in text.splitlines():
        match = UNIT_LINE.match(line)
        if match is None or int(match.group(2)) != 0:
            continue
        tick = int(match.group(1))
        if earliest is None or tick < earliest:
            earliest = tick
            found = [int(match.group(3))]
        elif tick == earliest:
            found.append(int(match.group(3)))
    if len(found) != 1:
        print("\n".join(lines))
        raise Failure(
            f"the host has {len(found)} units at its first tick, not its commander"
        )
    return found[0]


def expect_health(native, game_dir, workdir, name, mutators, health):
    """A skirmish whose two commanders hold one health."""
    status, lines, units = run(native, game_dir, workdir, name, mutators)
    if status != 0:
        print("\n".join(lines))
        raise Failure(f"{name} exited with {status}")
    if not any(PREPARED in line for line in lines):
        print("\n".join(lines))
        raise Failure(f"{name} prepared no match")
    if any(RESEED in line for line in lines):
        print("\n".join(lines))
        raise Failure(f"{name} seeded again when every mutator applied")
    first, second = commanders(units, lines)
    if first != health or second != health:
        raise Failure(f"{name} left the commanders at {first} and {second}, not {health}")


def expect_stock(native, game_dir, workdir):
    """A skirmish with no mutator, at the commanders' own health."""
    status, lines, units = run(native, game_dir, workdir, "stock", [])
    if status != 0:
        print("\n".join(lines))
        raise Failure(f"the stock skirmish exited with {status}")
    if not any(PREPARED in line for line in lines):
        print("\n".join(lines))
        raise Failure("the stock skirmish prepared no match")
    if any("mutators:" in line for line in lines):
        print("\n".join(lines))
        raise Failure("a skirmish with no mutator logged mutators")
    first, second = commanders(units, lines)
    for health in (first, second):
        if health in (4000, 1234, 2000):
            raise Failure(f"the stock commanders hold {health}")
    return first, second


def separate(workdir, name):
    """A folder of one run, so its crash record is not another run's."""
    folder = workdir / name
    folder.mkdir()
    return folder


def assert_no_sentinel(folder):
    """The crash record is not left beside this run's preferences."""
    sentinel = folder / "mutators-sentinel.conf"
    if sentinel.exists():
        raise Failure(f"{sentinel} was left")


def expect_no_mutators(native, game_dir, workdir, package, health):
    """--no-mutators plays the stock health and leaves no crash record."""
    folder = separate(workdir, "no-mutators")
    status, lines, units = run(
        native, game_dir, folder, "run", [package], extra=("--no-mutators",)
    )
    if status != 0:
        print("\n".join(lines))
        raise Failure(f"--no-mutators exited with {status}")
    if not any(PREPARED in line for line in lines):
        print("\n".join(lines))
        raise Failure("--no-mutators prepared no match")
    first, second = commanders(units, lines)
    if (first, second) != health:
        raise Failure(
            f"--no-mutators left the commanders at {first} and {second}, not {health[0]} and {health[1]}"
        )
    said = [line for line in lines if "--no-mutators refused" in line]
    if len(said) != 1:
        print("\n".join(lines))
        raise Failure(f"--no-mutators reported the refusal {len(said)} times, not once")
    assert_no_sentinel(folder)


def expect_no_remembered_set(folder, name):
    """A match with mutators left no crash record and wrote no remembered set."""
    assert_no_sentinel(folder)
    preferences = folder / f"{name}.conf"
    if not preferences.is_file():
        return
    text = preferences.read_text(encoding="utf-8", errors="replace")
    if "open-annihilation.mutators." in text:
        raise Failure(f"{preferences.name} holds a remembered set")


def expect_planted_record(native, game_dir, workdir):
    """A record planted before a stock run is logged once and deleted."""
    folder = separate(workdir, "planted")
    sentinel = folder / "mutators-sentinel.conf"
    sentinel.write_text(
        native_offline.preferences_of(("mutators", TOUGH_LOADOUT), ("setup", "none")),
        encoding="utf-8",
    )
    status, lines, _units = run(native, game_dir, folder, "run", [])
    if status != 0:
        print("\n".join(lines))
        raise Failure(f"the planted record's run exited with {status}")
    phrase = "the last game ended in a crash with ridge-tough 1.0"
    said = [line for line in lines if phrase in line]
    if len(said) != 1:
        print("\n".join(lines))
        raise Failure(f"the planted record was reported {len(said)} times, not once")
    assert_no_sentinel(folder)


def expect_clash_default(native, game_dir, workdir, package, stock):
    """The preference sets the clash mode of a mutator whose manifest names none.

    With mutators.clash-default=add the clone onto ARMCOM takes a private
    name and both commanders keep stock; with no key it replaces ARMCOM.
    """
    for mode in ("add", None):
        name = "clash-" + (mode or "unset")
        folder = separate(workdir, name)
        if mode is not None:
            (folder / "run.conf").write_text(
                native_offline.preferences_text((CLASH_DEFAULT, mode)),
                encoding="utf-8",
            )
        status, lines, units = run(native, game_dir, folder, "run", [str(package)])
        if status != 0:
            print("\n".join(lines))
            raise Failure(f"{name} exited with {status}")
        renamed = [line for line in lines if RENAMED_NOTE in line]
        replaced = [line for line in lines if REPLACED_NOTE in line]
        health = commanders(units, lines)
        if mode == "add":
            if len(renamed) != 1 or replaced:
                print("\n".join(lines))
                raise Failure(f"{name} did not keep the copy beside ARMCOM")
            if health != stock:
                raise Failure(f"{name} left the commanders at {health}, not {stock}")
        else:
            if renamed or len(replaced) != 1:
                print("\n".join(lines))
                raise Failure(f"{name} did not put the copy in place of ARMCOM")
            if COPY_HEALTH not in health:
                raise Failure(
                    f"{name} left the commanders at {health}, neither at {COPY_HEALTH}"
                )
        assert_no_sentinel(folder)


def expect_campaign_refusal(native, game_dir, workdir, package):
    """A campaign start the mutators refuse names that mutator and leaves no record."""
    mutator_id = "ridge-commander-boom"
    folder = separate(workdir, "campaign-boom")
    status, lines, _units = run(
        native,
        game_dir,
        folder,
        "run",
        [str(package / mutator_id)],
        extra=("--campaign", "Arm Campaign", "--mission", "1"),
    )
    if status == 0:
        print("\n".join(lines))
        raise Failure("the campaign refusal exited with status 0")
    named = False
    for line in lines:
        at = line.find(mutator_id)
        if at >= 0 and "boom" in line[at + len(mutator_id):]:
            named = True
    if not named:
        print("\n".join(lines))
        raise Failure(f"the campaign refusal did not name {mutator_id}")
    assert_no_sentinel(folder)


def expect_refused(native, game_dir, workdir, name, mutators, phrase, status_code):
    """A start that is refused and prepares no match."""
    status, lines, _units = run(native, game_dir, workdir, name, mutators)
    if status != status_code:
        print("\n".join(lines))
        raise Failure(f"{name} exited with {status}, not {status_code}")
    if any(PREPARED in line for line in lines):
        print("\n".join(lines))
        raise Failure(f"{name} prepared a match")
    said = [line for line in lines if phrase in line]
    if len(said) != 1:
        print("\n".join(lines))
        raise Failure(f"{name} reported the refusal {len(said)} times, not once")


def expect_boom(native, game_dir, workdir, package):
    """A mutator whose script stops after a write, with no match prepared."""
    mutator_id = "ridge-commander-boom"
    status, lines, _units = run(native, game_dir, workdir, "boom", [str(package / mutator_id)])
    if status == 0:
        print("\n".join(lines))
        raise Failure(f"{mutator_id} exited with status 0")
    if any(PREPARED in line for line in lines):
        print("\n".join(lines))
        raise Failure(f"{mutator_id} prepared a match")
    named = False
    for line in lines:
        at = line.find(mutator_id)
        if at >= 0 and "boom" in line[at + len(mutator_id):]:
            named = True
    if not named:
        print("\n".join(lines))
        raise Failure(f"{mutator_id} was not named with its error")


def package_text(package_id, layer):
    """A one-layer manifest."""
    return (
        "oamut: 1\n"
        f"id: {package_id}\n"
        f'name: "{package_id}"\n'
        'version: "1.0"\n'
        "author:\n"
        '  name: "Ridge Maker"\n'
        'tags: ["gameplay"]\n'
        'works-with: ["*"]\n'
        f'layers: ["{layer}"]\n'
    )


def install_seed_packages(user):
    """Installs ridge-roll and ridge-aside, each with an origin record."""
    specs = (
        (ROLL_ID, "units", ROLL_LUA, ROLL_SHA),
        (ASIDE_ID, "hacks", ASIDE_LUA, ASIDE_SHA),
    )
    for package_id, layer, lua, sha in specs:
        folder = user / "Mutators" / package_id
        folder.mkdir(parents=True)
        (folder / "oamut.yaml").write_text(package_text(package_id, layer), encoding="utf-8")
        (folder / "mutator.lua").write_text(lua, encoding="utf-8")
        (folder / ".oa-origin.yaml").write_text(
            "oa-origin: 1\norigin: file\n"
            f'sha256: "{sha}"\n'
            'installed: "2026-10-22"\n',
            encoding="utf-8",
        )


def reseed_lines(lines):
    """The lines that say the pipeline ran again."""
    return [line for line in lines if RESEED in line]


def expect_seeded_skirmish(native, game_dir, workdir, user):
    """A failing companion leaves the health of the mutator that applied.

    The start logs one reseed line naming the companion. A skirmish of the
    applied mutator alone logs none, and both commanders hold the same health.
    """
    folder = separate(workdir, "with-aside")
    status, lines, units = run(
        native, game_dir, folder, "run", [ROLL_ID, ASIDE_ID],
        extra=("--user-folder", str(user)),
    )
    if status != 0:
        print("\n".join(lines))
        raise Failure(f"the companion skirmish exited with {status}")
    seeded = reseed_lines(lines)
    if len(seeded) != 1 or ASIDE_ID not in seeded[0] or ROLL_ID in seeded[0]:
        print("\n".join(lines))
        raise Failure(f"the companion skirmish seeded again {len(seeded)} times")
    playing = [line for line in lines if "mutators in play:" in line]
    if len(playing) != 1 or ROLL_ID not in playing[0] or ASIDE_ID in playing[0]:
        print("\n".join(lines))
        raise Failure("the companion skirmish did not play ridge-roll alone")
    health = commanders(units, lines)
    if health[0] != health[1]:
        raise Failure(f"the companion skirmish left the commanders at {health}")
    alone = separate(workdir, "roll-alone")
    status, lines, units = run(
        native, game_dir, alone, "run", [ROLL_ID], extra=("--user-folder", str(user)),
    )
    if status != 0:
        print("\n".join(lines))
        raise Failure(f"ridge-roll alone exited with {status}")
    if reseed_lines(lines):
        print("\n".join(lines))
        raise Failure("ridge-roll alone seeded again")
    if commanders(units, lines) != health:
        raise Failure(
            f"ridge-roll alone left {commanders(units, lines)}, not {health}"
        )
    return health


def expect_seeded_replay(native, game_dir, workdir):
    """A recording made with a failing companion replays the layer its match played."""
    user = workdir / "seed-user"
    install_seed_packages(user)
    health = expect_seeded_skirmish(native, game_dir, workdir, user)
    joiner_user = workdir / "seed-joiner-user"
    shutil.copytree(user, joiner_user)
    recorded = workdir / "seeded.tad"
    units = workdir / "seeded.units"
    port = free_port()
    with native_check.stopped_at_end() as games:
        host = Game(
            native, game_dir, workdir, "seed-host",
            ["--dplay-port", str(port), "--host", "--player-name", "Hoster",
             "--game-name", "Seeded Room", "--mutator", ROLL_ID, "--mutator", ASIDE_ID,
             "--net-record", str(recorded), "--trace-digest", str(workdir / "seeded.trace"),
             "--trace-units", str(units)],
            user_folder=user,
        )
        games.append(host)
        host.wait_for('multiplayer: in the battle room of "Seeded Room" as Hoster')
        visitor = Game(
            native, game_dir, workdir, "seed-joiner",
            ["--dplay-port", str(port), "--join", ADDRESS, "--player-name", "Visitor"],
            user_folder=joiner_user,
        )
        games.append(visitor)
        visitor.wait_for('multiplayer: in the battle room of "Seeded Room" as Visitor')
        host.wait_for("multiplayer: mutators allow START")
        with clients_of(host, visitor) as (host_client, guest_client):
            start_match(host_client, guest_client)
            # The recording is written when the host leaves, so the line that
            # names the file comes after quit. The units trace is flushed each
            # tick once the match is running.
            deadline = time.monotonic() + ROOM_TIMEOUT
            while time.monotonic() < deadline:
                host.drain()
                visitor.drain()
                screen = host_client.request("screen")
                if screen.get("screen") == "main_menu":
                    raise Failure("the host returned to the menu before a tick")
                if (screen.get("tick") or 0) >= 1 and units.is_file():
                    break
                time.sleep(0.2)
            else:
                raise Failure("the recorded match did not reach a tick")
            host_client.request("quit")
            guest_client.request("quit")
        host.wait_end()
        visitor.wait_end()
        if not any("multiplayer: recorded the game to " in line for line in host.lines):
            raise Failure("the host did not record the game")
    match_health = host_commander(units, host.lines)
    if match_health != health[0]:
        raise Failure(
            f"the recorded match left the host's commander at {match_health}, "
            f"not the skirmish's {health[0]}"
        )
    sectors = recording_sectors(recorded.read_bytes(), recorded.name)
    loadouts = [body for kind, body in sectors if kind == MUTATORS_SECTOR]
    if len(loadouts) != 1:
        raise Failure(f"the recording holds {len(loadouts)} mutator sectors, not one")
    text = loadouts[0].split(b"\x00", 1)[0].decode("utf-8", errors="replace")
    if f'"id":"{ROLL_ID}"' not in text or ASIDE_ID in text:
        raise Failure(f"the recording kept {text}")
    played = separate(workdir, "replay")
    status, lines, _units = run(
        native, game_dir, played, "run", [],
        extra=("--user-folder", str(user), "--play-demo", str(recorded),
               "--demo-unit-table", "strict"),
    )
    if status != 0:
        print("\n".join(lines))
        raise Failure(f"the replay exited with {status}")
    if reseed_lines(lines):
        print("\n".join(lines))
        raise Failure("the replay seeded again")
    if not any(line == "demo mutators: 1 applied" for line in lines):
        print("\n".join(lines))
        raise Failure("the replay did not apply one mutator")
    # Playback's units are remote, so its units trace shows no health. The
    # unit table keys each definition by its FBI bytes, so a layer that drew
    # another health would leave the commanders missing here.
    if not any(SAME_UNIT_TABLE.match(line) for line in lines):
        print("\n".join(lines))
        raise Failure("the replay did not rebuild the recording's unit definitions")


def expect_stopper_named(native, game_dir, workdir, package):
    """A refused hack above a hook error: the start failure names the hook."""
    stopper = "ridge-commander-boom"
    mutators = [str(package / "ridge-warp"), str(package / stopper)]
    status, lines, _units = run(native, game_dir, workdir, "warp-boom", mutators)
    if status == 0:
        print("\n".join(lines))
        raise Failure("ridge-warp above ridge-commander-boom exited with status 0")
    if any(PREPARED in line for line in lines):
        print("\n".join(lines))
        raise Failure("ridge-warp above ridge-commander-boom prepared a match")
    failed = [line for line in lines if START_FAILED in line]
    if len(failed) != 1 or f"({stopper}): hooks: " not in failed[0] or "ridge-warp" in failed[0]:
        print("\n".join(lines))
        raise Failure(f"the start failure did not name {stopper} alone")


def main():
    args = native_check.arguments(
        __doc__,
        packages={"type": Path, "required": True, "help": "tests/data/mutators/packages"})
    native = args.native
    game_dir = args.game_dir
    packages = args.packages
    tough = str(packages / "ridge-tough")
    tougher = str(packages / "ridge-tougher")
    with tempfile.TemporaryDirectory(prefix="native-mutators-", dir=args.scratch_root) as scratch:
        workdir = Path(scratch)
        health = expect_stock(native, game_dir, workdir)
        expect_health(native, game_dir, workdir, "tough", [tough], 4000)
        expect_no_remembered_set(workdir, "tough")
        expect_health(native, game_dir, workdir, "option", [tough + ":health=2000"], 2000)
        expect_health(native, game_dir, workdir, "order", [tough, tougher], 5000)
        expect_health(native, game_dir, workdir, "reverse", [tougher, tough], 4000)
        expect_refused(
            native,
            game_dir,
            workdir,
            "missing",
            ["ridge-nothere"],
            "is not an installed mutator",
            2,
        )
        expect_refused(
            native,
            game_dir,
            workdir,
            "speed",
            [tough + ":speed=2"],
            "has no option speed",
            2,
        )
        expect_refused(
            native,
            game_dir,
            workdir,
            "twice",
            [tough, tough],
            "is listed twice",
            2,
        )
        expect_refused(
            native,
            game_dir,
            workdir,
            "needs",
            [str(packages / "ridge-needs-swift")],
            "needs ridge-swift >= 1.0 above it",
            2,
        )
        expect_refused(
            native,
            game_dir,
            workdir,
            "conflict",
            [str(packages / "ridge-swift"), str(packages / "ridge-against-swift")],
            "conflicts with ridge-swift",
            2,
        )
        expect_boom(native, game_dir, workdir, packages)
        expect_stopper_named(native, game_dir, workdir, packages)
        expect_no_mutators(native, game_dir, workdir, tough, health)
        expect_planted_record(native, game_dir, workdir)
        expect_campaign_refusal(native, game_dir, workdir, packages)
        expect_clash_default(
            native, game_dir, workdir, packages / "ridge-commander-copy", health
        )
        expect_seeded_replay(native, game_dir, workdir)
    print("mutators command line check passed")


if __name__ == "__main__":
    native_check.run(main, "mutators command line check")
