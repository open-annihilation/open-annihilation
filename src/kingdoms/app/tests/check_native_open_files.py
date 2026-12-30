#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Open packages and replays with Kingdoms, as from the desktop, and answer what it asks.

  startup   Every kind of package, a replay and broken files on the command line.
  running   The same, handed over by a second start.
  played    Play now, refused once while the mod is broken, then an update of the mod
            being played: the game starts again for each. A broken replay is refused,
            and so is a recording that a newer version made, which says so.
  language  The player's language arrives, then a newer version of it, and each
            shows at once. So does a newer version of the key layout in use.
"""

from contextlib import closing
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
from zipfile import ZipFile

from check_native_fark import ESCAPE, ROOT, TIMEOUT, Failure, Player, automation, connect, expect, hits, listed, pictured
from check_native_library import BRAIN, GRAPHICS, KEYS, MAP, MOD, MUTATOR, MUTATOR_SCRIPT
from check_native_recordings import NEWER, recorded_today
import native_offline
from native_registry import disabled_registries

RECORDING = Path(__file__).parent / "data/original-hosts-game.tkd"

EXPANSION = """oaexp: 1
id: iron-plague
name: Iron Plague
version: "1"
extends: [kingdoms]
needs: []
author: {name: Ridge}
packaging: {revision: 1}
"""


LANGUAGE = """oalang: 1
tag: qps-ploc
name: Pseudo
word: Pseudo
supportedGames: ["kingdoms"]
version: "{version}"
"""
CAPTION = "[Play the Machine]\n{{\nPseudo={caption};\n}}\n"
PLAY_THE_MACHINE, NOWHERE = (121, 298), (300, 20)
CHANGE_LAYOUT = "oa.settings.key-layout.change"
REFUSED = "Its oamod.yaml cannot be played; the log says why."


def write_archive(path, files):
    """Write a package in the temporary home, outside the player's Library."""
    with ZipFile(path, "w") as archive:
        for file, data in files.items():
            archive.writestr(file, data)
    return path


def packages(home, installed):
    """Use the Library's fixtures, the example shader and the player's expansion."""
    def pack(name, files):
        return write_archive(home / name, files)

    yield pack("ridge.oamod", {"oamod.yaml": MOD}), "Mods/tak-ridge/oamod.yaml", ""
    maps = {"oamap.yaml": MAP, "maps/ridge.ota": "ota\n", "maps/ridge.tnt": "tnt\n"}
    yield pack("cancel.oamap", maps), "Maps/tak-ridge-maps/oamap.yaml", "cancel"
    yield pack("ridge.oamap", maps), "Maps/tak-ridge-maps/oamap.yaml", "alongside"
    yield pack("range.oamut", {"oamut.yaml": MUTATOR.format(id="tak-range", game="tak-30bb"),
                               "mutator.lua": MUTATOR_SCRIPT}), "Mutators/tak-range/mutator.lua", "alongside"
    yield pack("steady.oabrain", {"oabrain.yaml": BRAIN.format(id="tak-brain", games='"tak-30bb"'),
                                  "brain.lua": "return {}\n"}), "Brains/tak-brain/brain.lua", "alongside"
    yield pack("keys.OAKEYS", {"oakeys.yaml": KEYS.format(id="tak-keys")}), "Keys/tak-keys/oakeys.yaml", "alongside"
    yield pack("art.oagfx", {"oagfx.yaml": GRAPHICS.format(game="kingdoms")}), "Graphics/kingdoms-ridge/oagfx.yaml", "alongside"
    shader = ROOT / "src/formats/graphics-pack/examples/example-units/shaders/damage-flash"
    yield pack("flash.oashader", {
        "oashader.yaml": (shader / "oashader.yaml").read_text() + "\nsupportedGames: [kingdoms]\n",
        "damage-flash.glsl": (shader / "damage-flash.glsl").read_bytes(),
    }), "Shaders/damage-flash/damage-flash.glsl", "alongside"
    language = ROOT / "src/data/languages/tests/pseudo-pack"
    files = {p.relative_to(language).as_posix(): p.read_bytes() for p in language.rglob("*") if p.is_file()}
    files["language.yaml"] += b"\nsupportedGames: [kingdoms]\n"
    yield pack("pseudo.oalang", files), "Languages/en-XA/language.yaml", "alongside"
    # A base-only installation has no expansion to package.
    archives = {path.name.lower(): path for path in installed.iterdir()}
    if "ipdata.hpi" in archives:
        expansion = home / "iron.oaexp"
        with ZipFile(expansion, "w") as archive:
            archive.writestr("oaexp.yaml", EXPANSION)
            for name in ("IPData.hpi", "IPEnglish.hpi", "IPMissions.hpi", "IPSections.hpi"):
                archive.write(archives[name.lower()], name)
        yield expansion, "Expansions/kingdoms/iron-plague/IPData.hpi", ""
    yield pack("again.oamod", {"oamod.yaml": MOD}), "Mods/tak-ridge/oamod.yaml", "reinstall"
    update = MOD.replace("revision: 1", "revision: 2")
    yield pack("update.oamod", {"oamod.yaml": update}), "Mods/tak-ridge/oamod.yaml", "replace"
    alongside = MOD.replace('version: "1.0"', 'version: "2.0"')
    yield pack("alongside.oamod", {"oamod.yaml": alongside}), "Mods/tak-ridge-2.0/oamod.yaml", "alongside"
    other = MOD.replace("tak-30bb", "ta-3.1c").replace('"kingdoms"', '"totala"').replace("tak-ridge", "ta-ridge")
    yield pack("other.oamod", {"oamod.yaml": other}), "", "Total Annihilation (ta-3.1c)"
    yield pack("other.oagfx", {"oagfx.yaml": GRAPHICS.format(game="totala")}), "", "Total Annihilation 3.1c"
    for name in ("broken.oamod", "unknown.txt"):
        file = home / name
        file.write_text("broken")
        yield file, "", name


def homes(home):
    """The variables that keep a start inside the temporary home."""
    return dict(native_offline.folders_in(home), CFFIXED_USER_HOME=str(home))


def hand_over(native, home, args, files):
    """Open files with a second start, which gives them to the game that runs."""
    result = subprocess.run(
        [*automation.RUNNER, native, "--game-dir", os.environ["OA_KINGDOMS_GAME_DIR"], "--skip-intro",
         "--mute", *args, *map(str, files)], cwd=home, capture_output=True, timeout=45, text=True,
        env=native_offline.quiet_environment(**homes(home)))
    if result.returncode:
        raise Failure(f"second start: {result.stdout}{result.stderr}")


def logged(game, line):
    """How many of the game's lines so far hold these words."""
    game.take_output()
    return sum(line in kept for kept in game.lines)


def wait_logged(game, line, count=1):
    deadline = time.monotonic() + TIMEOUT
    while logged(game, line) < count:
        if time.monotonic() > deadline:
            raise Failure(f"the log never said {line!r} {count} times")
        time.sleep(0.05)


def install(client, answer):
    """Accept the question that shows and leave what the game tells of it."""
    hits.click_named(client, "oa.prompt." + answer)
    hits.wait_for(client, "what came of it", lambda rows: hits.named(rows, "oa.prompt.open-folder"))
    hits.click_named(client, "oa.prompt.ok")


def check_played(native, home, client, game, player):
    """The folder the game plays changes between two runs of one process."""
    del native
    folder = home / "player/Mods/tak-ridge"
    resolved, waited = "mod profile tak-ridge 1.0 resolved", "update.oamod: put in place as the run ends"
    # A mod that cannot be played any more is refused once, in the prompt, and then plays.
    manifest = folder / "oamod.yaml"
    hits.wait_for(client, "the mod", lambda rows: hits.named(rows, "oa.prompt.play-now"))
    whole = manifest.read_bytes()
    manifest.write_text("broken")
    hits.click_named(client, "oa.prompt.play-now")
    rows = hits.wait_for(client, "the refusal", lambda rows: any(REFUSED in c.get("text", "") for c in rows))
    expect("Play now under the refusal", bool(hits.named(rows, "oa.prompt.play-now")), True)
    manifest.write_bytes(whole)
    hits.click_named(client, "oa.prompt.play-now")
    wait_logged(game, resolved)
    expect("installed in the log", logged(game, f"package install: ridge.oamod: installed in {folder}"), 1)
    expect("Play now refused in the log", logged(game, "the Library did not switch to it"), 0)
    hits.click_named(client, "oa.prompt.replace")
    wait_logged(game, waited)
    wait_logged(game, resolved, 2)
    hits.wait_for(client, "the update", lambda rows: any(
        "revision 2" in c.get("text", "") for c in rows) and hits.named(rows, "oa.prompt.open-folder"))
    expect("the new files", "revision: 2" in (folder / "oamod.yaml").read_text(), True)
    hits.click_named(client, "oa.prompt.ok")
    hits.wait_for(client, "the replay's refusal", lambda rows: hits.named(rows, "oa.replay-import.ok"))
    player.key(ESCAPE)
    hits.wait_for(client, "the newer recording's refusal", lambda rows: any(
        NEWER in c.get("text", "") for c in rows))
    expect("nothing copied", list(home.rglob("Imported/*")), [])
    player.key(ESCAPE)


def check_language(native, home, client, game, player):
    """What the packs change shows with no restart between them.

    The language names no fallback, so what it has no word for stays English.
    """
    args = ["--game", "kingdoms", "--data-dir", str(home / "data")]

    def help_line(caption):
        """The help line under the pointer, which the menu writes to the log."""
        for x, y in (NOWHERE, PLAY_THE_MACHINE):
            client.ask("input", events=[{"kind": "pointer_move", "x": x, "y": y}])
        wait_logged(game, "Help line: " + caption)

    def layout_name():
        """The pixels of the layout's name in Settings, which stands over its buttons."""
        hits.click_named(client, "oa.settings-button")
        hits.click_named(client, "oa.settings.nav.controls")
        rows = hits.wait_for(client, "the layout's row", lambda rows: hits.named(rows, CHANGE_LAYOUT))
        x, y, *_ = hits.named(rows, CHANGE_LAYOUT)["rect"]
        hits.send(client, [hits.at_window("pointer_move", hits.AWAY)], "pointing away")
        _, pixels = pictured(client, region=[x - 45, y - 52, 200, 20])
        player.key(ESCAPE)
        player.reach("mainmenu1", [])
        return pixels

    def layout(version, name, key):
        text = KEYS.format(id="tak-keys").replace('"1.0"', f'"{version}"')
        text = text.replace('name: "Keys"', f'name: "{name}"').replace("[J]", f"[{key}]")
        return write_archive(home / f"keys-{version}.oakeys", {"oakeys.yaml": text})

    def language(version, caption):
        return write_archive(home / f"pseudo-{version}.oalang", {
            "language.yaml": LANGUAGE.format(version=version), "text.tdf": CAPTION.format(caption=caption)})

    player.reach("mainmenu1", [])
    def take(package, answer):
        print("language", package.name, flush=True)
        hand_over(native, home, args, ["--open", package])
        install(client, answer)
        player.reach("mainmenu1", [])

    default = layout_name()
    take(language("1.0", "Pack caption"), "alongside")
    help_line("Pack caption")
    take(language("2.0", "New caption"), "replace")
    help_line("New caption")
    expect("the default layout's name", layout_name() == default, True)
    take(layout("1.0", "Keys", "J"), "alongside")
    first = layout_name()
    expect("the layout that arrived is shown", first != default, True)
    expect("the same name twice", layout_name() == first, True)
    take(layout("2.0", "New keys", "K"), "replace")
    expect("the newer layout is shown", layout_name() != first, True)


def check_own_language(native, home):
    """The language check, in the folders of a player whose home this is."""
    with native_offline.own_folders(home) as own:
        if not own:
            return
        config, documents = own
        # The packs are read from the folder of a start that names none, and
        # only a start with the player's own preferences takes files over.
        (config / "preferences.conf").write_text(
            automation.PREFERENCES + '"open-annihilation.language" "qps-ploc"\n'
            '"open-annihilation.keys.layout" "tak-keys"\n')
        folder = documents / "Open Annihilation"
        disabled_registries(folder / "Registries.yaml")
        try:
            drive(native, "language", home)
        finally:
            (folder / "Registries.yaml").unlink()
            for made in ("Languages/qps-ploc", "Keys/tak-keys"):
                shutil.rmtree(folder / made, ignore_errors=True)


def drive(native, when, home):
    """Start the game for one of the short checks and leave it by the endpoint."""
    installed = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    args = ["--game", "kingdoms", "--data-dir", str(home / "data")]
    if when == "played":
        args += ["--user-folder", str(home / "player")]
        disabled_registries(home / "player/Registries.yaml")
        (home / "broken.tkd").write_text("broken")
        (home / "newer.tkd").write_bytes(recorded_today(RECORDING, version=2))
        write_archive(home / "ridge.oamod", {"oamod.yaml": MOD})
        write_archive(home / "update.oamod", {"oamod.yaml": MOD.replace("revision: 1", "revision: 2")})
        for name in ("ridge.oamod", "update.oamod", "broken.tkd", "newer.tkd"):
            args += ["--open", str(home / name)]
    game = automation.Game(native, installed, home, args, profile=when == "played", variables=homes(home))
    try:
        with closing(connect(game)) as client:
            {"played": check_played, "language": check_language}[when](
                native, home, client, game, Player(client, game))
            client.ask("quit")
            game.wait_end()
    except Exception:
        game.take_output()
        print("\n".join(game.lines[-40:]), file=sys.stderr)
        raise
    finally:
        game.stop()


def check(native, when, home):
    """Drive the prompts and verify both installed files and the imported Library row."""
    installed = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    user = home / "player"
    user.mkdir()
    disabled_registries(user / "Registries.yaml")
    cases = list(packages(home, installed))
    replay = RECORDING
    files = []
    for path, _, _ in cases:
        if path.name == "again.oamod":
            files.append("--install-mod")
        elif path.name != "keys.OAKEYS":
            files.append("--open")
        files.append(str(path))
    if when == "startup":
        descriptor = home / "broken.oareg"
        descriptor.write_text("broken")
        files += [str(descriptor)]
    files += [str(replay)]
    args = ["--game", "kingdoms", "--user-folder", str(user), "--data-dir", str(home / "data")]
    game = automation.Game(native, installed, home, args + (files if when == "startup" else []),
                           profile=when == "startup", variables=homes(home))
    try:
        with closing(connect(game)) as client:
            player = Player(client, game)
            if when == "running":
                player.reach("mainmenu1", [])
                hand_over(native, home, args, files)
            for path, target, answer in cases:
                print(when, path.name, flush=True)
                if answer == "cancel":
                    hits.click_named(client, "oa.prompt.cancel")
                    expect("cancelled", (user / target).exists(), False)
                    continue
                if not target:
                    hits.wait_for(client, answer, lambda rows: any(answer in c.get("text", "") for c in rows))
                    expect("no install", "oa.prompt.open-folder" in listed(client), False)
                else:
                    if answer:
                        try:
                            hits.click_named(client, "oa.prompt." + answer)
                        except Exception:
                            print(listed(client).get("oa.prompt.body"), file=sys.stderr)
                            raise
                    hits.wait_for(client, target, lambda rows: hits.named(rows, "oa.prompt.open-folder"))
                    if not (user / target).is_file():
                        raise Failure(f"{target} absent: {listed(client)}")
                    if path.name == "ridge.oamod":
                        expect("Play now", "oa.prompt.play-now" in listed(client), True)
                    if answer == "replace":
                        expect("revision", "revision: 2" in (user / target).read_text(), True)
                hits.click_named(client, "oa.prompt.ok")
            expect("other game", (user / "Graphics/totala-ridge").exists(), False)
            expect("other mod", (user / "Mods/ta-ridge").exists(), False)
            if when == "startup":
                print(when, descriptor.name, flush=True)
                hits.wait_for(client, "registry file", lambda rows: any(
                    c["name"].startswith("oa.add-registry.") for c in rows))
                player.key(ESCAPE)
            print(when, replay.name, flush=True)
            copy = user / "Recordings/Imported" / replay.name
            player.until("the replay", lambda _: copy.is_file())
            expect("replay copied", copy.read_bytes() == replay.read_bytes(), True)
            hits.wait_for(client, "the import notice", lambda rows: any(
                "Added abnar's terrace" in c.get("text", "") for c in rows))
            player.key(ESCAPE)
            hits.wait_for(client, "the imported row", lambda rows: any(
                c["name"].endswith("row.replay.1") and "abnar's terrace" in c.get("text", "")
                for c in rows))
            client.ask("quit")
            game.wait_end()
    except Exception:
        game.take_output()
        print("\n".join(game.lines[-40:]), file=sys.stderr)
        raise
    finally:
        game.stop()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="oa-open-") as root:
        if sys.argv[2] == "language":
            check_own_language(Path(sys.argv[1]), Path(root))
        else:
            (drive if sys.argv[2] == "played" else check)(Path(sys.argv[1]), sys.argv[2], Path(root))
