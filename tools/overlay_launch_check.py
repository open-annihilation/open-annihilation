#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The local relay and overlay fields the two launched-battle checks share.

A launched battle can name a relay on 127.0.0.1 with one overlay address
for each side. The relay executable listens there and prints the port it
took and, as it is stopped, how many data frames it forwarded from each
overlay address. A launch record names the relay with a percent-escaped
colon (%6) and each side's own overlay address and key.
"""

import signal
import subprocess
import threading
import time

# The host's and the joiner's overlay addresses and keys.
HOST_OVERLAY = "10.66.1.10"
JOIN_OVERLAY = "10.66.1.11"
HOST_KEY = "aabbccdd"
JOIN_KEY = "11223344"
# Every side a relay can carry: its overlay address, its key and the key's id.
# The host and the joiner come first, then a third and a fourth player.
SIDES = (
    (HOST_OVERLAY, HOST_KEY, "1"),
    (JOIN_OVERLAY, JOIN_KEY, "2"),
    ("10.66.1.12", "55667788", "3"),
    ("10.66.1.13", "99aabbcc", "4"),
)


def overlay_fields(port, overlay_ip, key, key_id):
    """The overlay fields one side's launch record carries."""
    return (
        f"<S:relay=127.0.0.1%6{port}><S:overlay_ip={overlay_ip}>"
        f"<S:overlay_key={key}><I:key_id={key_id}>"
    )


def rewrite_launch(text, address, fields=None):
    """Names `address` in a replay text's launch records.

    The plain address 127.0.0.1 is named once; with `fields`, the overlay
    fields are added to each launch record as it closes.
    """
    needle = "<S:address=127.0.0.1>"
    if text.count(needle) < 1:
        raise SystemExit("the replay does not name 127.0.0.1")
    text = text.replace(needle, f"<S:address={address}>")
    if fields is not None:
        lines = text.splitlines(keepends=True)
        found = False
        for index, line in enumerate(lines):
            if "command=launch_game" not in line:
                continue
            lines[index] = line.replace("]}", fields + "]}")
            found = True
        if not found:
            raise SystemExit("the replay has no launch record")
        text = "".join(lines)
    return text


class Relay:
    """The checks' relay. It listens on 127.0.0.1 and prints forward counts.

    It carries the host and the joiner unless it is given other sides.
    """

    def __init__(self, executable, sides=SIDES[:2]):
        self.forwards = None
        self.port = None
        self.process = subprocess.Popen(
            [executable, *(word for overlay, key, key_id in sides for word in (overlay, key_id, key))],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace",
        )
        self.ready = threading.Event()
        self.reader = threading.Thread(target=self.read, daemon=True)
        self.reader.start()
        end = time.monotonic() + 10
        while not self.ready.is_set():
            if self.process.poll() is not None or time.monotonic() > end:
                self.stop()
                raise SystemExit("the relay printed no port")
            self.ready.wait(timeout=0.2)

    def read(self):
        for line in self.process.stdout:
            line = line.rstrip("\n")
            print("[relay] %s" % line, flush=True)
            if line.startswith("relay port "):
                self.port = int(line.split()[2])
                self.ready.set()
            if line.startswith("relay forwards "):
                self.forwards = line

    def stop(self):
        if self.process.poll() is None:
            self.process.send_signal(signal.SIGTERM)
            try:
                self.process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        self.reader.join(timeout=5)


def forward_counts(line):
    """The last relay line as overlay to count. None when the line is short."""
    parts = line.split()
    if len(parts) < 4 or (len(parts) % 2) != 0:
        return None
    counts = {}
    for index in range(2, len(parts), 2):
        try:
            counts[parts[index]] = int(parts[index + 1])
        except ValueError:
            return None
    return counts
