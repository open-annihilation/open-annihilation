#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Move every module that belongs to Total Annihilation alone under src/totala.

layout.py runs this pass for --check, --apply and --self-test. It reads
tiers.txt: each file whose most specific row says totala moves from src/<x> to
src/totala/<x>. A shared module inside a moving one (src/app/shell in src/app)
stays where it is. Folders alone change: include paths, namespaces and target
names do not. src/boneyards is left out: its totala modules belong to that
extension's own tree.

--apply works in two runs, so that the move can be a commit of its own. The
first moves the files as they are and rewrites the paths that the other files
name; the second rewrites the paths the moved files name. Each path a text
names is compared with the tree: one that names what moved, and nothing that
stayed, is rewritten. These are read:

  - a path written whole, src/sim/air/src/flight.cpp, after any root;
  - a Python path joined from quoted pieces, ROOT / "src" / "sim" / "air";
  - the target of a Markdown link and a `../` path in backquotes, relative to
    their file;
  - the module names of tiers.txt and layout-baseline.json, and the folders
    the root's build files name, where src/app is the module.

The name of a folder that holds both what moved and what stayed (src/app)
says nothing elsewhere: --check --verbose lists those lines for a reader.

On a tree already moved, --check passes when no totala module sits outside
src/totala and no file names a path that moved.
"""
import json
import posixpath
import re
from collections import namedtuple
from pathlib import Path

GAME = "totala"
GAME_ROOT = f"src/{GAME}"
# Trees whose totala modules stay where they are.
KEPT_TREES = ("src/boneyards",)
TIERS_NAME = "tools/layout/tiers.txt"
BASELINE_NAME = "tools/layout-baseline.json"
# This folder's own files hold made-up trees and the first pass's table.
TOOL_DIRECTORY = "tools/layout/"
# Files that sort their paths, so a rewritten key takes its new place.
SORTED_COUNTS = "tools/style-baseline.json"
BINARY_PROBE_BYTES = 8192
TOKEN_RE = re.compile(r"(?<![\w.-])src/[\w./+-]*\w")
# The path pieces of "src" / "app" or "src", "app", and what joins them.
PIECES_RE = re.compile(r"""(?P<quote>["'])src(?P=quote)(?P<join>\s*[/,]\s*)(?P<rest>(["'])[\w.-]+\4(?:\s*[/,]\s*(["'])[\w.-]+\5)*)""")
# What follows a path's name when a variable or a pattern writes the rest of it.
CUT_MARKS = ("$", "*", "{", "\\")
PIECE_RE = re.compile(r"""["']([\w.-]+)["']""")
# A Markdown link's target, and a path from the file's own folder in backquotes.
LINK_RE = re.compile(r"(\]\(|`(?=\.\./))([^)#\s`]+)")

Mention = namedtuple("Mention", "path line name")


def covering_tier(path, tiers):
    """Return the tier of the most specific row that is path or holds it."""
    while path:
        if path in tiers:
            return tiers[path]
        path = posixpath.dirname(path)
    return None


def read_tiers(text):
    """Return {directory: tier} of a tiers.txt."""
    rows = {}
    for line in text.splitlines():
        words = line.split("#", 1)[0].split()
        if len(words) == 2:
            rows[words[0]] = words[1]
    return rows


def folders_of(paths):
    """Return every folder that holds one of the paths, at any depth."""
    found = set()
    for path in paths:
        folder = posixpath.dirname(path)
        while folder and folder not in found:
            found.add(folder)
            folder = posixpath.dirname(folder)
    return found


class Move:
    """The pass over one tree: what moves, and what each file says afterwards."""

    def __init__(self, files, read):
        """Takes the tracked files, relative to the root, and a function that returns a file's text or None."""
        self.files = sorted(files)
        self.read = read
        self.tiers = read_tiers(read(TIERS_NAME) or "")
        self.moves = {}
        for path in self.files:
            if not path.startswith("src/") or path.startswith(GAME_ROOT + "/") or \
                    any(path.startswith(tree + "/") for tree in KEPT_TREES):
                continue
            if covering_tier(path, self.tiers) == GAME:
                self.moves[path] = GAME_ROOT + path[len("src"):]
        self.problems = [f"{old} would move onto {new}, which exists" for old, new in self.moves.items()
                         if new in set(self.files)]
        after = {self.moves.get(path, path) for path in self.files}
        # Every file under src/totala and the path it had, whether this run
        # moves it or an earlier one did.
        self.old_of = {path: "src" + path[len(GAME_ROOT):] for path in after if path.startswith(GAME_ROOT + "/")}
        stayed = after - set(self.old_of)
        self.stayed = stayed | folders_of(stayed)
        self.moved = set(self.old_of.values()) | folders_of(self.old_of.values())
        self.present = after | folders_of(after)
        self.modules = {"src" + row[len(GAME_ROOT):] if row.startswith(GAME_ROOT + "/") else row
                        for row, tier in self.tiers.items()
                        if tier == GAME and not any(row.startswith(tree + "/") for tree in KEPT_TREES)}
        # The lines that name a folder found on both sides.
        self.shared_names = []

    def renamed(self, path, module=False, cut=False):
        """Return a path as the moved tree names it, or None when it says the right thing already.

        The deepest file or folder the path names decides; what follows it is
        a name the tree does not hold, such as a pattern. module says that a
        module's folder stands for the module. cut says that a variable or a
        pattern ends the name, so the paths that start with it decide.
        """
        if cut and path not in self.moved and path not in self.stayed:
            if any(old.startswith(path) for old in self.moved) and \
                    not any(name.startswith(path) for name in self.stayed):
                return GAME_ROOT + path[len("src"):]
        known = path
        while known and known not in self.moved and known not in self.stayed:
            known = posixpath.dirname(known)
        if known not in self.moved:
            return None
        if known in self.stayed and not (module and known == path and known in self.modules):
            return None
        return GAME_ROOT + path[len("src"):]

    def rewrite(self, path, text):
        """Return the text of a file, by its path before this run, with the paths it names brought up to date."""
        here = self.moves.get(path, path)
        if path in (TIERS_NAME, BASELINE_NAME):
            return self.rewrite_module_names(path, text)
        if path.endswith(".md"):
            text = LINK_RE.sub(lambda match: match.group(1) + self.relink(here, match.group(2)), text)
        # Once the modules have moved, src/app is the folder the shared ones are in.
        root_build = bool(self.moves) and (path == "CMakeLists.txt" or path.startswith("cmake/"))
        folder = posixpath.dirname(here)

        def whole(match):
            token = match.group(0)
            if path.endswith(".md") and text[match.start() - 1:match.start()] == "/":
                link = re.search(r"(?:\.\./)+$", text[max(0, match.start() - 64):match.start()])
                if link and posixpath.normpath(posixpath.join(folder, link.group(0) + token)) in self.present:
                    return token
            new = self.renamed(token, root_build, text[match.end():match.end() + 1] in CUT_MARKS)
            if new is None:
                if token in self.moved and token in self.stayed and token in self.modules:
                    self.shared_names.append(Mention(here, text.count("\n", 0, match.start()) + 1, token))
                return token
            return new

        def pieces(match):
            joined = "src/" + "/".join(PIECE_RE.findall(match.group("rest")))
            if self.renamed(joined) is None:
                return match.group(0)
            quote, join = match.group("quote"), match.group("join")
            return f"{quote}src{quote}{join}{quote}{GAME}{quote}{join}{match.group('rest')}"

        text = PIECES_RE.sub(pieces, TOKEN_RE.sub(whole, text))
        if path == SORTED_COUNTS:
            data = json.loads(text)
            data["counts"] = dict(sorted(data["counts"].items()))
            text = json.dumps(data, indent=1) + "\n"
        return text

    def rewrite_module_names(self, path, text):
        """Rewrite the module names of tiers.txt's rows or the layout baseline's entries."""
        def new_name(name):
            return GAME_ROOT + name[len("src"):] if name in self.modules else name

        if path == TIERS_NAME:
            return re.sub(r"(?m)^(src/\S+)(?=\s+" + GAME + r"\b)", lambda match: new_name(match.group(1)), text)
        return re.sub(r'(?<=")src/[^"]+(?=")', lambda match: new_name(match.group(0)), text)

    def relink(self, here, target):
        """Return a Markdown link's target as the file at here must write it."""
        if "://" in target or target.startswith(("/", "mailto:")):
            return target
        tail = "/" if target.endswith("/") else ""
        if posixpath.normpath(posixpath.join(posixpath.dirname(here), target)) in self.present:
            return target
        old = self.old_of.get(here, here)
        named = posixpath.normpath(posixpath.join(posixpath.dirname(old), target))
        new = self.renamed(named, module=True) or named
        if new not in self.present:
            return target
        return posixpath.relpath(new, posixpath.dirname(here)) + tail

    def outdated(self):
        """Yield (path before this run, text) of every file that names a path which moved."""
        for path in self.files:
            if path.startswith(TOOL_DIRECTORY) and path != TIERS_NAME:
                continue
            text = self.read(path)
            if text is None:
                continue
            new = self.rewrite(path, text)
            if new != text:
                yield path, new


def reader(root):
    """Return a function that reads a tracked text file below root, or None for a binary one."""
    def read(path):
        file = root / path
        if file.is_symlink() or not file.is_file():
            return None
        data = file.read_bytes()
        if b"\0" in data[:BINARY_PROBE_BYTES]:
            return None
        try:
            return data.decode("utf-8")
        except UnicodeDecodeError:
            return None
    return read


def run(layout, root, apply, verbose, allow_dirty):
    """Check the tree against the pass, or perform its next run; return the exit status."""
    root = Path(root).resolve()
    files = [path for path in layout.git(root, "ls-files", "-z").split("\0") if path]
    if apply and not allow_dirty and layout.git(root, "status", "--porcelain", "--untracked-files=no").strip():
        raise layout.LayoutError(f"{root} has uncommitted changes; commit or reset them first")
    move = Move(files, reader(root))
    if move.problems:
        raise layout.LayoutError("; ".join(move.problems))
    outdated = dict(move.outdated())
    if verbose:
        for mention in sorted(move.shared_names):
            print(f"note: {mention.path}:{mention.line}: {mention.name} names a folder on both sides")
    if not move.moves and not outdated:
        print(f"layout: {len(move.old_of)} files under {GAME_ROOT}; every {GAME} module is there and no file names "
              f"its old path")
        return 0
    if not apply:
        waiting = sum(1 for path in outdated if path in move.moves)
        print(f"layout: {len(move.moves)} files move to {GAME_ROOT}; {len(outdated) - waiting} files that stay and "
              f"{waiting} that move name a path that changes")
        if move.moves:
            return 0
        for path in outdated:
            print(f"layout: {path} names a path that moved to {GAME_ROOT}; run --apply")
        return 1
    # A moved file keeps its text in the run that moves it.
    written = {path: text for path, text in outdated.items() if path not in move.moves}
    for path, text in written.items():
        with open(root / path, "w", encoding="utf-8", newline="") as out:
            out.write(text)
    for old, new in sorted(move.moves.items()):
        (root / new).parent.mkdir(parents=True, exist_ok=True)
        (root / old).rename(root / new)
    for folder in sorted(folders_of(move.moves), key=len, reverse=True):
        if (root / folder).is_dir() and not any((root / folder).iterdir()):
            (root / folder).rmdir()
    layout.stage(layout.Area(layout.ENGINE, root, files, root, ""),
                 [*written, *move.moves, *move.moves.values()])
    left = len(outdated) - len(written)
    print(f"layout: moved {len(move.moves)} files and rewrote {len(written)}; staged"
          + (f". {left} moved files name paths that changed: commit, then run --apply again" if left else ""))
    return 0


# A tree before the pass, and what the two runs make of each file.
BEFORE = {
    TIERS_NAME: "# src/app totala\nsrc/app totala\nsrc/app/shell shared\nsrc/boneyards/extension totala\n"
                "src/sim/air totala\nsrc/sim/sight shared\n",
    BASELINE_NAME: '{"tier_exceptions": [{"from": "src/app/shell", "to": "src/app"}]}\n',
    SORTED_COUNTS: '{\n "counts": {\n  "src/app/main.cpp": {},\n  "src/sim/sight/a.cpp": {}\n }\n}\n',
    "cmake/a.cmake": 'set(app "${CMAKE_CURRENT_LIST_DIR}/../src/app")\n',
    "CMakeLists.txt": "add_subdirectory(src/app)\nadd_subdirectory(src/app/shell)\n"
                      "target_include_directories(x PUBLIC src/app)\nadd_library(x src/app/main.cpp src/app/ma${y}.cpp)\n"
                      "list(FILTER x EXCLUDE REGEX src/app/main\\\\.cpp)\n",
    "docs/a.md": "[main](../src/app/main.cpp), `src/app`, [air](../src/sim/air/), `src/sim/air/src/*.cpp`\n",
    "tools/a.py": 'A = ROOT / "src" / "app" / "main.cpp"\nB = ROOT / "src" / "app" / "shell"\nC = ("src", "sim", "air")\n',
    "src/app/CMakeLists.txt": "add_library(oa-app main.cpp)\n",
    "src/app/README.md": "[shell](shell/README.md), [air](../sim/air/README.md), [docs](../../docs/a.md), [m](main.cpp)\n",
    "src/app/main.cpp": "// src/app/main.cpp, src/app/shell/README.md\n",
    "src/app/shell/README.md": "[app](../README.md), `../README.md`\n",
    "src/boneyards/extension/a.cpp": "// src/sim/air/README.md\n",
    "src/sim/air/README.md": "[app](../../app/README.md) and [sight](../sight/a.cpp)\n",
    "src/sim/sight/a.cpp": "",
}
AFTER = {
    TIERS_NAME: "# src/app totala\nsrc/totala/app totala\nsrc/app/shell shared\nsrc/boneyards/extension totala\n"
                "src/totala/sim/air totala\nsrc/sim/sight shared\n",
    BASELINE_NAME: '{"tier_exceptions": [{"from": "src/app/shell", "to": "src/totala/app"}]}\n',
    SORTED_COUNTS: '{\n "counts": {\n  "src/sim/sight/a.cpp": {},\n  "src/totala/app/main.cpp": {}\n }\n}\n',
    "cmake/a.cmake": 'set(app "${CMAKE_CURRENT_LIST_DIR}/../src/totala/app")\n',
    "CMakeLists.txt": "add_subdirectory(src/totala/app)\nadd_subdirectory(src/app/shell)\n"
                      "target_include_directories(x PUBLIC src/totala/app)\n"
                      "add_library(x src/totala/app/main.cpp src/totala/app/ma${y}.cpp)\n"
                      "list(FILTER x EXCLUDE REGEX src/totala/app/main\\\\.cpp)\n",
    "docs/a.md": "[main](../src/totala/app/main.cpp), `src/app`, [air](../src/totala/sim/air/), "
                 "`src/totala/sim/air/src/*.cpp`\n",
    "tools/a.py": 'A = ROOT / "src" / "totala" / "app" / "main.cpp"\nB = ROOT / "src" / "app" / "shell"\n'
                  'C = ("src", "totala", "sim", "air")\n',
    "src/totala/app/CMakeLists.txt": BEFORE["src/app/CMakeLists.txt"],
    "src/totala/app/README.md": "[shell](../../app/shell/README.md), [air](../sim/air/README.md), "
                                "[docs](../../../docs/a.md), [m](main.cpp)\n",
    "src/totala/app/main.cpp": "// src/totala/app/main.cpp, src/app/shell/README.md\n",
    "src/app/shell/README.md": "[app](../../totala/app/README.md), `../../totala/app/README.md`\n",
    "src/boneyards/extension/a.cpp": "// src/totala/sim/air/README.md\n",
    "src/totala/sim/air/README.md": "[app](../../app/README.md) and [sight](../../../sim/sight/a.cpp)\n",
    "src/sim/sight/a.cpp": "",
}
# docs/a.md names src/app, a folder on both sides.
SHARED_NAMES = [Mention("docs/a.md", 1, "src/app")]


def self_test():
    """Run the pass on a small tree in memory; print what differs and return the exit status."""
    failures = []
    first = Move(BEFORE, BEFORE.get)
    changed = dict(first.outdated())
    if first.shared_names != SHARED_NAMES:
        failures.append(f"folders on both sides: {first.shared_names}")
    moved = {first.moves.get(path, path): text if path in first.moves else changed.get(path, text)
             for path, text in BEFORE.items()}
    second = Move(moved, moved.get)
    if second.moves:
        failures.append(f"the second run moves {sorted(second.moves)}")
    result = {**moved, **dict(second.outdated())}
    for path in sorted(set(AFTER) | set(result)):
        if result.get(path) != AFTER.get(path):
            failures.append(f"{path}: expected\n{AFTER.get(path)}got\n{result.get(path)}")
    again = [path for path, _ in Move(result, result.get).outdated()]
    if again:
        failures.append(f"a third run rewrites {again}")
    for failure in failures:
        print(f"game tree self-test: {failure}")
    if not failures:
        print(f"game tree self-test: {len(AFTER)} files as expected, and a further run changes nothing")
    return 1 if failures else 0
