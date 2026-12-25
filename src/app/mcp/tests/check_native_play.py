#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""game.speed and game.pause in a skirmish, reported by game.status.

The game runs on the dummy SDL drivers with --mcp and --fark. Standard
input and output are the MCP stream; the log goes to a scratch folder, so
a log line is not an MCP message. The check clicks through the menus on
the automation endpoint. The preferences hold a game speed of 0, at which
no tick would run, so the match has to start at the normal speed and
advance. The check then sets the speed and pauses and resumes. Each
answer names the tick the change landed on, and game.status reports the
same speed and pause. game.quit then leaves the game.
"""
import argparse
import json
import os
from pathlib import Path
import queue
import shlex
import subprocess
import sys
import tempfile
import threading
import time

_TOOLS = Path(__file__).resolve().parents[4] / "tools"
sys.path.insert(0, str(_TOOLS))
import native_offline  # noqa: E402
import check_native_automation as automation  # noqa: E402

RUNNER = shlex.split(os.environ.get("OA_TEST_RUNNER", ""))
START_TIMEOUT = 120
STEP_TIMEOUT = 30
SETTLE_TIMEOUT = 30
END_TIMEOUT = 60
NORMAL_SPEED = 10


class Failure(Exception):
    """The native check failed."""


def read_pipe(pipe, into):
    """Reads lines from a pipe into a queue until the pipe closes."""
    for line in pipe:
        into.put(line)
    into.put(None)


class _Stderr:
    """A queue-like sink that keeps stderr lines on a list."""

    def __init__(self, lines):
        self._lines = lines

    def put(self, line):
        """Keeps one line. None is the end of the pipe."""
        if line is not None:
            self._lines.append(line)


def next_message(lines, timeout, stderr_lines):
    """Returns the next JSON object, skipping blank lines."""
    deadline = time.monotonic() + timeout
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            err = "".join(stderr_lines)[-2000:]
            raise Failure(f"no MCP message arrived\n{err}")
        try:
            line = lines.get(timeout=remaining)
        except queue.Empty:
            err = "".join(stderr_lines)[-2000:]
            raise Failure(f"no MCP message arrived\n{err}") from None
        if line is None:
            err = "".join(stderr_lines)[-2000:]
            raise Failure(f"standard output closed before a message\n{err}")
        text = line.strip()
        if not text:
            continue
        try:
            return json.loads(text)
        except json.JSONDecodeError as error:
            raise Failure(f"standard output was not JSON: {text!r}") from error


def send(process, message):
    """Writes one JSON-RPC message and a newline."""
    process.stdin.write(json.dumps(message) + "\n")
    process.stdin.flush()


def require(condition, message):
    """Raises Failure when a condition does not hold."""
    if not condition:
        raise Failure(message)


class Mcp:
    """One MCP client on the game's standard streams."""

    def __init__(self, process, lines, stderr_lines):
        self.process = process
        self.lines = lines
        self.stderr_lines = stderr_lines
        self.next_id = 1

    def request(self, method, params=None, timeout=STEP_TIMEOUT):
        """Sends one request and returns the answer with its id."""
        call_id = self.next_id
        self.next_id += 1
        message = {"jsonrpc": "2.0", "id": call_id, "method": method}
        if params is not None:
            message["params"] = params
        send(self.process, message)
        deadline = time.monotonic() + timeout
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                err = "".join(self.stderr_lines)[-2000:]
                raise Failure(f"no answer to {method}\n{err}")
            answer = next_message(self.lines, remaining, self.stderr_lines)
            if answer.get("id") == call_id:
                return answer

    def notify(self, method):
        """Sends one notification."""
        send(self.process, {"jsonrpc": "2.0", "method": method})

    def tool(self, name, arguments=None, timeout=STEP_TIMEOUT):
        """Calls a tool and returns its text parsed as JSON."""
        params = {"name": name}
        if arguments is not None:
            params["arguments"] = arguments
        answer = self.request("tools/call", params, timeout)
        if "error" in answer:
            raise Failure(f"{name} was refused: {answer}")
        result = answer.get("result") or {}
        if result.get("isError"):
            raise Failure(f"{name} failed: {answer}")
        content = (result.get("content") or [{}])[0]
        try:
            return json.loads(content.get("text") or "")
        except json.JSONDecodeError as error:
            raise Failure(f"{name} answered {content!r}") from error


def wait_endpoint(path, process, stderr_lines):
    """Waits for the automation endpoint's file and returns what it holds."""
    deadline = time.monotonic() + automation.TIMEOUT
    while time.monotonic() < deadline:
        if path.is_file():
            return json.loads(path.read_text(encoding="utf-8"))
        if process.poll() is not None:
            break
        time.sleep(0.1)
    err = "".join(stderr_lines)[-2000:]
    raise Failure(f"the game wrote no endpoint file\n{err}")


def connect(endpoint):
    """Connects to the endpoint, retrying while a previous client still holds it."""
    deadline = time.monotonic() + automation.TIMEOUT
    while True:
        client = automation.Client(endpoint["address"])
        hello = client.request(
            "hello", versions=[1], client="check", token=endpoint["token"]
        )
        if hello.get("ok"):
            return client
        client.close()
        if not automation.refused(hello, "busy") or time.monotonic() > deadline:
            raise Failure(f"hello was answered {hello}")
        time.sleep(0.1)


def log_text(log_dir):
    """Returns the text of every file the game wrote under the log folder."""
    text = ""
    for path in sorted(log_dir.rglob("*")):
        if path.is_file():
            text += path.read_text(encoding="utf-8", errors="replace")
    return text


def main():
    """Runs the check."""
    parser = argparse.ArgumentParser()
    parser.add_argument("--native", required=True)
    parser.add_argument("--game-dir", required=True)
    parser.add_argument("--scratch-root", required=True)
    args = parser.parse_args()
    root = Path(args.scratch_root)
    root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="M05-mcp-play-", dir=root) as work:
        workdir = Path(work)
        preferences = workdir / "mcp.conf"
        # A saved speed of 0, which a mod's wider speed range can leave behind.
        preferences.write_text(
            automation.PREFERENCES + '"Total Annihilation|gamespeed" "0"\n', encoding="utf-8"
        )
        log_dir = workdir / "logs"
        user_folder = workdir / "user"
        endpoint_file = workdir / "endpoint" / "automation.json"
        log_dir.mkdir()
        user_folder.mkdir()
        endpoint_file.parent.mkdir()
        environment = dict(
            os.environ,
            SDL_VIDEO_DRIVER="dummy",
            SDL_AUDIO_DRIVER="dummy",
            SDL_RENDER_DRIVER="software",
        )
        process = subprocess.Popen(
            [
                *RUNNER,
                str(args.native),
                "--game-dir",
                str(args.game_dir),
                "--skip-intro",
                "--mute",
                "--mcp",
                "--fark",
                "--fark-file",
                str(endpoint_file),
                "--preferences-file",
                str(preferences),
                "--log-dir",
                str(log_dir),
                "--user-folder",
                str(user_folder),
            ],
            cwd=workdir,
            env=environment,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            errors="replace",
        )
        stdout_lines = queue.Queue()
        stderr_lines = []
        out_thread = threading.Thread(
            target=read_pipe, args=(process.stdout, stdout_lines), daemon=True
        )
        err_thread = threading.Thread(
            target=read_pipe, args=(process.stderr, _Stderr(stderr_lines)), daemon=True
        )
        out_thread.start()
        err_thread.start()
        client = None
        try:
            mcp = Mcp(process, stdout_lines, stderr_lines)
            started = mcp.request(
                "initialize",
                {
                    "protocolVersion": "2025-06-18",
                    "capabilities": {},
                    "clientInfo": {"name": "native-mcp-play", "version": "0"},
                },
                timeout=START_TIMEOUT,
            )
            result = started.get("result") or {}
            require(
                result.get("protocolVersion") == "2025-06-18",
                f"protocol is {result.get('protocolVersion')}",
            )
            mcp.notify("notifications/initialized")
            listed = mcp.request("tools/list")
            names = {
                tool.get("name") for tool in (listed.get("result") or {}).get("tools", [])
            }
            require(
                "game.speed" in names and "game.pause" in names and "game.status" in names,
                f"tools are {sorted(names)}",
            )
            endpoint = wait_endpoint(endpoint_file, process, stderr_lines)
            client = connect(endpoint)
            automation.wait_screen(client, "main_menu")
            automation.click_control(client, "SINGLE", "main_menu")
            automation.wait_screen(client, "single_player")
            automation.click_control(client, "Skirmish", "single_player")
            automation.wait_screen(client, "skirmish")
            automation.click_control(client, "Start", "skirmish")
            automation.wait_screen(client, "match")

            # Placing a commander can pause the match for a moment. Wait until
            # it is running before judging the speed and the pause.
            deadline = time.monotonic() + SETTLE_TIMEOUT
            status = {}
            while time.monotonic() < deadline:
                status = mcp.tool("game.status")
                if (
                    status.get("in_match") is True
                    and status.get("paused") is False
                    and isinstance(status.get("speed"), int)
                ):
                    break
                time.sleep(0.2)
            else:
                raise Failure(f"the match did not settle: {status}")
            current = status["speed"]
            require(current == NORMAL_SPEED, f"a saved speed of 0 started the match at {status}")
            started_at = status.get("tick")
            require(isinstance(started_at, int), f"status names no tick: {status}")
            deadline = time.monotonic() + SETTLE_TIMEOUT
            while mcp.tool("game.status").get("tick", 0) <= started_at:
                require(time.monotonic() < deadline, f"no tick ran after {started_at}")
                time.sleep(0.1)
            target = 4
            changed = mcp.tool("game.speed", {"speed": target})
            applied = changed.get("applied_tick")
            require(changed.get("speed") == target, f"speed answered {changed}")
            require(isinstance(applied, int), f"speed named no tick: {changed}")
            seen = mcp.tool("game.status")
            require(seen.get("speed") == target, f"status speed is {seen}")
            require(
                isinstance(seen.get("tick"), int) and seen["tick"] >= applied,
                f"status tick is {seen.get('tick')} after {applied}",
            )

            paused = mcp.tool("game.pause", {"paused": True})
            pause_tick = paused.get("applied_tick")
            require(paused.get("paused") is True, f"pause answered {paused}")
            require(isinstance(pause_tick, int), f"pause named no tick: {paused}")
            held = mcp.tool("game.status")
            require(held.get("paused") is True, f"status pause is {held}")
            require(
                isinstance(held.get("tick"), int) and held["tick"] >= pause_tick,
                f"status tick is {held.get('tick')} after pause {pause_tick}",
            )

            resumed = mcp.tool("game.pause", {"paused": False})
            resume_tick = resumed.get("applied_tick")
            require(resumed.get("paused") is False, f"resume answered {resumed}")
            require(isinstance(resume_tick, int), f"resume named no tick: {resumed}")
            running = mcp.tool("game.status")
            require(running.get("paused") is False, f"status after resume is {running}")
            require(running.get("speed") == target, f"status speed after resume is {running}")

            logged = log_text(log_dir)
            require(
                f"mcp: {applied} game.speed {target}" in logged,
                f"the log has no speed line for tick {applied}",
            )
            require(
                f"mcp: {pause_tick} game.pause paused" in logged,
                f"the log has no pause line for tick {pause_tick}",
            )
            require(
                f"mcp: {resume_tick} game.pause resumed" in logged,
                f"the log has no resume line for tick {resume_tick}",
            )

            quitting = mcp.tool("game.quit")
            require(quitting == {"quitting": True}, f"quit answered {quitting}")
            code = process.wait(timeout=END_TIMEOUT)
            require(code == 0, f"the game exited {code}\n{''.join(stderr_lines)[-2000:]}")
        finally:
            if client is not None:
                client.close()
            if process.poll() is None:
                process.kill()
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    pass
            if process.stdin is not None:
                process.stdin.close()
    print("native-mcp-play: ok")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (Failure, automation.AutomationFailure, subprocess.TimeoutExpired, OSError) as error:
        print(f"native-mcp-play: {error}", file=sys.stderr)
        sys.exit(1)
