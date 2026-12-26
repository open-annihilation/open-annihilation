#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Answer file prompts at startup and after another process hands files to Kingdoms."""

from contextlib import closing
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from zipfile import ZipFile

from check_native_fark import ESCAPE, ROOT, Failure, Player, automation, connect, expect, hits, listed
from check_native_library import BRAIN, GRAPHICS, KEYS, MAP, MOD, MUTATOR, MUTATOR_SCRIPT
from native_registry import disabled_registries

EXPANSION = """oaexp: 1
id: iron-plague
name: Iron Plague
version: "1"
extends: [kingdoms]
needs: []
author: {name: Ridge}
packaging: {revision: 1}
"""


def packages(home, installed):
    """Use the Library's fixtures, the example shader and the player's expansion."""
    def pack(name, files):
        """Write the archive in the temporary home, outside the player's Library."""
        path = home / name
        with ZipFile(path, "w") as archive:
            for file, data in files.items():
                archive.writestr(file, data)
        return path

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


def check(native, when, home):
    """Drive the prompts and verify both installed files and the imported Library row."""
    installed = Path(os.environ["OA_KINGDOMS_GAME_DIR"])
    user = home / "player"
    user.mkdir()
    disabled_registries(user / "Registries.yaml")
    cases = list(packages(home, installed))
    replay = Path(__file__).parent / "data/original-hosts-game.tkd"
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
    env = dict(HOME=str(home), XDG_CONFIG_HOME=str(home / "config"), XDG_DATA_HOME=str(home / "data"))
    game = automation.Game(native, installed, home, args + (files if when == "startup" else []),
                           profile=when == "startup", variables=env)
    try:
        with closing(connect(game)) as client:
            player = Player(client, game)
            if when == "running":
                player.reach("mainmenu1", [])
                result = subprocess.run(
                    [*automation.RUNNER, native, "--game-dir", installed, "--skip-intro", "--mute",
                     *args, *files], cwd=home, capture_output=True, timeout=45, text=True,
                    env=dict(os.environ, **env, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy"))
                if result.returncode:
                    raise Failure(f"second start: {result.stdout}{result.stderr}")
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
        check(Path(sys.argv[1]), sys.argv[2], Path(root))
