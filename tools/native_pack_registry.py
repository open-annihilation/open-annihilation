# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A loopback registry with one graphics pack for each game.

The native checks of both games' Libraries read it: each finds the pack for
its own game and not the other's, and publish lists a new release of both.
The packs are drawn here, one colour each; nothing in them is read from a
game. A check may add packages of other kinds from folders it wrote, and the
entries of a language pack for each game alone (language_entries).
"""

import json
import shutil

import native_registry

REGISTRY = "ridge-graphics"
NAME = "Ridge Graphics"
# The pack of each game, by the id its supportedGames names.
PACKS = {"totala": ("ridge-panel", "Ridge Panel"), "kingdoms": ("stone-panel", "Stone Panel")}

# The language pack of each game alone, by the id its supportedGames names.
LANGUAGES = {"totala": ("en-xt", "Ridge English"), "kingdoms": ("en-xk", "Stone English")}

MANIFEST = """oagfx: 1
id: {id}
name: {name}
version: "{version}"
author:
  name: The Open Annihilation Authors
licence: Original work.
supportedGames: [{game}]
assets:
  - original: panel
    file: panel.rgba
    role: texture
    format: rgba8
    width: 1
    height: 1
"""


def language_entries():
    """The catalogue's entries for a language pack of each game. Neither has a file."""
    digest = "cd" * 32
    return [{"kind": "oalang", "id": tag, "name": name, "english_name": name, "word": name.split()[0],
             "locales": [tag], "fallbacks": [], "needs": "game-fonts", "release": 1, "size": 1,
             "sha256": digest, "file": f"/v1/p/{digest}.oalang", "supportedGames": [game]}
            for game, (tag, name) in LANGUAGES.items()]


class PackRegistry:
    """The registry, served from a folder of its own until close."""

    def __init__(
            self, tool, work, others=(), entries=(), signed=True, registry=REGISTRY):
        """Serves the packs, and each other package: its folder and its catalogue facts.

        The entries are listed as they are, with no file behind them. An
        unsigned registry has no key. registry is the registry's id, and its
        key's.
        """
        self.registry = registry
        self.others = others
        self.entries = list(entries)
        self.tool = tool
        self.work = work
        self.served = work / "serve"
        shutil.rmtree(self.served, ignore_errors=True)
        (self.served / "v1" / "p").mkdir(parents=True)
        self.public = native_registry.make_key(tool, work, registry) if signed else None
        self.state = native_registry.RegistryState()
        self.publish(1)
        self.server = native_registry.serve(self.served, self.state)

    def close(self):
        """Stops serving."""
        self.server.shutdown()
        self.server.server_close()

    def add_to(self, user):
        """Adds the registry to a player's folder."""
        native_registry.added_registry(
            user / "Registries.yaml", self.registry, NAME, self.registry, self.state.base, self.public)

    def pack(self, game, release):
        """Packs one game's pack at a release and returns its catalogue entry."""
        pack, name = PACKS[game]
        folder = self.work / f"{pack}-{release}"
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir()
        version = f"1.{release}"
        (folder / "oagfx.yaml").write_text(
            MANIFEST.format(id=pack, name=name, version=version, game=game), encoding="utf-8")
        (folder / "panel.rgba").write_bytes(bytes((40, 80, 20 * release, 255)))
        return self.serve_package(
            folder, "oagfx", pack, name, release, version, {"supportedGames": [game]})

    def serve_package(self, folder, kind, package, name, release, version, facts):
        """Packs a folder, serves the file and returns its catalogue entry."""
        packed = self.work / f"{package}-{release}.{kind}"
        native_registry.require_command(
            native_registry.run(
                [self.tool, "pack", str(folder), "--out", str(packed), "--force"], self.work),
            "pack")
        entry = native_registry.package(kind, package, name, release, packed, version)
        entry.update(facts)
        shutil.copy2(packed, self.served / "v1" / "p" / f"{entry['sha256']}.{kind}")
        self.state.files[entry["sha256"]] = kind
        return entry

    def publish(self, release):
        """Lists a release of both packs, and the first of every other package."""
        catalogue = self.served / "v1" / "catalogue.json"
        catalogue.write_text(json.dumps({
            "catalogue": 1,
            "registry": self.registry,
            "sequence": release,
            "generated": "2026-11-01T00:00:00Z",
            "expires": "2027-11-01T00:00:00Z",
            "keys": [{"id": self.registry, "public": self.public}] if self.public else [],
            "packages": [self.pack(game, release) for game in PACKS]
            + [self.serve_package(folder, kind, folder.name, name, 1, "1.0", facts)
               for folder, kind, name, facts in self.others] + self.entries,
        }), encoding="utf-8")
        if self.public:
            native_registry.sign(self.tool, self.work, catalogue)


def installed_version(user, game):
    """The version of a game's pack in a player's Graphics folder, or None."""
    manifest = user / "Graphics" / PACKS[game][0] / "oagfx.yaml"
    if not manifest.is_file():
        return None
    for line in manifest.read_text(encoding="utf-8").splitlines():
        if line.startswith("version: "):
            return line.removeprefix("version: ").strip('"')
    return None
