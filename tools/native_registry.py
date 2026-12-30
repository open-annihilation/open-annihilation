# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A registry on 127.0.0.1 for the native checks.

make_key and sign write and sign its catalogue with oa-tool, package describes
one file for it, descriptor_text is what the player's game reads of it, and
serve answers its catalogue, its packages and its download keys. Nothing is
fetched from a live server.
"""

import hashlib
import json
import socket
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

KEY_FILE = "ridge.key"
PASSPHRASE_FILE = "pass.txt"
PASSPHRASE = "r12-local-pass"
# The page a check names. No check opens it, and nothing answers there.
CHECK_PAGE = "https://downloads.example.net/verify"
CHECK_ENDS = "2027-06-01T00:00:00Z"


def run(command, cwd):
    """Runs one command and keeps its output. No shell is used."""
    completed = subprocess.run(
        command,
        cwd=cwd,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    return completed


def require_command(completed, what):
    """Returns the command's output, or raises after printing why it stopped."""
    if completed.returncode == 0:
        return completed.stdout
    sys.stderr.write(completed.stdout)
    sys.stderr.write(completed.stderr)
    raise RuntimeError(what + " failed")


def public_line(text):
    """The `public:` line a keygen prints, as `ed25519:...`."""
    for line in text.splitlines():
        if line.startswith("public:"):
            return line.split(":", 1)[1].strip()
    raise RuntimeError("keygen did not print a public key")


def make_key(tool, work, key_id):
    """Makes the registry's signing key in work and returns its public half."""
    key = work / KEY_FILE
    key.unlink(missing_ok=True)
    (work / PASSPHRASE_FILE).write_text(PASSPHRASE + "\n", encoding="utf-8")
    return public_line(catalogue_command(tool, work, "keygen", "--id", key_id, "--out", str(key)))


def catalogue_command(tool, work, verb, *arguments):
    """Runs one of oa-tool's catalogue commands with the key's passphrase, and returns its output."""
    command = [tool, "catalogue", verb, "--passphrase-file", str(work / PASSPHRASE_FILE), *arguments]
    return require_command(run(command, work), f"catalogue {verb}")


def sign(tool, work, catalogue):
    """Signs a catalogue with the key make_key left in work."""
    catalogue_command(tool, work, "sign", "--key", str(work / KEY_FILE), str(catalogue))


def descriptor_text(registry_id, name, key_id, base, public):
    """A tokens registry served on this machine."""
    return (
        "registry: 1\n"
        f'id: "{registry_id}"\n'
        f'name: "{name}"\n'
        f'catalogue: "{base}/v1/catalogue.json"\n'
        "keys:\n"
        f'  - id: "{key_id}"\n'
        f'    public: "{public}"\n'
        "downloads:\n"
        "  mode: tokens\n"
        f'  api: "{base}/api/v1"\n'
        "  install-id: none\n"
    )


def disabled_registries(path):
    """Turns the built-in registry off, so the check never calls it."""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(
        'registries: []\ndisabled:\n  - "coreprime"\n',
        encoding="utf-8",
    )


def sha256_file(path):
    """The lower-case SHA-256 of a file."""
    return hashlib.sha256(path.read_bytes()).hexdigest()


def package(kind, package_id, name, release, path, version=None, revision=None, maps=None):
    """One catalogue or releases entry for a file."""
    digest = sha256_file(path)
    entry = {
        "kind": kind,
        "id": package_id,
        "name": name,
        "release": release,
        "size": path.stat().st_size,
        "sha256": digest,
        "file": f"/v1/p/{digest}.{kind}",
    }
    if version is not None:
        entry["version"] = version
    if revision is not None:
        entry["revision"] = revision
    if maps is not None:
        entry["maps"] = maps
    if kind == "oamut":
        entry["works_with"] = ["*"]
        entry["layers"] = ["files"]
    return entry


class RegistryState:
    """What the loopback registry serves, and the key requests it saw."""

    def __init__(self):
        self.directory = None
        self.base = ""
        self.files = {}
        self.posts = []
        self.lock = threading.Lock()
        self.next_id = 1
        self.stopped = False
        # The code of the check a download must pass first, once a check asks
        # for one, and what the registry says of it: pending, solved or expired.
        self.code = None
        self.code_state = "pending"
        self.code_after = 0.0
        self.looks = None
        self.fetched = []  # the packages sent whole

    def ask_for_check(self, code, after=0.0, looks=None):
        """Asks for the check that the player is a person before every download from now on.

        The registry takes `after` seconds to ask, as a distant one does. It
        says the check was passed at the game's look of that number, or when
        answer_check says so.
        """
        with self.lock:
            self.looks = looks
            self.code, self.code_state, self.code_after = code, "pending", after

    def answer_check(self, state="solved"):
        """Says the check has been passed, or has run out. Only this registry's own is ever answered."""
        with self.lock:
            self.code_state = state


def make_handler(state):
    """A handler for one registry. It writes nothing of its own."""

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, format, *args):
            return

        def _send(self, status, body, content_type):
            data = body if isinstance(body, bytes) else body.encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def _refuse_if_stopped(self):
            """Closes the connection once the check has asked the registry to stop."""
            with state.lock:
                stopped = state.stopped
            if not stopped:
                return False
            try:
                self.connection.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            self.close_connection = True
            return True

        def do_GET(self):
            path = self.path.split("?", 1)[0]
            if path == "/stop":
                with state.lock:
                    state.stopped = True
                self._send(204, b"", "text/plain")
                return
            if self._refuse_if_stopped():
                return
            if path.startswith("/api/v1/challenges/"):
                with state.lock:
                    known = path.rsplit("/", 1)[1] == state.code
                    if known and state.looks is not None:
                        state.looks -= 1
                        if state.looks <= 0:
                            state.code_state = "solved"
                    body = json.dumps({"code": state.code, "state": state.code_state, "expires": CHECK_ENDS})
                self._send(200 if known else 404, body, "application/json")
                return
            relative = path.lstrip("/")
            target = (state.directory / relative).resolve()
            root = state.directory.resolve()
            if not str(target).startswith(str(root)) or not target.is_file():
                self._send(404, b"", "text/plain")
                return
            kind = "application/json" if target.suffix == ".json" else "application/octet-stream"
            if target.suffix == ".sig":
                kind = "text/plain"
            # A package takes a moment, so the card can show the fetch.
            if relative.startswith("v1/p/"):
                time.sleep(0.4)
            self._send(200, target.read_bytes(), kind)
            if relative.startswith("v1/p/"):
                with state.lock:
                    state.fetched.append(target.name)

        def do_POST(self):
            if self._refuse_if_stopped():
                return
            length = int(self.headers.get("Content-Length", "0"))
            body = self.rfile.read(length)
            path = self.path.split("?", 1)[0]
            if path.startswith("/api/v1/downloads/") and path.endswith("/result"):
                self._send(204, b"", "text/plain")
                return
            if path != "/api/v1/downloads":
                self._send(404, b"", "text/plain")
                return
            with state.lock:
                state.posts.append(body.decode("utf-8", errors="replace"))
                code = state.code if state.code_state != "solved" else None
                download_id = f"d{state.next_id}"
                state.next_id += 1
            if code is not None:
                time.sleep(state.code_after)
                page = f"{CHECK_PAGE}?c={code}"
                self._send(428, json.dumps({
                    "error": "challenge_required", "message": "confirm you are a person",
                    "challenge": {"code": code, "verify": page, "expires": CHECK_ENDS, "poll": 1},
                }), "application/json")
                return
            try:
                payload = json.loads(body.decode("utf-8"))
            except json.JSONDecodeError:
                self._send(400, '{"error":"bad_request"}', "application/json")
                return
            digest = payload.get("sha256", "")
            kind = state.files.get(digest)
            if kind is None:
                self._send(
                    409,
                    '{"error":"release_mismatch","message":"no longer listed"}',
                    "application/json",
                )
                return
            answer = {
                "download": download_id,
                "expires": "2027-06-01T00:00:00Z",
                "url": f"{state.base}/v1/p/{digest}.{kind}",
            }
            self._send(201, json.dumps(answer), "application/json")

    return Handler


def serve(directory, state):
    """Serves directory on 127.0.0.1 and returns the server."""
    state.directory = directory
    server = ThreadingHTTPServer(("127.0.0.1", 0), make_handler(state))
    port = server.server_address[1]
    state.base = f"http://127.0.0.1:{port}"
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server


def added_registry(path, registry_id, name, key_id, base, public):
    """Writes a player's Registries.yaml with one added registry, and the built-in one off.

    Without a public key the registry is unsigned, which Developer Mode alone accepts.
    """
    keys = f'\n      - id: "{key_id}"\n        public: "{public}"\n' if public else " []\n"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(
        "registries:\n"
        f'  - id: "{registry_id}"\n'
        f'    name: "{name}"\n'
        f'    url: "{base}/registry.yaml"\n'
        f'    catalogue: "{base}/v1/catalogue.json"\n'
        f"    trusted-keys:{keys}"
        "    downloads:\n"
        '      mode: "tokens"\n'
        f'      api: "{base}/api/v1"\n'
        '      install-id: "none"\n'
        '    added: "2026-11-03"\n'
        "    enabled: true\n"
        'disabled:\n  - "coreprime"\n',
        encoding="utf-8",
    )
