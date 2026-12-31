#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Two Kingdoms engines on one machine agree on what they play before a match.

Each case runs a host and a guest through the connection screen and the
battle room, as two players would. The two use addresses of their own where
the system allows it, so another game on the machine cannot enter the room:

- matching installations start and compare the same digest of their loaded
  unit and weapon data;
- a host and a guest who each have a unit that the other lacks play without the
  two units, the loading screen names the player whose list it waits for, and
  the recordings of that match play on a machine with neither unit, while one
  player's half of a recording is refused on every machine, in the Library in
  the player's language;
- in such a match, a guest is refused whose definition differs for a feature
  that only the map's mission text places;
- a guest whose mod folder changes one unit value is refused with the
  sentence that names the difference, and neither match runs;
- a guest whose mod folder changes one script, one model, one feature
  definition or one menu file is refused with the sentence that names
  that kind, and neither match runs;
- the host's mutator reaches a guest that has the package installed but was
  not told to play it, and the guest's match plays it;
- a guest without that package is refused in the battle room, naming it;
- units that a mutator sets loose have a seat in the room, and both players come
  back to the room after a battle with them;
- a host who switches that mutator on, off and on again with the guest already in
  the room gives the units their seat, takes it back and gives it again.
"""

import os
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
from check_native_mod_unit import changed_unit_mod, extract
import kingdoms_lan
from check_native_pickers import FIRST_OFF, FIRST_ON, MUTATORS_BUTTON, USE_MUTATORS
from check_native_library_actions import (
    LIBRARY, hits, listed, open_library, player_session, select_row, select_tab,
)

TICKS = "30"

SCRIPT = """function mutate(ctx)
  return {
    units = function(units, ctx)
      ctx.kingdoms:weapon("ARAKING", 1).range = 40
      ctx.kingdoms:menu("ARAKING", "ARAWALL", 4)
    end
  }
end
"""

MANIFEST = """oamut: 1
id: keep-range
name: "Keep Range"
version: "1.0"
author:
  name: "Keep"
tags: ["gameplay"]
works-with: ["*"]
layers: ["units", "menus"]
"""

LOOSE_SCRIPT = """function mutate(ctx)
  return { units = function(units, ctx) ctx.kingdoms:wild("MONBOAR", 3) end }
end
"""

LOOSE_TICKS = "60"  # past the tick the units appear on

DIGEST = re.compile(r"^Kingdoms agreed unit data ([0-9a-f]{64})$", re.MULTILINE)
AGREED = re.compile(r"^Kingdoms agreed units (\d+) checksum", re.MULTILINE)
DIFFER = "The other player's unit and weapon data differ from this machine's"
SCRIPT_DIFFER = "The other player's scripts differ from this machine's"
MODEL_DIFFER = "The other player's models differ from this machine's"
FEATURE_DIFFER = "The other player's feature definitions differ from this machine's"
MENU_DIFFER = "The other player's menus differ from this machine's"
UNKNOWN_UNITS = (
    "The players had different unit files, and this recording does not say which units they all had."
)
UNKNOWN_UNITS_GERMAN = (
    "Die Spieler hatten verschiedene Einheitendateien, und diese Aufnahme sagt nicht, "
    "welche Einheiten alle hatten."
)
MAP = "maps/abnar's terrace.ota"  # the map the room opens with
CHUNK, RECEIVED = 16, 3  # a chunk's header bytes, and the kind that holds what a machine received
MISSING = "This machine does not have the host's mutator keep-range."
RANGE = "Mutators: ARAKING weapon 1 range 40"


def extracted(tool, game_dir, root, entry):
    """The bytes of one installed game file."""
    root.mkdir(exist_ok=True)
    stock = root / "stock-file"
    stock.unlink(missing_ok=True)
    extract(tool, game_dir, entry, stock)
    return stock.read_bytes()


def changed_file_mod(tool, game_dir, root, entry):
    """A mod folder with no profile whose one named file has an added byte.

    The added byte leaves what the game reads from the file unchanged, so
    only a room that compares the file itself can tell the machines apart.
    """
    stock = extracted(tool, game_dir, root, entry)
    target = root / "mod" / Path(entry)
    target.parent.mkdir(parents=True)
    target.write_bytes(stock + b"\n")
    return root / "mod"


def added_unit_mod(tool, game_dir, root, name):
    """A mod folder with one more Aramon unit, laid out as the add-on units are, and a line
    on the loading screen for the player waited for.

    The unit is the archer under another name, with files of its own, and the king
    can build it.
    """
    def renamed(data):
        return re.sub(rb"(?i)araarch", name.encode(), data)
    files = {
        f"units/{name}.fbi": renamed(extracted(tool, game_dir, root, "units/ARAARCH.fbi")),
        f"scripts/{name}.cob": extracted(tool, game_dir, root, "scripts/ARAARCH.cob"),
        f"objects3d/{name}.3do": extracted(tool, game_dir, root, "objects3d/araarch.3do"),
        f"features/corpses/{name}_dead.tdf":
            f"[{name}_dead] {{ world=All Worlds; object={name}; footprintx=1; footprintz=1; }}".encode(),
        f"canbuild/araking/{name}.tdf": b"[Menu] { Priority=6; }",
    }
    # The installed loading screen has no line for the player waited for. The map's line
    # takes its place here.
    screen = extracted(tool, game_dir, root, "guis/LoadScreen.gui")
    files["guis/LoadScreen.gui"] = screen.replace(b"7 LoadMap", b"11 Multiplayer", 1)
    for entry, data in files.items():
        target = root / "mod" / entry
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    return root / "mod"


def install_mutator(user, name="keep-range", script=SCRIPT, layers='"units", "menus"'):
    package = user / "Mutators" / name
    package.mkdir(parents=True)
    manifest = MANIFEST.replace("keep-range", name).replace('"units", "menus"', layers)
    (package / "oamut.yaml").write_text(manifest, encoding="utf-8")
    (package / "mutator.lua").write_text(script, encoding="utf-8")


def play(game, folder, host_extra=(), join_extra=(), prepare=None):
    """Run one host and one guest to their end; returns both logs.

    prepare gets the folder that holds a user folder for each, "host" and "join".
    """
    users = folder / "users"
    for role in ("host", "join"):
        (users / role).mkdir(parents=True)
    if prepare:
        prepare(users)
    extra = {"host": host_extra, "join": join_extra}
    command = [game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check"]
    with kingdoms_lan.fixed_games(
            command, folder,
            lambda _folder, role: ["--user-folder", str(users / role), "--seed", "7", "--match-ticks", TICKS,
                                   *extra[role]]) as (games, logs):
        # A refused guest and its host end with a failed status.
        for process in reversed(games):
            process.wait(timeout=300)
        return [kingdoms_lan.text_of(path) for path in logs]


def back_from_loose_units(game, folder, switches=()):
    """Both players return to the room after a battle with units no player owns.

    switches holds the picker's switches the host presses in the room, in turn; with
    none, the host starts with the mutator on.
    """
    # The room settles with the guest again after each change.
    presses = [step for switch in switches
               for step in (MUTATORS_BUTTON, [], switch, [], USE_MUTATORS, *[[]] * 60)]
    users = folder / "users"
    for role in ("host", "join"):
        install_mutator(users / role, "loose-boars", LOOSE_SCRIPT, '"units", "wild"')
    # A game that cannot draw the room again ends with a failed status, which play refuses.
    logs, _ = kingdoms_lan.play(
        [game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check"], folder,
        lambda _folder, role: ["--user-folder", str(users / role), "--seed", "7",
                               "--match-ticks", LOOSE_TICKS,
                               *(["--mutator", "loose-boars"] if role == "host" and not switches else [])],
        room=(presses, None), past_end=True)
    require(logs[0].count("Kingdoms wild units seat ") == (switches.count(FIRST_ON) or 1),
            "loose: the host did not give the units a seat each time", logs)
    require("Wild units: 3 placed" in logs[0], "loose: the host placed no units", logs)
    for text in logs:
        _, _, after = text.partition(f"Ticks run: {LOOSE_TICKS} of {LOOSE_TICKS}.")
        require(len(re.findall(r"^FINAL slot \d+ MONBOAR ", text, re.MULTILINE)) == 3,
                "loose: a match has not the three units", logs)
        require("Multiplayer screen battlemenumulti" in after,
                "loose: a player did not come back to the room", logs)


def watch(game, folder, recording, *extra):
    """Play a recording to the end of the match it holds; returns the log."""
    home = folder / "watch"
    home.mkdir(parents=True, exist_ok=True)
    result = subprocess.run(
        [game, "--game", "kingdoms", "--skip-intro", "--mute", "--headless-check",
         "--preferences-file", str(home / "prefs"), "--user-folder", str(home / "user"),
         "--play-demo", str(recording), "--match-ticks", TICKS, *extra],
        env=dict(os.environ, HOME=str(home), SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                 SDL_RENDER_DRIVER="software"),
        capture_output=True, text=True, timeout=300, check=False,
    )
    return result.stdout + result.stderr


def sent_alone(recording, target):
    """The recording with only what its machine sent, as one player's own log has it."""
    data = recording.read_bytes()
    at = struct.unpack_from("<H", data, 6)[0]
    kept = [data[:at]]
    while at < len(data):
        size = CHUNK + struct.unpack_from("<I", data, at + 12)[0]
        if data[at] != RECEIVED:
            kept.append(data[at:at + size])
        at += size
    target.write_bytes(b"".join(kept))
    return target


def library_note(game, folder, recording):
    """What the German Library says when its player asks to watch the only recording."""
    kept = folder / "user" / "Recordings" / "default"
    kept.mkdir(parents=True)
    (kept / recording.name).write_bytes(recording.read_bytes())
    with player_session(game, folder, folder / "user", "1920x1080", "kingdoms",
                        ["--language", "german"]) as player:
        open_library(player, "mouse")
        select_tab(player, "replays", "mouse")
        select_row(player, "mouse")
        hits.click_named(player.client, LIBRARY + "action.watch")
        return listed(player.client)[LIBRARY + "note"]["text"]


def place_feature(tool, game_dir, root, mod, entry, size):
    """Has the map's mission text place a feature that nothing else names, of this size."""
    text = extracted(tool, game_dir, root, entry)
    placed = b"[features] { [feature0] { Featurename=keepstone; XPos=20; ZPos=20; } }"
    changed, count = re.subn(rb"(?i)(\[Map Data\]\s*\{)", rb"\1" + placed, text, count=1)
    if count != 1:
        sys.exit(f"{entry} has no Map Data")
    for path, data in (
        (entry, changed),
        ("features/keepstone.tdf",
         f"[keepstone] {{ world=All Worlds; footprintx={size}; footprintz=1; }}".encode()),
    ):
        (mod / path).parent.mkdir(parents=True, exist_ok=True)
        (mod / path).write_bytes(data)


def require(condition, label, logs):
    if not condition:
        sys.exit(f"{label}\n--- host ---\n{logs[0]}\n--- join ---\n{logs[1]}")


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: check_native_room_agree.py OA-TOOL GAME")
    tool, game = sys.argv[1], sys.argv[2]
    game_dir = os.environ.get("OA_KINGDOMS_GAME_DIR")
    if not game_dir:
        sys.exit("OA_KINGDOMS_GAME_DIR is not set")
    with tempfile.TemporaryDirectory(prefix="oa-kingdoms-room-agree-") as scratch:
        root = Path(scratch)
        ran = f"Ticks run: {TICKS} of {TICKS}."

        logs = play(game, root / "match")
        for text in logs:
            require("Kingdoms peer runs Open Annihilation" in text, "match: no peer mark", logs)
            require(ran in text, "match: a match did not run", logs)
        digests = [DIGEST.findall(text) for text in logs]
        require(len(digests[0]) == 1 and digests[0] == digests[1], "match: digests differ", logs)
        print("kingdoms room match", digests[0][0])

        units = [int(count) for count in AGREED.findall(logs[0])]
        require(len(units) == 1 and all("Kingdoms leaves out" not in text for text in logs),
                "match: a unit was left out of equal lists", logs)

        # Each player has a unit that the other lacks. Both play without the two.
        mods = [added_unit_mod(tool, Path(game_dir), root / role, name)
                for role, name in (("more-host", "araextra"), ("more-guest", "aramore"))]
        recordings = [root / "units" / role / "match.tkd" for role in ("host", "join")]
        logs = play(
            game, root / "units",
            host_extra=["--mod-dir", str(mods[0]), "--net-record", str(recordings[0])],
            join_extra=["--mod-dir", str(mods[1]), "--net-record", str(recordings[1])],
        )
        for text, other in zip(logs, ("Join", "Host")):
            require(ran in text, "units: a match did not run", logs)
            require([int(count) for count in AGREED.findall(text)] == units,
                    "units: not the shared units", logs)
            require("Kingdoms leaves out units 1\n" in text, "units: nothing was left out", logs)
            require(re.search(rf"^Loading screen line: .+ {other}$", text, re.MULTILINE),
                    "units: the loading screen does not name the player waited for", logs)
        digests.append(DIGEST.findall(logs[0]))
        require(digests[2] == digests[0] == DIGEST.findall(logs[1]), "units: digests differ", logs)
        print("kingdoms room match without the units one player lacks", digests[2][0])
        for recording in recordings:
            text = watch(game, root, recording)
            require("Recorded unit names agreed." in text and ran in text,
                    f"units: {recording.parent.name}'s recording did not play\n{text}", logs)
        print("kingdoms recordings of that match played")
        # Alone, what one machine sent names only its own units. No viewer's files make up for
        # that, those of the other player among them.
        for recording, other in zip(recordings, reversed(mods)):
            half = sent_alone(recording, recording.with_name("half.tkd"))
            text = watch(game, root, half, "--mod-dir", str(other))
            require(UNKNOWN_UNITS in text and "Recorded unit names agreed." not in text,
                    f"units: half of {recording.parent.name}'s recording was not refused\n{text}", logs)
        note = library_note(game, root / "library", half)
        require(note == UNKNOWN_UNITS_GERMAN, f"units: the Library says {note!r}", logs)
        print("kingdoms halves of that recording refused")

        # The mission text of the room's map places a feature whose definitions differ.
        for mod, size in zip(mods, (1, 2)):
            place_feature(tool, Path(game_dir), root, mod, MAP, size)
        logs = play(game, root / "placed", host_extra=["--mod-dir", str(mods[0])],
                    join_extra=["--mod-dir", str(mods[1])])
        require(any(FEATURE_DIFFER in text for text in logs), "placed: no refusal", logs)
        require(all(ran not in text for text in logs), "placed: a match ran", logs)
        print("kingdoms room refused", "a feature the mission text places")

        mod = changed_unit_mod(tool, Path(game_dir), root)
        logs = play(game, root / "differ", join_extra=["--mod-dir", str(mod)])
        require(any(DIFFER in text for text in logs), "differ: no refusal", logs)
        require(all(ran not in text for text in logs), "differ: a match ran", logs)
        print("kingdoms room refused", "unit values")

        for label, entry, sentence in (
            ("script", "scripts/ARAKING.cob", SCRIPT_DIFFER),
            ("model", "objects3d/araking.3do", MODEL_DIFFER),
            ("feature", "features/zhon/zonruin.tdf", FEATURE_DIFFER),
            ("menu", "guis/GameSettings.gui", MENU_DIFFER),
        ):
            folder = root / label
            changed = changed_file_mod(tool, Path(game_dir), folder, entry)
            logs = play(game, folder / "room", join_extra=["--mod-dir", str(changed)])
            require(any(sentence in text for text in logs), f"{label}: no refusal", logs)
            require(all(ran not in text for text in logs), f"{label}: a match ran", logs)
            print("kingdoms room refused", label)

        def both(folder):
            install_mutator(folder / "host")
            install_mutator(folder / "join")

        logs = play(game, root / "mutator", host_extra=["--mutator", "keep-range"], prepare=both)
        require("Kingdoms host loadout: no mod, 1 mutators, taken" in logs[1], "mutator: not taken", logs)
        for text in logs:
            require(RANGE in text, "mutator: a match did not play it", logs)
            require(ran in text, "mutator: a match did not run", logs)
        digests = [DIGEST.findall(text) for text in logs]
        require(len(digests[0]) == 1 and digests[0] == digests[1], "mutator: digests differ", logs)
        print("kingdoms room mutator", "keep-range")

        logs = play(
            game, root / "missing", host_extra=["--mutator", "keep-range"],
            prepare=lambda folder: install_mutator(folder / "host"),
        )
        require(MISSING in logs[1], "missing: the guest did not name the mutator", logs)
        require(all(ran not in text for text in logs), "missing: a match ran", logs)
        print("kingdoms room refused", "missing mutator")

        back_from_loose_units(game, root / "loose")
        back_from_loose_units(game, root / "switched", (FIRST_ON, FIRST_OFF, FIRST_ON))
        print("kingdoms room after a battle with", "units no player owns")


if __name__ == "__main__":
    main()
