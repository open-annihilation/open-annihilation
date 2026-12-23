#!/usr/bin/env python3
# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Check that shared code names no game, and that a game stays behind the seams.

The engine draws, shows its own interface and opens its window once, for
every game. A game reaches that code through the seams: scene::Frame,
GameRenderProfile, GameSurface, the camera's adapter and the shell's window.
The check reads the C++ and Objective-C sources under --root, with comments
left out, and fails on:

  game-header   an #include of a game's own header (oa/kingdoms/, oa/totala/,
                or a path into a game's folder) in shared code: src/present,
                src/ui/oa-layer, src/app/shell
  game-name     shared code, its tests left out, that names a game in an
                identifier (GameId::kingdoms, total_annihilation()) or holds
                a game's id as a string ("totala"). Shared code reads what
                differs between games from a seam and never asks which
                game runs
  window        a window or a window's renderer made in src/kingdoms. The
                shell's GameWindow makes them; a renderer over a surface in
                memory (SDL_CreateSoftwareRenderer) is no window's
  graphics-card a graphics API used in src/kingdoms: SDL's GPU, OpenGL,
                Vulkan and Metal calls, or such an API's header
  oa-screen     src/kingdoms, its tests left out, that draws an Open
                Annihilation screen itself: it includes the UI kit's or the
                painter's headers, calls a drawing function of the engine's
                dialogs, holds a settings overlay of its own, or derives a
                screen of the OA layer. Input events
                (oa/ui/kit/input.hpp) are not drawing
  fixture       an #include in src/app/tests/fixture-game of a header that is
                neither the fixture's own nor listed in FIXTURE_HEADERS. That
                game exists to show that the seams are all a game needs
  stale         an exception below that the tree no longer needs, or that
                allows more uses than there are: the list may only shrink

ALLOWED names each exception, how many uses it covers and why. The names are
matched as written, so a game reached through a name that does not say it is
not seen. Exit status is 1 when the check fails and 2 when the tree cannot be
read. --self-test checks small built-in trees.
"""
import argparse
import re
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SHARED = ("src/present", "src/ui/oa-layer", "src/app/shell")
KINGDOMS = "src/kingdoms"
FIXTURE = "src/app/tests/fixture-game"
SOURCE_SUFFIXES = frozenset({".c", ".cc", ".cpp", ".h", ".hpp", ".inc", ".m", ".mm"})

# Every use of the file is allowed: naming the games is the module's job.
ANY = None

# (rule, file): (uses, reason).
ALLOWED = {
    ("game-name", "src/app/shell/include/oa/app/shell/game_picker.hpp"):
        (ANY, "the picker offers each game by name"),
    ("game-name", "src/app/shell/src/game_picker.cpp"):
        (ANY, "the picker offers each game by name"),
    ("game-name", "src/app/shell/include/oa/app/shell/settings_folder.hpp"):
        (ANY, "the locator is told which game's folder it looks for"),
    ("game-name", "src/app/shell/include/oa/app/shell/extension.hpp"):
        (1, "ExtensionGame, the game an extension registers for"),
    ("game-name", "src/app/shell/include/oa/app/shell/game_starts.hpp"):
        (2, "the type of the Kingdoms folder options a start is handed"),
    ("game-name", "src/app/shell/src/tone_for_game.cpp"):
        (4, "picks the kit's tone set by game; the game's record should carry it"),
    ("game-name", "src/present/shader-packs/src/shader.cpp"):
        (1, "the game a pack that names none is for, part of the pack format"),
    ("game-name", "src/present/src/gaf_sprites.cpp"):
        (1, "Total Annihilation's sprite reader says which GAF rules it reads by"),
    ("game-header", "src/present/drawing/tests/contours_test.cpp"):
        (1, "the test holds the shared contours to both games' recorded lines"),
    ("oa-screen", "src/kingdoms/ui/touch/src/touch.cpp"):
        (1, "lays the shared touch HUD's picture over the game's 16-bit frame"),
}

# What the fixture game may include: the seams, the shared drawing its own
# rasteriser is made of, the reader of its one model, and test support. A
# name ending in / is a directory.
FIXTURE_HEADERS = (
    # The shell: the start, the window, the frame's size, the renderer, the
    # camera, the two records the OA layer is made from and the functions that
    # fill them, and the player's own folder.
    "oa/app/shell/battle_camera.hpp",
    "oa/app/shell/battle_camera_state.hpp",
    "oa/app/shell/battle_renderer.hpp",
    "oa/app/shell/engine_services.hpp",
    "oa/app/shell/frame_policy.hpp",
    "oa/app/shell/full_screen.hpp",
    "oa/app/shell/game_hooks.hpp",
    "oa/app/shell/game_starts.hpp",
    "oa/app/shell/game_surface.hpp",
    "oa/app/shell/game_window.hpp",
    "oa/app/shell/live_picture.hpp",
    "oa/app/shell/render_host.hpp",
    "oa/app/shell/scaled_world.hpp",
    "oa/app/shell/screen_size.hpp",
    "oa/app/shell/settings_services.hpp",
    "oa/app/shell/user_folder.hpp",
    "oa/app/shell/window_services.hpp",
    "oa/app/shell/window_surface.hpp",
    # The battle on the graphics card, seen from above.
    "oa/app/battle_card.hpp",
    "oa/app/card/executor.hpp",
    # The OA layer, its Library with what fills the lists, the settings the
    # game keeps for them, and the rectangles both records speak in.
    "oa/ui/oa_layer.hpp",
    "oa/ui/oa_layer/front_buttons.hpp",
    "oa/ui/oa_layer/library_screen.hpp",
    "oa/ui/library/library.hpp",
    "oa/app/content/library.hpp",
    "oa/ui/engine_settings.hpp",
    "oa/ui/kit/layout.hpp",
    "oa/platform/preferences.hpp",
    # The display a window opens on, and the name of SDL's software renderer.
    "oa/platform/display_modes/sdl.hpp",
    "oa/platform/render_probe.hpp",
    # The keys as the camera takes them.
    "oa/ui/key_bindings/input.hpp",
    "oa/ui/key_bindings/layout.hpp",
    # What a game fills, and what draws it.
    "oa/present/scene/",
    "oa/present/card_scene/battle_stage.hpp",
    "oa/present/drawing/",
    "oa/present/model_pipeline.hpp",
    "oa/present/model_pipeline/",
    # The snapshot's file.
    "oa/present/output.hpp",
    # The input file's steps, which the automation module reads for every game.
    "device_events.hpp",
    "input_steps.hpp",
    # Its model file's reader.
    "oa/formats/objects3d.hpp",
    "oa/test/",
)

# Comments, then literals. A raw string ends at its own delimiter; a quote
# between digits (1'000) starts no character literal.
TOKEN_RE = re.compile(
    # Looked at first, so that most characters are passed over at once.
    r"(?=[/\"'uULR])(?:"
    r"//(?:\\\n|[^\n])*|/\*.*?\*/"
    r'|(?:u8|[uUL])?R"(?P<mark>[^()\\\s]{0,16})\((?P<raw>.*?)\)(?P=mark)"'
    r'|"(?P<text>(?:\\.|[^"\\\n])*)"'
    r"|(?<![0-9A-Fa-f])'(?:\\.|[^'\\\n])+'"
    r")",
    re.S,
)
INCLUDE_RE = re.compile(r'^[ \t]*#[ \t]*(?:include|import)[ \t]*(?P<mark>[<"])(?P<header>[^>"\n]+)[>"]', re.M)
GAME_HEADER_RE = re.compile(r"(?:^|/)(?:kingdoms|totala)(?:/|\.hpp$)")
GAME_NAME_RE = re.compile(r"\w*(?:kingdoms|totala(?![b-z])|total_?annihilation)\w*", re.I)
GAME_IDS = frozenset({"kingdoms", "totala"})
WINDOW_RE = re.compile(
    r"\bSDL_Create(?:Window\w*|PopupWindow|Renderer\w*|GPURenderer)\b"
)
CARD_RE = re.compile(r"\bSDL_(?:\w*GPU\w*|(?:GL|EGL|Vulkan|Metal)_\w+)")
CARD_HEADER_RE = re.compile(
    r"(?:SDL3/SDL_(?:gpu|vulkan|metal|opengl\w*|egl)\.h"
    r"|(?:GL|GLES\d?|EGL|OpenGL|OpenGLES|vulkan|Metal|MetalKit|QuartzCore)/.*|d3d\w*\.h|dxgi\w*\.h)$"
)
SCREEN_HEADER_RE = re.compile(r"oa/ui/(?:kit/(?!input\.hpp$)|paint/)")
SCREEN_RE = re.compile(
    r"\bengine_settings::draw_\w+|\bsettings::Overlay\b"
    r"|(?:public|private|protected|:|,)\s+(?:\w+::)*LayerScreen(?=\s*[,{])"
)


def split_source(text):
    """Returns the code with comments and literals blanked, its includes and its strings.

    Strings are (offset, text) pairs, and includes are (offset, header,
    whether it stands in quotes). Line breaks stay, so an offset gives its
    line in the file.
    """
    strings = []

    def blank(match, keep_literals):
        whole = match.group(0)
        literal = not whole.startswith(("//", "/*"))
        if literal and keep_literals:
            return whole
        if literal:
            value = match.group("raw") if match.group("raw") is not None else match.group("text")
            if value is not None:
                strings.append((match.start(), value))
        return re.sub(r"[^\n]", " ", whole)

    commentless = TOKEN_RE.sub(lambda match: blank(match, True), text)
    includes = [(match.start("header"), match["header"], match["mark"] == '"')
                for match in INCLUDE_RE.finditer(commentless)]
    code = TOKEN_RE.sub(lambda match: blank(match, False), commentless)
    code = INCLUDE_RE.sub(lambda match: re.sub(r"[^\n]", " ", match.group(0)), code)
    return code, includes, strings


def is_test(path):
    """Tells whether a path under the root is a test's source."""
    return "tests" in path.split("/") or re.search(r"_test\.\w+$", path) is not None


def under(path, directory):
    """Tells whether a path lies in a directory."""
    return path.startswith(directory + "/")


def fixture_may_include(header, quoted, own):
    """Tells whether the fixture game may include a header.

    `own` holds the paths of the fixture's sources under its folder. A header
    in angle brackets that is not the engine's is a library's.
    """
    if any(header.startswith(allowed) if allowed.endswith("/") else header == allowed
           for allowed in FIXTURE_HEADERS):
        return True
    if any(path == header or path.endswith("/" + header) for path in own):
        return True
    return not quoted and not header.startswith("oa/")


def uses_in(path, text, fixture_sources=()):
    """Yields (rule, offset, what) for each breach a source holds."""
    code, includes, strings = split_source(text)
    if any(under(path, directory) for directory in SHARED):
        for offset, header, _ in includes:
            if GAME_HEADER_RE.search(header):
                yield "game-header", offset, f"includes a game's header, {header}"
        if not is_test(path):
            for match in GAME_NAME_RE.finditer(code):
                yield "game-name", match.start(), f"names a game: {match.group(0)}"
            for offset, value in strings:
                if value in GAME_IDS:
                    yield "game-name", offset, f'holds a game\'s id: "{value}"'
    if under(path, KINGDOMS):
        for match in WINDOW_RE.finditer(code):
            yield "window", match.start(), f"makes a window or its renderer: {match.group(0)}"
        for match in CARD_RE.finditer(code):
            if not WINDOW_RE.match(match.group(0)):
                yield "graphics-card", match.start(), f"uses a graphics API: {match.group(0)}"
        for offset, header, _ in includes:
            if CARD_HEADER_RE.match(header):
                yield "graphics-card", offset, f"includes a graphics API, {header}"
            if SCREEN_HEADER_RE.match(header) and not is_test(path):
                yield "oa-screen", offset, f"includes the OA interface's drawing, {header}"
        if not is_test(path):
            for match in SCREEN_RE.finditer(code):
                name = re.search(r"\w+$", match.group(0)).group(0)
                yield "oa-screen", match.start(), f"draws an OA screen: {name}"
    if under(path, FIXTURE):
        for offset, header, quoted in includes:
            if not fixture_may_include(header, quoted, fixture_sources):
                yield "fixture", offset, f"includes {header}, which is no seam (FIXTURE_HEADERS)"


def sources(root):
    """Returns every source the check reads, as a path under the root, in order."""
    found = set()
    for directory in (*SHARED, KINGDOMS, FIXTURE):
        if not (root / directory).is_dir():
            raise OSError(f"{directory} is missing under {root}")
        for path in (root / directory).rglob("*"):
            if path.suffix in SOURCE_SUFFIXES and path.is_file():
                found.add(path.relative_to(root).as_posix())
    return sorted(found)


def check(root, allowed):
    """Returns the problems of the tree, one line each, and how many sources were read."""
    problems = []
    counts = defaultdict(int)
    paths = sources(root)
    fixture_sources = [path[len(FIXTURE) + 1:] for path in paths if under(path, FIXTURE)]
    for path in paths:
        text = (root / path).read_text(encoding="utf-8", errors="replace")
        lines = defaultdict(list)
        for rule, offset, what in uses_in(path, text, fixture_sources):
            lines[rule].append(f"{path}:{text.count(chr(10), 0, offset) + 1}: {rule}: {what}")
        for rule, found in lines.items():
            counts[rule, path] = len(found)
            limit = allowed[rule, path][0] if (rule, path) in allowed else 0
            if limit is not ANY and len(found) > limit:
                if limit:
                    found.append(f"{path}: {rule}: {len(found)} uses, and ALLOWED covers {limit}")
                problems.extend(found)
    for (rule, path), (limit, _) in allowed.items():
        found = counts[rule, path]
        if found == 0 or (limit is not ANY and found < limit):
            problems.append(f"{path}: stale: ALLOWED covers {limit or 'any'} {rule} uses, "
                            f"and the file has {found}")
    return problems, len(paths)


def self_test():
    """Checks trees whose breaches are known. Returns the exit status."""
    shared = "src/present/a.cpp"
    layer = "src/ui/oa-layer/src/a.cpp"
    shell = "src/app/shell/src/a.cpp"
    game = "src/kingdoms/app/src/a.cpp"
    fixture = f"{FIXTURE}/a.cpp"
    # Each case: its name, the file, its text, and the (line, rule) found.
    cases = [
        ("a game's header in present", shared, '#include "oa/kingdoms/core.hpp"\n', [(1, "game-header")]),
        ("a game's header in the layer", layer, '\n# include "oa/kingdoms/a/b.hpp"\n', [(2, "game-header")]),
        ("a game's header in the shell", shell, "#include <oa/totala/core.hpp>\n", [(1, "game-header")]),
        ("a game's header in a shared test", "src/present/tests/a_test.cpp",
         '#include "oa/kingdoms/core.hpp"\n', [(1, "game-header")]),
        ("a path into a game's folder", shell, '#include "../../../kingdoms/app/src/runtime.hpp"\n', [(1, "game-header")]),
        ("a commented include", shared, '// #include "oa/kingdoms/core.hpp"\n/*\n#include "oa/kingdoms/a.hpp"\n*/\n', []),
        ("a game id tested", layer, "bool a(Game g) {\n    return g == Game::kingdoms;\n}\n", [(2, "game-name")]),
        ("a game's record asked for", shell, "auto& a = oa::platform::total_annihilation();\n", [(1, "game-name")]),
        ("a flag named for a game", shell, "void a(bool is_kingdoms);\n", [(1, "game-name")]),
        ("an id compared as text", shared, 'bool b = id == "totala";\n', [(1, "game-name")]),
        ("a game in words", shared, '// kingdoms\nauto a = "Kingdoms draws this"; int totalarea{};\n', []),
        ("a digit separator", shared, "int a = 1'000; Game b = Game::totala; int c = 2'000;\n", [(1, "game-name")]),
        ("a raw string", shared, 'auto a = R"x("kingdoms" // )x"; int b = kingdoms;\n', [(1, "game-name")]),
        ("a game named in a shared test", "src/app/shell/tests/a_test.cpp", "auto a = GameId::kingdoms;\n", []),
        ("a window", game, 'auto* w = SDL_CreateWindow("a", 1, 1, 0);\n', [(1, "window")]),
        ("a window made another way", game, "SDL_CreateWindowWithProperties(p);\nSDL_CreateRenderer(w, 0);\n",
         [(1, "window"), (2, "window")]),
        ("a window in a game's test", "src/kingdoms/app/tests/a_test.cpp", "SDL_CreateWindowAndRenderer();\n",
         [(1, "window")]),
        ("a window named in an error", game, 'fail("SDL_CreateWindow: "); // SDL_CreateWindow\n', []),
        ("a renderer in memory", game, "SDL_CreateSoftwareRenderer(surface);\n", []),
        ("a graphics card", game, "SDL_GPUDevice* d = SDL_CreateGPUDevice(0, false, nullptr);\nSDL_GL_SwapWindow(w);\n",
         [(1, "graphics-card"), (1, "graphics-card"), (2, "graphics-card")]),
        ("a graphics header", game, "#include <SDL3/SDL_gpu.h>\n#include <SDL3/SDL.h>\n", [(1, "graphics-card")]),
        ("the kit's drawing", game, '#include "oa/ui/kit/input.hpp"\n#include "oa/ui/kit/layout.hpp"\n'
         '#include "oa/ui/paint/painter.hpp"\n', [(2, "oa-screen"), (3, "oa-screen")]),
        ("a dialog drawn", game, "engine_settings::draw_dialog(canvas, dialog);\nparts.draw_dialog(picture);\n",
         [(1, "oa-screen")]),
        ("an overlay of its own", game, "oa::ui::settings::Overlay overlay{};\n", [(1, "oa-screen")]),
        ("a screen of the layer", game, "class A final : public oa::ui::LayerScreen {};\nvoid f(LayerScreen& a);\n",
         [(1, "oa-screen")]),
        ("the kit in a game's test", "src/kingdoms/app/tests/a_test.cpp", '#include "oa/ui/kit/layout.hpp"\n', []),
        ("the fixture on the seams", fixture, '#include "oa/app/shell/game_surface.hpp"\n#include <vector>\n'
         '#include "oa/present/scene/frame.hpp"\n#include "a.cpp"\n', []),
        ("the fixture past the seams", fixture, '#include "oa/app/runtime.hpp"\n#include "oa/kingdoms/core.hpp"\n',
         [(1, "fixture"), (2, "fixture")]),
        ("the fixture past the seams by a private header", fixture,
         '#include "../../runtime_glue.hpp"\n#include "runtime_glue.hpp"\n', [(1, "fixture"), (2, "fixture")]),
        ("a game outside the shared code", "src/app/main.cpp", '#include "oa/kingdoms/app.hpp"\nauto a = GameId::totala;\n',
         []),
    ]
    failures = []

    def run(name, files, allowed, expected):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for module in (*SHARED, KINGDOMS, FIXTURE):
                (root / module).mkdir(parents=True)
            for path, text in files.items():
                (root / path).parent.mkdir(parents=True, exist_ok=True)
                (root / path).write_text(text, encoding="utf-8")
            problems, _ = check(root, allowed)
        if len(problems) != len(expected) or any(
            not problem.startswith(start) for problem, start in zip(problems, expected)
        ):
            failures.append(f"{name}: expected {expected}, found {problems}")

    for name, path, text, found in cases:
        run(name, {path: text}, {}, [f"{path}:{line}: {rule}:" for line, rule in found])
    twice = {shell: "int kingdoms_a{};\nint kingdoms_b{};\n"}
    key = ("game-name", shell)
    run("an exception that fits", twice, {key: (2, "")}, [])
    run("an exception for every use", twice, {key: (ANY, "")}, [])
    run("one use more than the exception", twice, {key: (1, "")},
        [f"{shell}:1: game-name:", f"{shell}:2: game-name:", f"{shell}: game-name: 2 uses"])
    run("one use fewer than the exception", twice, {key: (3, "")}, [f"{shell}: stale:"])
    run("an exception for a file that has gone", {}, {key: (ANY, "")}, [f"{shell}: stale:"])
    run("an exception for another rule", twice, {("game-header", shell): (2, "")},
        [f"{shell}:1: game-name:", f"{shell}:2: game-name:", f"{shell}: stale:"])
    with tempfile.TemporaryDirectory() as directory:
        try:
            check(Path(directory), {})
            failures.append("a tree without the shared code: passed")
        except OSError:
            pass
    for failure in failures:
        print(f"game-boundary self-test: {failure}", file=sys.stderr)
    if not failures:
        print(f"game-boundary self-test: {len(cases) + 7} trees checked")
    return 1 if failures else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, default=ROOT, help="the engine checkout")
    parser.add_argument("--self-test", action="store_true", help="check the check on built-in trees")
    arguments = parser.parse_args()
    if arguments.self_test:
        return self_test()
    try:
        problems, count = check(arguments.root.resolve(), ALLOWED)
    except OSError as error:
        print(f"game-boundary: {error}", file=sys.stderr)
        return 2
    for problem in problems:
        print(problem)
    if problems:
        print(f"game-boundary: {len(problems)} problems; see tools/check_game_boundary.py and "
              "docs/development/game-surface.md")
        return 1
    print(f"game-boundary: clean, {count} sources")
    return 0


if __name__ == "__main__":
    sys.exit(main())
