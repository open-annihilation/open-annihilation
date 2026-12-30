# The layout passes

Two scripted passes moved the engine's modules to where they are:

- The first laid the engine out by layer and gave every module one name:
  `src/<group>/<module>`, include paths `oa/<group>/<module>...`, namespaces
  `oa::<group>::<module>` and targets `oa-<group>-<module>` with an
  `oa::<group>::<module>` alias. It has run; `--first-pass` still reaches it.
- The second moved every module of Total Annihilation alone under
  `src/totala`, so the air rules are now in `src/totala/sim/air`. Include
  paths, namespaces and targets did not change. It is what `layout.py` runs,
  and its `--check` holds the tree to the result.

| File | Holds |
|---|---|
| [game_tree.py](game_tree.py) | The second pass, which reads [tiers.txt](tiers.txt) and needs no table of its own |
| [layout.txt](layout.txt) | The table: every module's new home, the files that move on their own, every header's new include path, every target's and namespace's new name, the renamed identifiers, the known layer exceptions and the files left as they are, each judgement call with its reason |
| [tiers.txt](tiers.txt) | The tier of every module: `shared` (both games) or `totala` (this game). A row may name a directory and tags every module under it; the most specific row wins. A module no row covers fails the layout check |
| [patches.txt](patches.txt) | The hand-written edits, matched exactly (build files, scripts, baselines and prose the mechanical rewrites cannot reach) |
| [files](files) | The build files of the modules the pass creates, and the layout check's CMake module |
| [layout.py](layout.py) | The program: `--check`, `--apply`, `--self-test`, and with `--first-pass` also `--propose` and `--map` |
| [cxx.py](cxx.py), [cmake_edit.py](cmake_edit.py) | Its C++ and CMake rewriting |
| [selftest.py](selftest.py) | A small tree in today's layout and the text the pass must turn it into |

The layer order, and the check that holds the tree to it afterwards, are in
[tools/check_layout.py](../check_layout.py); the pass registers it as the
`engine-layout` test and writes its baseline of known exceptions.

Every module is tagged in [tiers.txt](tiers.txt). A row may name one
module or a directory that holds several, and the most specific row wins.
A shared module's own
sources and libraries may not include or link a `totala` module. A test
may. The one `composition` module, [src/app/games](../../src/app/games),
holds the table of the games the program can start: it may link every
game's module, and only the program links it. A use the tree already has is a `tier_exceptions` entry in
[tools/layout-baseline.json](../layout-baseline.json), and that list may
only shrink. The pass keeps the list when it rewrites the baseline.

## Total Annihilation's modules

A module tagged `totala` belongs under `src/totala`, and the layout check
fails one that is not. The Boneyards' modules stay in `src/boneyards`, a tree
of their own. A shared module inside a moved one stays where it was too:
`src/app/shell` is shared, so `src/app` still holds it, and
`src/totala/app` holds Total Annihilation's application.

To move a module that changes its tag to `totala`, change its row in
[tiers.txt](tiers.txt), commit, and then, from a clean checkout:

```sh
python3 tools/layout/layout.py --self-test
python3 tools/layout/layout.py --check --verbose
python3 tools/layout/layout.py --apply    # moves the files as they are; commit
python3 tools/layout/layout.py --apply    # rewrites paths in the moved files; commit
```

The first `--apply` moves the files unchanged, so Git follows each one, and
rewrites the paths the other files name. The second rewrites the paths the
moved files name. `--check --verbose` lists the lines a person must read: they
name a folder that holds both what moves and what stays.

## Running the first pass

Each command below takes `--first-pass`. From a clean checkout (every tree committed), with the projects that build
on the engine checked out below it or named with `--tree`:

```sh
python3 tools/layout/layout.py --first-pass --self-test
python3 tools/layout/layout.py --first-pass --check
python3 tools/layout/layout.py --first-pass --apply
```

`--check` computes the whole pass in memory and prints what it would do, or
every row, header, namespace, library, module directory and patch that no
longer fits the tree, every header that moves under `include/` but would
still include a file left outside it, and every script, build file or data
file that would still name a file or directory the pass removes. `--apply`
moves the files with `git mv`, rewrites the engine and the projects that
build on it, and stages everything; it changes nothing when a problem is
found. A project's directory that `--leave DIR` names is never
rewritten. A
second `--apply` on a laid-out tree reports that the tree is laid out
already and changes nothing.

When the tree has changed since the table was written:

- `--propose` prints the rows the naming rule gives for new headers,
  namespaces and targets; append them to `layout.txt` with a reason.
  `--check` fails while any of them is missing. A header outside its
  module's `include/` (the app's headers, included by bare name) takes a
  file row that moves it there; an include row cannot move it, and
  `--check` refuses one that has no effect.
- A hunk whose text moved, or a file `--check` says still names a removed
  path: `--check --dump DIR` writes every file the pass changes or adds, at
  its new path, and the hunk is rewritten from the dumped file.
- The hunks for a project that builds on the engine (an extension that
  follows the extension table's version, a library that links the app's
  headers) are kept with that project, outside the engine's tree, and passed
  with `--patches FILE`; their paths are relative to the engine checkout.
- `tools/style-baseline.json`: each module the pass splits hands the new
  half its share of the counts. After an `--apply`,
  `python3 tools/check_style.py --report` gives each half's counts; write
  them into the hunks so that the totals stay the same.

## Proving a pass

After `--apply` and a commit of every tree, each of these must pass as it
does before the pass:

- The engine: configure with the game (`OA_GAME_DIR`), build, and run the
  whole ctest, which then includes
  `engine-layout`, `engine-layout-selftest` and `layout-pass-selftest`,
  and with Clang `doc-check`.
- The engine with the recorder extensions, as CI builds it: configure with
  `-DOA_RECORD_EXTENSION_HOOKS=ON`, build, and run the whole
  ctest (`extension-hooks-options` and `extension-hooks-game` read the
  table's header).
- Every test's command line against the one before the pass (`ctest
  --show-only=json-v1` of both builds): the same tests, the same arguments,
  apart from renamed targets and moved paths.
- Each project that builds on the engine, configured with
  `-DOA_ENGINE_DIR` at the laid-out tree, built and tested.
- The Windows harness (`tools/test_windows.sh`).

## Known limits

- Module READMEs of split modules still describe both halves, and
  `src/formats/tdf/README.md` describes the unit definitions; that is left
  for a documentation pass.
- The sources of `oa-tool` and of the `oa-platform` probe move to `tools/`,
  where the layout check, which reads `src/` alone, no longer looks at
  them, nor does any other check that reads `src/` alone.
- The public API of `formats/hpi` stays in namespace `oa` until
  `assets.hpp` is split (see the `namespace oa` row).
- Other `*Offline*` names (`OfflineInputs`, `OfflineServices`,
  `effects_offline`) keep their names.
