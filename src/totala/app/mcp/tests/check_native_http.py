#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""The game speaks MCP over loopback HTTP, then leaves.

The game runs on the dummy SDL drivers, started with --mcp-http and not
--mcp. This client reads mcp.json beside the preferences, initializes,
calls game.status and game.quit, and waits for the process to exit 0.
The log and the preferences go to a scratch folder. The token is not printed.
"""
import http.client
import json
import os
import stat
import subprocess
import sys
import time
from urllib.parse import urlparse

import mcp_client
from mcp_client import Failure, automation, body_of, native_offline, require


def wait_endpoint(path):
    """Returns mcp.json once it is a complete object. The token is not printed."""
    deadline = time.monotonic() + mcp_client.START_TIMEOUT
    while time.monotonic() < deadline:
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):  # not there yet, or half written
            data = None
        if isinstance(data, dict) and {"address", "token", "pid"} <= data.keys():
            return data
        time.sleep(0.05)
    raise Failure("mcp.json did not appear")


def messages_of(content_type, payload):
    """Returns the JSON-RPC messages in a response body."""
    text = payload.decode("utf-8", "replace")
    if "text/event-stream" in content_type:
        values = [line[5:].lstrip() for line in text.splitlines() if line.startswith("data:")]
        return [json.loads(value) for value in values if value]
    return [json.loads(text)] if text else []


class Session:
    """The client of one endpoint. Each message is a connection of its own."""

    def __init__(self, address, token):
        self.address = address
        self.token = token
        self.session = None
        self.next_id = 0

    def post(self, message, status):
        """Posts one JSON-RPC message, requires that HTTP status and returns the messages of the answer."""
        connection = http.client.HTTPConnection(
            self.address.hostname, self.address.port, timeout=mcp_client.STEP_TIMEOUT)
        headers = {"Content-Type": "application/json", "Accept": "application/json, text/event-stream",
                   "Authorization": "Bearer " + self.token}
        if self.session:
            headers["Mcp-Session-Id"] = self.session
        try:
            connection.request("POST", "/mcp", body=json.dumps(message), headers=headers)
            response = connection.getresponse()
            payload = response.read()
        finally:
            connection.close()
        require(response.status == status, f"{message['method']} answered HTTP {response.status}")
        self.session = self.session or response.getheader("Mcp-Session-Id")
        try:
            return messages_of(response.getheader("Content-Type") or "", payload)
        except json.JSONDecodeError as error:
            raise Failure(f"the response was not JSON (HTTP {status})") from error

    def request(self, method, params):
        """Returns the result of one request."""
        self.next_id += 1
        messages = self.post({"jsonrpc": "2.0", "id": self.next_id, "method": method, "params": params}, 200)
        require(messages, f"{method} had no message")
        return messages[0].get("result") or {}


def check(native, game_dir, folder):
    """Speaks to one game over HTTP until it has quit."""
    stored, log_dir, user_folder = folder / "mcp.conf", folder / "logs", folder / "user"
    stored.write_text(automation.PREFERENCES, encoding="utf-8")
    log_dir.mkdir()
    user_folder.mkdir()
    error_path = folder / "stderr.txt"
    with error_path.open("w", encoding="utf-8") as errors:
        process = subprocess.Popen(
            [*native_offline.RUNNER, native, "--game-dir", game_dir, "--skip-intro", "--mute", "--mcp-http",
             "--preferences-file", str(stored), "--log-dir", str(log_dir), "--user-folder", str(user_folder)],
            cwd=folder, env=native_offline.quiet_environment(),
            stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=errors)
        try:
            endpoint = wait_endpoint(folder / "mcp.json")
            if os.name == "posix":
                mode = (folder / "mcp.json").stat().st_mode & 0o777
                require(mode == stat.S_IRUSR | stat.S_IWUSR, f"mcp.json mode is {mode:o}")
            address = urlparse(endpoint["address"])
            require(address.hostname in ("127.0.0.1", "::1"), "the endpoint is not loopback")
            require(address.path == "/mcp", "the endpoint path is not /mcp")
            require(isinstance(endpoint["pid"], int), "the endpoint has no process id")
            session = Session(address, endpoint["token"])
            started = session.request("initialize", {
                "protocolVersion": mcp_client.PROTOCOL, "capabilities": {},
                "clientInfo": {"name": "native-mcp-http", "version": "0"}})
            require(session.session, "initialize did not name a session")
            require(started.get("protocolVersion") == mcp_client.PROTOCOL,
                    f"protocol is {started.get('protocolVersion')}")
            session.post({"jsonrpc": "2.0", "method": "notifications/initialized"}, 202)
            status = body_of(session.request("tools/call", {"name": "game.status"}))
            require("tick" in status and status.get("in_match") is False, f"status is {status}")
            quitting = body_of(session.request("tools/call", {"name": "game.quit"}))
            require(quitting == {"quitting": True}, f"game.quit answered {quitting}")
            code = process.wait(timeout=mcp_client.END_TIMEOUT)
            require(code == 0, f"the game exited {code}\n{error_path.read_text(errors='replace')[-2000:]}")
        finally:
            if process.poll() is None:
                process.kill()
                process.wait(timeout=10)


if __name__ == "__main__":
    sys.exit(mcp_client.run("native-mcp-http", check))
