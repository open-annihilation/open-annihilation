#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Start a stand-in for the game in every way a check may, and require each start to be offline.

The stand-in is Python, which prints the arguments it was given. On Windows
asyncio derives a class of its own from subprocess.Popen when it is imported.
"""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


class DerivedBefore(subprocess.Popen):
    """A class derived before the launches are wrapped."""


sys.path.insert(0, str(Path(__file__).resolve().parent))
import native_offline  # noqa: E402

PRINT = "import json, sys; print(json.dumps(sys.argv[1:]))"


class OfflineLaunches(unittest.TestCase):
    """A launch gains a data folder and preferences that ask for nothing."""

    def offline(self, start):
        """Require a way to start a program, which returns its output, to be offline."""
        with tempfile.TemporaryDirectory() as folder:
            preferences = Path(folder) / "preferences.conf"
            arguments = json.loads(start([
                sys.executable, "-c", PRINT, "--headless-check", "--preferences-file", str(preferences)]))
            self.assertIn("--data-dir", arguments)
            self.assertEqual(Path(arguments[arguments.index("--data-dir") + 1]).parent, Path(folder))
            self.assertEqual(preferences.read_text(encoding="utf-8"), native_offline.preferences_text())

    def started_by(self, kind):
        """Require a class that starts programs to be offline."""
        def start(command):
            with kind(command, stdout=subprocess.PIPE) as process:
                return process.communicate()[0]

        self.offline(start)

    def test_run(self):
        self.offline(lambda command: subprocess.run(command, check=True, capture_output=True).stdout)

    def test_popen(self):
        self.started_by(subprocess.Popen)

    def test_class_derived_before(self):
        self.started_by(DerivedBefore)

    def test_class_derived_after(self):
        class DerivedAfter(subprocess.Popen):
            """A class derived from what the wrapped launches left."""

        self.started_by(DerivedAfter)

    def test_asyncio_can_be_imported(self):
        run = subprocess.run([sys.executable, "-c", "import native_offline, asyncio"],
                             cwd=Path(__file__).resolve().parent, capture_output=True, text=True, check=False)
        self.assertEqual(run.returncode, 0, run.stderr)


if __name__ == "__main__":
    unittest.main()
