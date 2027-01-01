#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that engine code calls each extension hook, and only through call_hook.

The hooks are the function pointers of the tables TREES names: the shell's
ShellExtension and the ShellSwitchHandler it returns, Total Annihilation's
Extension and the ReplayHooks an extension fills, and Kingdoms' Extension and
the WarRoomHooks it hands over. command_line::SwitchHandler is a name of
ShellSwitchHandler. Engine code calls them through call_hook
(oa/app/shell/hook_call.hpp), which catches what a hook throws, or through
the two calls built on it, which handle the error as the hook's documentation
says. This check fails when:

  - a hook has no entry in its tree's hook_call.hpp (OA_HOOK_ENTRY), or an
    entry names no hook;
  - a tree under src/ has a hook_call.hpp and TREES does not name it;
  - the documentation of a hook says it must not throw ("must not throw") and
    its entry is not must_not_throw, or the other way round
    (ShellSwitchHandler's hooks have no documentation of their own);
  - no engine code calls a hook: a hook of a game's table must be called in
    that game's app tree, one of the shell's in some app tree, and one that
    takes a ShellSession* in every game's;
  - engine code calls a hook pointer itself: a call such as
    `table.hook(table.context, ...)` or `(table.*hook)(...)` in a source
    under src/, comments and string literals left out, where `table` is a
    variable, parameter or member declared with the hook's table as its type
    anywhere under src/, or an `auto` one initialised from such a name in the
    same file.

Four kinds of source call hooks themselves and are not read: hook_call.hpp,
which holds call_hook; the sources TREES lists as combining a table's hooks,
which call each extension's own; the command line's parse
(command-line/src/command_line.cpp), which calls the SwitchHandler it is
given and is given only startup.cpp's guard, whose entries call the
extension's handler through call_hook; and the sources of network play's
extension (the app tree's netgame/), which call their own functions, as any
extension may. Tests (*_test.cpp) call hooks to test them and are not read
either. The names are matched as written, so a table reached through a
name of another type, or a hook pointer copied out of its table, is not
seen. Exit status is 1 when the check fails and 2 when a file cannot be
read. --self-test checks a small built-in tree.
"""
import argparse
import re
import sys
import tempfile
from pathlib import Path
from typing import NamedTuple

ROOT = Path(__file__).resolve().parents[1]


class Hook(NamedTuple):
    """A hook as its table declares it."""

    documentation: str
    in_session: bool  # it takes the ShellSession of the game that plays


class Tree(NamedTuple):
    """An app tree that declares hook tables and calls their hooks."""

    folder: str
    include: str  # under folder, where the headers below and hook_call.hpp are
    tables: dict  # each table and the header that declares it
    combining: tuple  # the sources under folder that call each extension's own hooks


SHELL = Tree(
    "src/app/shell", "include/oa/app/shell",
    {"ShellExtension": "extension.hpp", "ShellSwitchHandler": "extension.hpp"},
    ("include/oa/app/shell/extension_list.hpp", "src/extension_list.cpp"),
)
TOTALA = Tree(
    "src/totala/app", "include/oa/app",
    {"Extension": "extension.hpp", "ReplayHooks": "extension.hpp"},
    ("extension_list.cpp",),
)
KINGDOMS = Tree(
    "src/kingdoms/app", "include/oa/kingdoms/app",
    {"Extension": "extension.hpp", "WarRoomHooks": "war_room_hooks.hpp"},
    ("src/extensions.cpp",),
)
GAMES = (TOTALA, KINGDOMS)
TREES = (SHELL, *GAMES)
# The table whose hooks' documentation does not say which must not throw.
UNDOCUMENTED_TABLES = ("ShellSwitchHandler",)
# A using-alias the engine still writes. A name declared with the alias
# belongs to the table.
TYPE_ALIASES = {
    "SwitchHandler": "ShellSwitchHandler",
}
# The invoker the self-test rewrites.
INVOKER_HEADER = Path("src/totala/app/include/oa/app/hook_call.hpp")
SOURCE_SUFFIXES = (".c", ".cc", ".cpp", ".h", ".hpp", ".inc", ".mm")

# A hook's declaration: a named pointer to a function whose parameters may
# hold one more (check_console's), default-initialised.
HOOK_RE = re.compile(r"\(\*(\w+)\)\s*\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)\s*\{\}\s*;")
# The parameter of a hook that every game's session calls.
SESSION_RE = re.compile(r"\bShellSession\s*\*")
ENTRY_RE = re.compile(r"^OA_HOOK_ENTRY\(\s*([\w:]+)\s*,\s*(\w+)\s*,\s*(\w+)\s*\)\s*;", re.M)
# A name of an expression: identifiers joined by . or ->.
NAME = r"[A-Za-z_]\w*(?:\s*(?:\.|->)\s*[A-Za-z_]\w*)*"
# An `auto` variable initialised from a name.
COPY_RE = re.compile(r"\bauto\s*[&*]*\s*([A-Za-z_]\w*)\s*=\s*(" + NAME + r")\s*;")
# A call through a member pointer: (table.*hook)(...).
MEMBER_POINTER_CALL_RE = re.compile(r"\(\s*(" + NAME + r")\s*(?:\.\*|->\*)\s*\w+\s*\)\s*\(")
# A guarded call of a hook: call_hook_or_raise<&Table::hook>(...).
GUARDED_CALL_RE = re.compile(
    r"\bcall_hook(?:_or_raise|_or_report)?\s*<\s*&\s*(?:\w+\s*::\s*)*?(\w+)\s*::\s*(\w+)\s*>"
)

# A comment, or a string or character literal, each up to the file's end when
# nothing closes it.
COMMENT_OR_LITERAL_RE = re.compile(
    r"""//[^\n]*|/\*(?:.*?\*/|.*\Z)|"(?:\\.|[^"\\])*(?:"|\\?\Z)|'(?:\\.|[^'\\])*(?:'|\\?\Z)""",
    re.S,
)
NOT_A_BREAK_RE = re.compile(r"[^\n]")


def strip_comments_and_strings(text):
    """Blanks comments and string and character literals, keeping line breaks."""
    def blank(match):
        found = match.group(0)
        if found[0] == "/":
            return NOT_A_BREAK_RE.sub(" ", found)
        return found[0] + NOT_A_BREAK_RE.sub(" ", found[1:-1]) + found[0]

    return COMMENT_OR_LITERAL_RE.sub(blank, text)


def struct_body(text, name):
    """Returns the body of `struct <name> {...};` in a header, or None."""
    short = name.split("::")[-1]
    match = re.search(r"^\s*struct\s+" + re.escape(short) + r"\s*\{", text, re.M)
    if not match:
        return None
    depth = 0
    for index in range(match.end() - 1, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[match.end():index]
    return None


def hooks_in(text, table):
    """Returns {name: Hook} from one struct, or None when it is absent."""
    body = struct_body(text, table)
    if body is None:
        return None
    hooks = {}
    last_end = 0
    for match in HOOK_RE.finditer(body):
        # The documentation is the comment block between the previous
        # declaration and this one.
        between = body[last_end:match.start()]
        documentation = " ".join(
            line.strip().lstrip("/").strip()
            for line in between.splitlines()
            if line.strip().startswith("//")
        )
        hooks[match.group(1)] = Hook(documentation, SESSION_RE.search(match.group(0)) is not None)
        last_end = match.end()
    return hooks


def tree_tables(root, tree):
    """Returns {table: {name: Hook}} for one tree."""
    tables = {}
    for table, filename in tree.tables.items():
        header = root / tree.folder / tree.include / filename
        hooks = hooks_in(header.read_text(encoding="utf-8"), table)
        if hooks is None:
            raise ValueError(f"{header.relative_to(root).as_posix()}: struct {table} not found")
        tables[table] = hooks
    return tables


def hook_entries(text):
    """Returns {(table, hook): handling} from one hook_call.hpp."""
    return {(m.group(1), m.group(2)): m.group(3) for m in ENTRY_RE.finditer(text)}


def direct_call_pattern(hook_names):
    """Returns the pattern of a call of one of the hooks with its table's context."""
    names = "|".join(sorted(map(re.escape, hook_names)))
    return re.compile(
        "(" + NAME + r")\s*(?:\.|->)\s*(" + names + r")\s*\(\s*\1\s*(?:\.|->)\s*context\b"
    )


def called_name_pattern(hook_names):
    """Returns the pattern of the end of such a call's name, which every source with one holds.

    It is quick to search for, where direct_call_pattern tries each name of a source.
    """
    names = "|".join(sorted(map(re.escape, hook_names)))
    return re.compile(r"(?:\.|->)\s*(?:" + names + r")\s*\(")


def last_name(expression):
    """Returns the last identifier of a name such as runtime.extension_."""
    return re.split(r"\s*(?:\.|->)\s*", expression.strip())[-1]


def table_names(texts, tables):
    """Returns {table: the names declared with it as their type} across sources.

    A declaration names the table's type, with or without namespaces, const,
    & or *. A member declared in one file is used in others, so these names
    count in every file.
    """
    names = {table: set() for table in tables}
    for table in tables:
        shorts = [table.split("::")[-1]]
        for alias, canonical in TYPE_ALIASES.items():
            if canonical == table:
                shorts.append(alias)
        shorts.sort(key=len, reverse=True)
        declared = re.compile(
            r"(?<![\w:])(?:[\w]+::)*(?:" + "|".join(map(re.escape, shorts))
            + r")\b\s*(?:const\b\s*)?[&*]*\s*(?:const\b\s*)?([A-Za-z_]\w*)\s*[;,)={\[]"
        )
        for text in texts:
            if not any(short in text for short in shorts):
                continue
            names[table].update(m.group(1) for m in declared.finditer(text))
    return names


def with_copies(names, text):
    """Returns table_names' names with those one source copies from them.

    An `auto` declaration initialised from a table's name, or from another
    copy, joins that table. No member can be `auto`, so a copy counts in its
    own file only: elsewhere the same name is another variable.
    """
    copies = [(m.group(1), last_name(m.group(2))) for m in COPY_RE.finditer(text)]
    result = {}
    for table, declared in names.items():
        known = set(declared)
        grew = True
        while grew:
            grew = False
            for copy, source in copies:
                if source in known and copy not in known:
                    known.add(copy)
                    grew = True
        result[table] = known
    return result


def is_test(relative):
    """Tells whether a source belongs to tests, whose calls the game does not make."""
    return "/tests/" in relative or Path(relative).stem.endswith("_test")


def source_files(root, exempt, exempt_directories):
    """Yields (relative path, path, whether it is read for calls) for each source under src/."""
    for path in sorted((root / "src").rglob("*")):
        if not path.is_file() or path.suffix not in SOURCE_SUFFIXES:
            continue
        relative = path.relative_to(root).as_posix()
        read = not (
            relative in exempt
            or relative.startswith(exempt_directories)
            or path.stem.endswith("_test")
        )
        yield relative, path, read


def entry_problems(where, tables, entries):
    """Returns what is wrong with one hook_call.hpp's entries, one line each."""
    problems = []
    for table, hooks in tables.items():
        for hook, declared in hooks.items():
            handling = entries.get((table, hook))
            if handling is None:
                problems.append(f"{where}: {table}::{hook} has no OA_HOOK_ENTRY")
                continue
            if table in UNDOCUMENTED_TABLES:
                continue
            says_must_not = "must not throw" in declared.documentation
            if says_must_not != (handling == "must_not_throw"):
                problems.append(
                    f"{where}: {table}::{hook} is {handling}, but its documentation "
                    + ("says" if says_must_not else "does not say")
                    + " it must not throw"
                )
    for table, hook in sorted(entries):
        if hook not in tables.get(table, {}):
            problems.append(f"{where}: the entry {table}::{hook} names no hook")
    return problems


def uncalled_hooks(tables, calls):
    """Returns the hooks no engine code calls, one line each.

    tables is {tree: {table: hooks}}; calls holds the (tree, table, hook) of
    every guarded call in a game's app tree.
    """
    problems = []
    for tree in TREES:
        for table, hooks in tables[tree.folder].items():
            for hook, declared in hooks.items():
                callers = [g for g in GAMES if (g.folder, table, hook) in calls]
                if tree in GAMES:
                    missing = [] if tree in callers else [tree]
                elif declared.in_session:
                    missing = [game for game in GAMES if game not in callers]
                else:
                    missing = [] if callers else [GAMES[0]]
                for game in missing:
                    problems.append(f"{game.folder}: no engine code calls {table}::{hook}")
    return problems


def check(root):
    """Returns the problems found under root, one line each."""
    problems = []
    tables = {}
    exempt = set()
    exempt_directories = []
    for tree in TREES:
        tables[tree.folder] = tree_tables(root, tree)
        invoker = f"{tree.folder}/{tree.include}/hook_call.hpp"
        entries = hook_entries((root / invoker).read_text(encoding="utf-8"))
        problems += entry_problems(invoker, tables[tree.folder], entries)
        exempt.add(invoker)
        exempt.update(f"{tree.folder}/{source}" for source in tree.combining)
        exempt.add(f"{tree.folder}/command-line/src/command_line.cpp")
        exempt_directories.append(f"{tree.folder}/netgame/")
    for path in sorted((root / "src").rglob("hook_call.hpp")):
        relative = path.relative_to(root).as_posix()
        if relative not in exempt:
            problems.append(f"{relative}: TREES names no tree with this header")
    merged = {}
    for of_tree in tables.values():
        for table, hooks in of_tree.items():
            merged.setdefault(table, {}).update(hooks)
    sources = [
        (relative, strip_comments_and_strings(path.read_text(encoding="utf-8", errors="replace")), read)
        for relative, path, read in source_files(root, exempt, tuple(exempt_directories))
    ]
    declared = table_names([text for _, text, _ in sources], merged)
    patterns = {table: direct_call_pattern(hooks) for table, hooks in merged.items() if hooks}
    called = {table: called_name_pattern(hooks) for table, hooks in merged.items() if hooks}
    calls = set()
    for relative, text, read in sources:
        for game in GAMES:
            if relative.startswith(game.folder + "/") and not is_test(relative):
                calls.update(
                    (game.folder, TYPE_ALIASES.get(m.group(1), m.group(1)), m.group(2))
                    for m in GUARDED_CALL_RE.finditer(text)
                )
        if not read:
            continue
        likely = [table for table in patterns if called[table].search(text)]
        through_member = ".*" in text or "->*" in text
        if not likely and not through_member:
            continue
        names = with_copies(declared, text)
        all_names = set().union(*names.values())
        found = []
        for table in likely:
            found += [m for m in patterns[table].finditer(text) if last_name(m.group(1)) in names[table]]
        if through_member:
            found += [
                m
                for m in MEMBER_POINTER_CALL_RE.finditer(text)
                if last_name(m.group(1)) in all_names
            ]
        for match in sorted(found, key=lambda m: m.start()):
            line = text.count("\n", 0, match.start()) + 1
            what = " ".join(match.group(0).split())
            problems.append(
                f"{relative}:{line}: calls a hook pointer itself ({what}); call it through "
                "call_hook, call_hook_or_raise or call_hook_or_report (hook_call.hpp)"
            )
    return problems + uncalled_hooks(tables, calls)


KINGDOMS_GOOD = "src/kingdoms/app/src/runtime_good.cpp"
SELF_TEST_TREE = {
    "src/totala/app/include/oa/app/extension.hpp": """
struct ReplayHooks {
    void* context{};
    /// Steps. It must not throw.
    bool (*step)(void* context){};
};
struct Extension {
    void* context{};
    /// Starts.
    void (*startup)(void* context, Runtime& runtime){};
    /// Sets the speed. It must not throw.
    void (*speed_changed)(void* context, Runtime& runtime, uint16_t speed){};
    /// Checks lines.
    void (*check_console)(
        void* context, Runtime& runtime, void (*enter_line)(void* user, const char* line), void* user
    ){};
};
""",
    "src/totala/app/command-line/include/oa/app/command_line.hpp": """
struct SwitchHandler {
    void* context{};
    int (*take)(void* context, char letter, const SwitchArguments* arguments, uint32_t* effects){};
};
""",
    "src/app/shell/include/oa/app/shell/extension.hpp": """
struct ShellSwitchHandler {
    void* context{};
    int (*take)(void* context, char letter, const void* arguments, uint32_t* effects){};
};
struct ShellExtension {
    void* context{};
    /// Checks the options.
    void (*check_options)(void* context){};
    /// Starts a session.
    void (*startup)(void* context, ShellSession* session){};
    /// The player paused.
    void (*paused)(
        void* context, ShellSession* session, bool on
    ){};
};
""",
    "src/app/shell/include/oa/app/shell/hook_call.hpp": """
OA_HOOK_ENTRY(ShellExtension, check_options, raise);
OA_HOOK_ENTRY(ShellExtension, startup, raise);
OA_HOOK_ENTRY(ShellExtension, paused, raise);
OA_HOOK_ENTRY(ShellSwitchHandler, take, raise);
""",
    "src/app/shell/include/oa/app/shell/extension_list.hpp": "void f() { (e.table.*hook)(e.table.context); }\n",
    "src/totala/app/include/oa/app/hook_call.hpp": """
OA_HOOK_ENTRY(Extension, startup, raise);
OA_HOOK_ENTRY(Extension, speed_changed, must_not_throw);
OA_HOOK_ENTRY(Extension, check_console, raise);
OA_HOOK_ENTRY(ReplayHooks, step, must_not_throw);
void call() { table.startup(table.context, runtime); }
""",
    "src/totala/app/extension_list.cpp": "void f() { (e.table.*hook)(e.table.context); e.startup(e.context); }\n",
    "src/totala/app/netgame/extension.cpp": "void f() { replay.step(replay.context); }\n",
    "src/totala/app/runtime_test.cpp": "void f() { extension.startup(extension.context, r); }\n",
    "src/totala/app/runtime_good.cpp": """
// extension_.startup(extension_.context, *this) in a comment
const char* text = "extension_.startup(extension_.context, *this)";
void f() {
    call_hook_or_raise<&Extension::startup>(extension_, *this);
    call_hook_or_report<&Extension::speed_changed>(extension_, report, *this, 3);
    call_hook_or_raise<&oa::app::Extension::check_console>(
        extension_, *this, enter, nullptr);
    call_hook_or_report<&ReplayHooks::step>(replay_, report);
    call_hook_or_raise<&ShellExtension::check_options>(shell_);
    call_hook_or_raise<&ShellExtension::startup>(shell_, &session_);
    call_hook_or_raise<&ShellExtension::paused>(shell_, &session_, true);
    call_hook<&command_line::SwitchHandler::take>(*handler, error, 'x', nullptr, nullptr);
    match_->state();
    probe.startup(context, runtime);
}
""",
    "src/totala/app/include/oa/app/runtime.hpp": "class Runtime {\n    Extension extension_;\n};\n",
    "src/totala/app/runtime_other.cpp": """
void f(const command_line::SwitchHandler* handler, const ReplayHooks& replay, Extension table) {
    const auto& chosen = runtime.extension_;
    meteor.step(meteor.context);
    reader.close(reader.context);
    (missions.*handler_of)();
}
""",
    "src/totala/app/runtime_bad.cpp": """
void f() {
    extension_.startup(extension_.context, *this);
    runtime.extension_.speed_changed(
        runtime.extension_.context, runtime, 3);
    handler->take(handler->context, 'x', nullptr, nullptr);
    if (!replay.step(replay.context)) return;
    (table.*hook)(table.context);
    const auto& copied = runtime.extension_;
    const auto extension = copied;
    extension.check_console(extension.context, runtime, enter, nullptr);
}
""",
    # runtime_other.cpp copies a table to `chosen`, and sections_owner.cpp
    # copies its own `chosen` to `section`: neither is a table here.
    "src/data/sections.cpp": """
void f(const Reader* section) {
    section->startup(section->context, 1);
    chosen->startup(chosen->context, 1);
}
""",
    "src/data/sections_owner.cpp": """
void f() {
    auto& section = chosen;
}
""",
    "src/kingdoms/app/include/oa/kingdoms/app/extension.hpp": """
struct Extension {
    void* context{};
    /// Begins. It must not throw.
    void (*begin)(void* context){};
};
""",
    "src/kingdoms/app/include/oa/kingdoms/app/war_room_hooks.hpp": """
struct WarRoomHooks {
    void* context{};
    /// Leaves.
    void (*leave)(void* context){};
};
""",
    "src/kingdoms/app/include/oa/kingdoms/app/hook_call.hpp": """
OA_HOOK_ENTRY(Extension, begin, must_not_throw);
OA_HOOK_ENTRY(WarRoomHooks, leave, raise);
""",
    "src/kingdoms/app/runtime_bad.cpp": """
void f() {
    extension_.begin(extension_.context);
}
""",
    KINGDOMS_GOOD: """
void f() {
    call_hook_or_report<&Extension::begin>(extension_, report);
    call_hook_or_raise<&WarRoomHooks::leave>(war_room_);
    call_hook_or_raise<&oa::app::ShellExtension::startup>(shell_, &session_);
    call_hook_or_raise<&oa::app::ShellExtension::paused>(shell_, &session_, true);
}
""",
}


def self_test():
    with tempfile.TemporaryDirectory() as scratch:
        root = Path(scratch)
        for relative, text in SELF_TEST_TREE.items():
            path = root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
        problems = check(root)
        lines = sorted(
            int(p.split(":")[1]) for p in problems if p.startswith("src/totala/app/runtime_bad.cpp:")
        )
        expected_bad = [3, 4, 6, 7, 8, 11]
        failures = []
        if lines != expected_bad:
            failures.append(f"direct calls found on lines {lines}, expected {expected_bad}")
        kingdoms = [p for p in problems if p.startswith("src/kingdoms/app/runtime_bad.cpp:")]
        if len(kingdoms) != 1 or "begin" not in kingdoms[0]:
            failures.append(f"kingdoms direct call: {kingdoms}")
        others = [
            p for p in problems
            if not p.startswith("src/totala/app/runtime_bad.cpp:")
            and not p.startswith("src/kingdoms/app/runtime_bad.cpp:")
        ]
        if others:
            failures.append("unexpected problems: " + "; ".join(others))
        # A hook with no entry, an entry with no hook, and a handling that
        # disagrees with the documentation.
        header = root / INVOKER_HEADER
        header.write_text(
            SELF_TEST_TREE[INVOKER_HEADER.as_posix()]
            .replace("OA_HOOK_ENTRY(Extension, startup, raise);\n", "")
            .replace("speed_changed, must_not_throw", "speed_changed, report")
            + "OA_HOOK_ENTRY(Extension, frame, raise);\n",
            encoding="utf-8",
        )
        problems = [p for p in check(root) if p.startswith(INVOKER_HEADER.as_posix())]
        for needle in (
            "Extension::startup has no OA_HOOK_ENTRY",
            "Extension::speed_changed is report, but its documentation says it must not throw",
            "the entry Extension::frame names no hook",
        ):
            if not any(needle in p for p in problems):
                failures.append(f"missing problem: {needle}")
        if len(problems) != 3:
            failures.append(f"expected 3 entry problems, found {problems}")
        header.write_text(SELF_TEST_TREE[INVOKER_HEADER.as_posix()], encoding="utf-8")
        # Kingdoms calls nothing any more. Total Annihilation still calls the
        # shell's hooks, so of these only the session's are missing. What a test
        # calls does not count.
        calls = (root / KINGDOMS_GOOD).read_text(encoding="utf-8")
        (root / KINGDOMS_GOOD).write_text("void f() {}\n", encoding="utf-8")
        fixture = root / "src/kingdoms/app/tests/fixture.cpp"
        fixture.parent.mkdir()
        fixture.write_text(calls, encoding="utf-8")
        uncalled = sorted(p for p in check(root) if "no engine code calls" in p)
        expected = [
            "src/kingdoms/app: no engine code calls Extension::begin",
            "src/kingdoms/app: no engine code calls ShellExtension::paused",
            "src/kingdoms/app: no engine code calls ShellExtension::startup",
            "src/kingdoms/app: no engine code calls WarRoomHooks::leave",
        ]
        if uncalled != expected:
            failures.append(f"uncalled hooks found: {uncalled}, expected {expected}")
    for failure in failures:
        print(f"self-test: {failure}", file=sys.stderr)
    if failures:
        return 1
    print("check_hook_calls self-test: ok")
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    parser.add_argument("--root", type=Path, default=ROOT, help="the engine's source tree")
    parser.add_argument("--self-test", action="store_true", help="check a small built-in tree")
    arguments = parser.parse_args(argv)
    if arguments.self_test:
        return self_test()
    try:
        problems = check(arguments.root)
    except (OSError, ValueError) as error:
        print(f"check_hook_calls: {error}", file=sys.stderr)
        return 2
    for problem in problems:
        print(problem, file=sys.stderr)
    if problems:
        return 1
    print("check_hook_calls: every hook is called, and through call_hook")
    return 0


if __name__ == "__main__":
    sys.exit(main())
