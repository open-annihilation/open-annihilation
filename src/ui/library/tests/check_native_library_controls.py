#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Press the Library's locked controls, open replays and scroll More in the key editor."""

import hashlib
from itertools import product
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[4]
sys.path.insert(0, str(ROOT / "src/kingdoms/app/tests"))
from check_native_library_actions import (  # noqa: E402
    LIBRARY, MOD, automation, disabled_registries, hits, listed,
    open_library, player_session, scroll, select_row, select_tab,
)
from check_native_library import KEYS  # noqa: E402
from check_native_replay_index import record  # noqa: E402

NATIVE = Path(sys.argv[1]).resolve()
TOOL = Path(sys.argv[2]).resolve()
DIALOG = "--dialog" in sys.argv
SIZES = ("640x480", "1920x1080")
EDITOR = "oa.key-editor."


def session(home, game, size, arguments=(), variables=None):
    """Run a fresh player with updates off and a private package folder."""
    user = home / "user"
    user.mkdir(exist_ok=True)
    disabled_registries(user / "Registries.yaml")
    return player_session(NATIVE, home, user, size, game, arguments, variables)


class Controls(unittest.TestCase):
    def test_command_line(self):
        for game in ("totala", "kingdoms"):
            for size in SIZES:
                with self.subTest(game=game, size=size), tempfile.TemporaryDirectory() as folder:
                    home = Path(folder)
                    mod = home / "user/Mods/tak-ridge"
                    mod.mkdir(parents=True)
                    profile = MOD
                    if game == "totala":
                        profile = MOD.replace("kingdoms", "totala").replace("tak-30bb", "ta-3.1c")
                        profile += "requiredExpansions: [core-contingency]\n"
                    (mod / "oamod.yaml").write_text(profile, encoding="utf-8")
                    with session(home, game, size, ["--mod-dir", str(mod)]) as player:
                        client = player.client
                        open_library(player, "mouse")
                        select_tab(player, "active", "mouse")
                        active = LIBRARY + "active."
                        before = listed(client)
                        self.assertEqual(before[active + "mod"]["text"], "Tak Ridge 1.0")
                        self.assertFalse(before[active + "unload"]["enabled"])
                        if game == "totala":
                            pill = active + "expansion.core-contingency"
                            self.assertFalse(before[pill]["enabled"])
                            self.assertIn("Core Contingency", before[active + "lock"]["text"])
                            hits.click_named(client, pill)
                            self.assertFalse(listed(client)[pill]["enabled"])
                        if size == "640x480":
                            scroll(client)
                        if game == "totala":
                            lock = listed(client)[active + "lock"]
                            self.assertTrue(lock["visible"])
                            self.assertEqual(lock["text"], before[active + "lock"]["text"])
                        hits.click_named(client, active + "unload")
                        self.assertNotIn("oa.prompt.switch", listed(client).keys())
                        self.assertEqual(listed(client)[active + "mod"]["text"], "Tak Ridge 1.0")

    @unittest.skipUnless(DIALOG, "the check needs SDL's zenity dialog")
    def test_cancel(self):
        for size in SIZES:
            with self.subTest(size=size), tempfile.TemporaryDirectory() as folder:
                home = Path(folder)
                dialog = home / "zenity"
                dialog.write_text(
                    '#!/bin/sh\ncase " $* " in\n*" --version "*) echo 4.0.1 ;;\n'
                    '*) touch cancelled; exit 1 ;;\nesac\n', encoding="utf-8")
                dialog.chmod(0o755)
                variables = {"PATH": str(home) + os.pathsep + os.environ["PATH"],
                             "SDL_FILE_DIALOG_DRIVER": "zenity"}
                with session(home, "totala", size, variables=variables) as player:
                    client = player.client
                    open_library(player, "mouse")
                    select_tab(player, "replays", "mouse")
                    button = LIBRARY + "action.open-replay-file"
                    hits.click_named(client, button)
                    player.until("Cancel", lambda _: (home / "cancelled").exists())
                    select_tab(player, "active", "mouse")
                    self.assertIsNone(listed(client).get("oa.replay-import.body"))
                    select_tab(player, "replays", "mouse")
                    self.assertIn(button, listed(client))

    def test_incomplete(self):
        with tempfile.TemporaryDirectory() as source:
            recording = record(NATIVE, os.environ["OA_GAME_DIR"], Path(source))
            packed = Path(source) / "loopback.oademo"
            subprocess.run([*automation.RUNNER, str(TOOL), "replay", "pack", str(recording),
                            "--out", str(packed), "--deflate"], check=True, cwd=source)
            # Leave the outer archive and the recording's digest valid. The
            # last packet has its length but stops one byte short.
            with zipfile.ZipFile(packed) as archive:
                files = {info.filename: archive.read(info) for info in archive.infolist()}
            short = files["recording.tad"][:-1]
            meta = json.loads(files["meta.json"])
            meta["recording"].update(sha256=hashlib.sha256(short).hexdigest(), bytes=len(short))
            files["meta.json"] = json.dumps(meta).encode()
            files["recording.tad"] = short
        for size, kind in product(SIZES, ("tad", "oademo")):
            with self.subTest(size=size, kind=kind), tempfile.TemporaryDirectory() as folder:
                home = Path(folder)
                recordings = home / "user/Recordings/default"
                recordings.mkdir(parents=True)
                if kind == "tad":
                    (recordings / "short.tad").write_bytes(short)
                else:
                    with zipfile.ZipFile(recordings / "short.oademo", "w") as archive:
                        for name, data in files.items():
                            method = zipfile.ZIP_STORED if name == "oademo" else zipfile.ZIP_DEFLATED
                            archive.writestr(name, data, compress_type=method)
                with session(home, "totala", size) as player:
                    client = player.client
                    open_library(player, "mouse")
                    select_tab(player, "replays", "mouse")
                    hits.click_named(client, LIBRARY + "row.replay.1")
                    select_row(player, "mouse")
                    if kind == "oademo":
                        hits.click_named(client, LIBRARY + "action.watch")
                    self.assertEqual(listed(client)[LIBRARY + "note"]["text"],
                                     "The recording is incomplete.")

    def test_more(self):
        def rows(controls):
            return {name: c["window_rect"] for name, c in controls.items()
                    if name.startswith(EDITOR + "row.") and hits.has_room(c)}

        for game in ("totala", "kingdoms"):
            for size in SIZES:
                with self.subTest(game=game, size=size), tempfile.TemporaryDirectory() as folder:
                    home = Path(folder)
                    layout = home / "user/Keys/ridge"
                    layout.mkdir(parents=True)
                    keys = KEYS.format(id="ridge")
                    if game == "totala":
                        keys = keys.replace("tak-30bb", "ta-3.1c")
                    (layout / "oakeys.yaml").write_text(keys, encoding="utf-8")
                    with session(home, game, size) as player:
                        client = player.client
                        hits.open_settings(client)
                        hits.show_section(client, "oa.settings.nav.controls")
                        hits.click(client, hits.bring_into_view(client, "oa.settings.key-layout.edit"))
                        hits.click_named(client, EDITOR + "more")
                        before = listed(client)
                        if size == "640x480":
                            self.assertFalse(hits.has_room(before.get(EDITOR + "paste", {})))
                        # On a wide screen the right half is over the details pane.
                        x, y, w, h = before[EDITOR + "import"]["window_rect"]
                        point = x + w // 5, y + h // 2
                        hits.send(client, [hits.at_window("wheel", point, dx=0, dy=-5)], "More")
                        after = listed(client)

                        self.assertTrue(rows(before))
                        self.assertEqual(rows(before), rows(after))
                        self.assertTrue(hits.has_room(after[EDITOR + "paste"]))
                        hits.click_named(client, EDITOR + "share")
                        hits.click_named(client, EDITOR + "share.close")
                        hits.click_named(client, EDITOR + "more")
                        if size == "640x480":
                            reopened = listed(client)
                            self.assertFalse(hits.has_room(reopened.get(EDITOR + "paste", {})))
                            x, y, w, h = reopened[EDITOR + "import"]["window_rect"]
                            start = x + w - 2, y + h // 2
                            end = start[0], y + 6 * h
                            hits.send(client, [
                                hits.at_window("pointer_move", start),
                                hits.at_window("button_down", start, button="left", clicks=1),
                                hits.at_window("pointer_move", end),
                                hits.at_window("button_up", end, button="left", clicks=1),
                            ], "drag More")
                            self.assertEqual(rows(reopened), rows(listed(client)))
                        hits.click_named(client, EDITOR + "paste")
                        self.assertIn(EDITOR + "paste.cancel", listed(client))


if __name__ == "__main__":
    unittest.main(argv=sys.argv[:1], verbosity=2)
