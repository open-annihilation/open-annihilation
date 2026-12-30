# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""A game started with --mcp, and the client that speaks to it.

The checks beside this file and the checks in tools/ that drive the game over
MCP share it. start() runs a game on the dummy SDL drivers from a folder of
its own and returns its client, initialized. The client sends one request at
a time and holds the stream to it: every message must be JSON, and the next
answer must be the answer to that request. The game's own notices may come in
between, and nothing else may. Every failure shows the end of the game's
standard error and of its logs.

Beside native_offline this file needs only check_native_automation, so that a
copy of this folder with those two files can run its checks.
"""
import argparse
import base64
import http.client
import json
from pathlib import Path
import queue
import subprocess
import sys
import tempfile
import threading
import time
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "tools"))
import native_offline  # noqa: E402
import check_native_automation as automation  # noqa: E402
from native_offline import Failure  # noqa: E402

PROTOCOL = "2025-06-18"
# Seconds a game may take to answer its first request, any other one, and to leave.
START_TIMEOUT = 120
STEP_TIMEOUT = 30
END_TIMEOUT = 60
# Seconds a match may take to run after its screen opened.
SETTLE_TIMEOUT = 30


def require(condition, message):
    """Raises Failure when a condition does not hold."""
    if not condition:
        raise Failure(message)


class Mcp:
    """The one client of a game's standard streams. Leaving its `with` block ends the game."""

    def __init__(self, process, log_dir, endpoint_file=None, step_timeout=STEP_TIMEOUT):
        self.process = process
        self.log_dir = log_dir
        self.endpoint_file = endpoint_file
        self.step_timeout = step_timeout
        self.server = {}
        self.next_id = 0
        self._errors = []
        self._lines = queue.Queue()
        self._automation = None
        threading.Thread(target=self._read_messages, daemon=True).start()
        threading.Thread(target=self._read_errors, daemon=True).start()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.stop()

    def _read_messages(self):
        for line in self.process.stdout:
            self._lines.put(line)
        self._lines.put(None)

    def _read_errors(self):
        for line in self.process.stderr:
            self._errors.append(line)

    def log_text(self):
        """Returns the text of every file the game wrote under the log folder."""
        return "\n".join(path.read_text(encoding="utf-8", errors="replace")
                         for path in sorted(self.log_dir.rglob("*")) if path.is_file())

    def tail(self):
        """Returns the end of the logs and of standard error, for a failure."""
        return self.log_text()[-2000:] + "\n" + "".join(self._errors)[-2000:]

    def send(self, message):
        """Writes one JSON-RPC message and a newline."""
        try:
            self.process.stdin.write(json.dumps(message) + "\n")
            self.process.stdin.flush()
        except OSError as error:
            raise Failure(f"the game took no message: {error}\n{self.tail()}") from error

    def next_message(self, timeout):
        """Returns the next JSON object, skipping blank lines."""
        deadline = time.monotonic() + timeout
        while True:
            try:
                line = self._lines.get(timeout=max(0, deadline - time.monotonic()))
            except queue.Empty:
                raise Failure(f"no MCP message arrived\n{self.tail()}") from None
            require(line is not None, f"standard output closed before a message\n{self.tail()}")
            if line.strip():
                try:
                    return json.loads(line)
                except json.JSONDecodeError as error:
                    raise Failure(f"standard output was not JSON: {line!r}\n{self.tail()}") from error

    def request(self, method, params=None, timeout=None):
        """Sends one request and returns its result. Only the game's notices may come before the answer."""
        self.next_id += 1
        message = {"jsonrpc": "2.0", "id": self.next_id, "method": method}
        if params is not None:
            message["params"] = params
        self.send(message)
        deadline = time.monotonic() + (timeout or self.step_timeout)
        answer = self.next_message(deadline - time.monotonic())
        while answer.get("method"):
            answer = self.next_message(deadline - time.monotonic())
        require(answer.get("id") == self.next_id, f"{method} answered {answer}")
        require("error" not in answer, f"{method} failed: {answer.get('error')}\n{self.tail()}")
        return answer.get("result") or {}

    def initialize(self, name, timeout=START_TIMEOUT):
        """Opens the session under a client's name and keeps what the server says of itself."""
        started = self.request("initialize", {
            "protocolVersion": PROTOCOL, "capabilities": {}, "clientInfo": {"name": name, "version": "0"}}, timeout)
        require(started.get("protocolVersion") == PROTOCOL, f"protocol is {started.get('protocolVersion')}")
        self.server = started.get("serverInfo") or {}
        self.send({"jsonrpc": "2.0", "method": "notifications/initialized"})

    def require_tools(self, *wanted):
        """Raises Failure unless the server lists every one of those tools."""
        names = {tool.get("name") for tool in self.request("tools/list").get("tools", [])}
        missing = [name for name in wanted if name not in names]
        require(not missing, f"tools lack {missing}; have {sorted(names)}")

    def _call(self, name, arguments, timeout):
        params = {"name": name}
        if arguments is not None:
            params["arguments"] = arguments
        return self.request("tools/call", params, timeout)

    def call(self, name, arguments=None, timeout=None):
        """Calls one tool and returns its result. A tool error fails the check."""
        result = self._call(name, arguments, timeout)
        require(not result.get("isError"), f"{name} failed: {text_of(result)}\n{self.tail()}")
        return result

    def tool(self, name, arguments=None, timeout=None):
        """Calls one tool and returns its text parsed as JSON. A tool error fails the check."""
        return body_of(self.call(name, arguments, timeout))

    def try_tool(self, name, arguments=None, timeout=None):
        """Calls one tool and returns its text parsed as JSON, or {"_error": text} for a tool error."""
        result = self._call(name, arguments, timeout)
        return {"_error": text_of(result)} if result.get("isError") else body_of(result)

    def automation(self, name):
        """Returns the client of the game's automation endpoint, which says hello under that name the first time."""
        if self._automation is None:
            endpoint = automation.wait_endpoint(self.endpoint_file, self.process, self.tail)
            require(endpoint.get("address", "").startswith("127.0.0.1:") and endpoint.get("token"),
                    f"the endpoint file names the address {endpoint.get('address')!r}, or holds no token")
            self._automation = automation.connect(endpoint, name)
        return self._automation

    def skirmish(self, name):
        """Starts a skirmish from the main menu, by the automation endpoint, and returns that endpoint's client."""
        client = self.automation(name)
        for screen, control in (("main_menu", "SINGLE"), ("single_player", "Skirmish"), ("skirmish", "Start")):
            automation.wait_screen(client, screen)
            automation.click_control(client, control, screen)
        automation.wait_screen(client, "match")
        return client

    def settled(self, timeout=SETTLE_TIMEOUT):
        """Waits until the match runs and returns its status.

        Placing a commander can pause the match for a moment.
        """
        deadline = time.monotonic() + timeout
        while True:
            status = self.tool("game.status")
            if status.get("in_match") is True and status.get("paused") is False and \
                    isinstance(status.get("speed"), int) and isinstance(status.get("tick"), int):
                return status
            require(time.monotonic() < deadline, f"the match did not settle: {status}\n{self.tail()}")
            time.sleep(0.2)

    def leave(self):
        """Asks the game to quit and waits until it has ended with status 0."""
        self.close_automation()
        quitting = self.tool("game.quit", timeout=END_TIMEOUT)
        require(quitting == {"quitting": True}, f"quit answered {quitting}")
        self.wait_end()

    def wait_end(self, timeout=END_TIMEOUT):
        """Waits until the game has ended by itself, with status 0."""
        try:
            code = self.process.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            raise Failure(f"the game did not end within {timeout} s\n{self.tail()}") from None
        require(code == 0, f"the game exited {code}\n{self.tail()}")

    def close_automation(self):
        """Closes the automation endpoint's client, if one was opened."""
        if self._automation is not None:
            self._automation.close()
            self._automation = None

    def stop(self):
        """Ends the game if it still runs. Its standard input stays open until then."""
        self.close_automation()
        if self.process.poll() is None:
            self.process.kill()
            try:
                self.process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                pass
        try:
            self.process.stdin.close()
        except OSError:  # what was written last never reached the game
            pass


def start(native, game_dir, workdir, name, *arguments, preferences=automation.PREFERENCES, label="",
          fark=False, muted=True, variables=None, timeout=START_TIMEOUT, step_timeout=STEP_TIMEOUT):
    """Starts a game that speaks MCP and returns its client, initialized under that name.

    preferences is the text of its preferences file. With fark it serves the
    automation endpoint too. label goes before the names of its preferences
    file, log folder and user folder, for a check that runs two games in one
    folder. variables is more of its environment. timeout is for its first answer
    and step_timeout for every other one.
    """
    workdir = Path(workdir).resolve()
    stored, log_dir, user_folder = (workdir / f"{label}{item}" for item in ("mcp.conf", "logs", "user"))
    stored.write_text(preferences, encoding="utf-8")
    log_dir.mkdir()
    user_folder.mkdir(exist_ok=True)
    endpoint_file = workdir / f"{label}endpoint" / "automation.json" if fark else None
    if fark:
        endpoint_file.parent.mkdir()
        arguments = ("--fark", "--fark-file", str(endpoint_file), *arguments)
    process = subprocess.Popen(
        [*native_offline.RUNNER, str(native), "--game-dir", str(Path(game_dir).resolve()), "--skip-intro",
         *(["--mute"] if muted else []), "--mcp", "--preferences-file", str(stored), "--log-dir", str(log_dir),
         "--user-folder", str(user_folder), *arguments],
        cwd=workdir, env=native_offline.quiet_environment(**(variables or {})),
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, errors="replace")
    client = Mcp(process, log_dir, endpoint_file, step_timeout)
    try:
        client.initialize(name, timeout)
    except BaseException:
        client.stop()
        raise
    return client


def run(name, check, **options):
    """Runs check(native, game_dir, folder) in a new folder and returns the process's exit status.

    What the check returns is printed after "ok". options are more command
    line options by name, each with its help; the check gets their values by
    those names.
    """
    parser = argparse.ArgumentParser()
    parser.add_argument("--native", required=True)
    parser.add_argument("--game-dir", required=True)
    parser.add_argument("--scratch-root", required=True, type=Path)
    for option, text in options.items():
        parser.add_argument("--" + option.replace("_", "-"), help=text)
    args = parser.parse_args()
    args.scratch_root.mkdir(parents=True, exist_ok=True)
    try:
        with tempfile.TemporaryDirectory(prefix=f"{name}-", dir=args.scratch_root) as folder:
            said = check(args.native, args.game_dir, Path(folder), **{option: getattr(args, option) for option in options})
    except (Failure, subprocess.SubprocessError, OSError, ValueError, http.client.HTTPException,
            zlib.error) as error:
        print(f"{name}: {error}", file=sys.stderr)
        return 1
    print(f"{name}: ok{f' {said}' if said else ''}")
    return 0


def text_of(result):
    """Returns the text of a tool result's first content block."""
    return (result.get("content") or [{}])[0].get("text") or ""


def body_of(result):
    """Parses a tool result's text as JSON."""
    raw = text_of(result)
    try:
        return json.loads(raw)
    except json.JSONDecodeError as error:
        raise Failure(f"a tool result was not JSON: {raw!r}") from error


def leaves(tree):
    """Returns the controls of a tree, groups left out, in the order the tree lists them."""
    found = []

    def walk(node):
        if node.get("group"):
            for child in node.get("children") or []:
                walk(child)
        else:
            found.append(node)

    for root in tree.get("roots") or []:
        walk(root)
    return found


def sample_names(tree):
    """Returns a short list of control names, for a failure."""
    return ", ".join([str(leaf["name"]) for leaf in leaves(tree) if leaf.get("name")][:24])


def screen_name(body):
    """Returns the screen a ui.screen, ui.tree or ui.wait answer names."""
    screen = body.get("screen") if isinstance(body, dict) else None
    return screen.get("screen") if isinstance(screen, dict) else screen


def tree_of(client):
    """Returns the control tree, checked to be an object."""
    tree = client.tool("ui.tree")
    require(isinstance(tree, dict), f"the tree is {type(tree).__name__}")
    return tree


def find_leaf(tree, wanted):
    """Returns the control of a name, compared ignoring ASCII case, or None. A visible one wins."""
    named = [leaf for leaf in leaves(tree) if str(leaf.get("name") or "").casefold() == wanted.casefold()]
    return next((leaf for leaf in named if leaf.get("visible")), named[0] if named else None)


def click(client, wanted):
    """Clicks a visible control, by the name as the tree spells it."""
    tree = tree_of(client)
    leaf = find_leaf(tree, wanted)
    require(leaf is not None and leaf.get("visible"), f"no visible control {wanted}; controls: {sample_names(tree)}")
    client.call("ui.click", {"name": leaf["name"]})


def press(client, chord):
    """Presses one chord and lets it go."""
    client.call("ui.key", {"chord": chord, "phase": "tap"})


def wait_screen(client, name, control=None, wait_ms=20000):
    """Waits until that screen is shown, with that control when one is named."""
    wanted = {"screen": name} if control is None else {"screen": name, "control": control}
    body = wait_for(client, wait_ms, **wanted)
    require(screen_name(body) == name, f"the screen is {screen_name(body)}, not {name}")


def wait_for(client, wait_ms=20000, **wanted):
    """Has the game wait for a screen, a control or both, and returns its answer."""
    # The answer may come late on a busy machine, long after the game's own limit.
    body = client.tool("ui.wait", dict(wanted, timeout_ms=wait_ms), wait_ms / 1000 + 100)
    require(body.get("ok") is True, f"waiting for {' '.join(wanted.values())} answered {body}")
    return body


def picture_of(client, **arguments):
    """Takes a picture of what the window shows and returns the bytes of its PNG."""
    content = client.call("capture.screenshot", dict(arguments, source="presented")).get("content") or []
    require(len(content) >= 2, f"a picture answered {content}")
    info, image = json.loads(content[0].get("text") or ""), content[1]
    require(image.get("type") == "image", f"the picture block is {image.get('type')}")
    require(image.get("mimeType") == "image/png", f"the picture type is {image.get('mimeType')}")
    require(info.get("source") == "presented", f"the picture source is {info.get('source')}")
    return base64.b64decode(image.get("data") or "")


def commander_of(units, other_than=None):
    """Returns the first commander of a list of units, or None: a unit whose type name ends in COM.

    other_than is a player whose own commander is passed over.
    """
    for unit in units:
        if str(unit.get("type") or "").upper().endswith("COM") and (other_than is None or unit.get("owner") != other_than):
            return unit
    return None
