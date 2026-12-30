# Contributing to Open Annihilation

Thank you for helping. This is the developer guide: what the engine does
today, how to build, test and run it from source, how the tree is laid out,
the checks every change passes, how the code is documented, and what
happens between an idea and a merged change. Everyone taking part follows
the [Code of Conduct](CODE_OF_CONDUCT.md).

## Contents

- **Getting started**
  - [Before you start](#before-you-start)
  - [The engine today](#the-engine-today)
  - [Requirements](#requirements)
  - [Build and test](#build-and-test)
  - [Run](#run)
- **Working on the code**
  - [Layout of the tree](#layout-of-the-tree)
  - [Extending the engine](#extending-the-engine)
  - [Documenting code](#documenting-code)
  - [Checks](#checks)
  - [When a source check fails](#when-a-source-check-fails)
- **Getting a change in**
  - [Licence of contributions](#licence-of-contributions)
  - [Pull requests and review](#pull-requests-and-review)
- [Where to read next](#where-to-read-next)
- [Questions](#questions)

## Before you start

- Open Annihilation plays Total Annihilation 3.1c and Total Annihilation:
  Kingdoms (4.0BB) from the player's own
  installed copy and matches each game's behaviour and save files. A
  change that alters what a save file holds, which game data is read and how
  it is decoded, or the results of the simulation needs an issue first, so
  that the reason can be agreed before the work is done.
- Game data never enters the repository: no archives, maps, sounds, movies or
  captures of them, apart from the documentation's small screenshots and the
  two main menus the game picker shows
  ([conventions](docs/development/conventions.md#application-extensions-and-runsh)).
  Tests read the player's installation (see
  [Build and test](#build-and-test)).
- For anything larger than a small fix, open an issue describing the problem
  and the approach, so that nobody's work is wasted.
- Report security problems privately, as [SECURITY.md](SECURITY.md)
  describes, not in a public issue.

## The engine today

The engine is a portable engine that plays **Total Annihilation 3.1c** and
**Total Annihilation: Kingdoms** (4.0BB) from
the player's own installed copy of the game, on macOS, Windows and Linux. It
aims to match each game's behaviour and its save files: campaigns,
skirmish, computer players, simulation, unit scripts, rendering, sound and
save/load.

It is a work in progress, and Kingdoms is the younger part. Its menus and
skirmishes against the computer run. Its campaign missions start and run, but
only a few have been shown to play through to victory. Network play is still
to be tested in full, both between copies of Open Annihilation and with the
original game. The [roadmap](README.md#roadmap) lists what is still to do, and
[the Kingdoms page](docs/kingdoms/README.md) describes each part. Its records
are in `src/kingdoms/core` and its application in `src/kingdoms/app`. The rest
of this section describes Total Annihilation.

The frontend, skirmish, campaign and network matches run,
with land units, ships, submarines, hovercraft, aircraft and transports; some
parts of the game are still missing, and unsupported actions report their
status instead of failing silently.

- **Core:** the canonical game records in `src/totala/core` (Game, Unit, Player,
  UnitDef, WeaponDef, FeatureDef, MapPlot) with fixed, asserted layouts;
  `World` owns the live match state.
- **Formats:** HPI archives with the game's mount order, TDF/FBI, GAF,
  TNT/OTA maps, 3DO models, COB unit scripts and PCX.
- **Simulation:** missions and victory conditions, economy, weapons and
  projectiles, damage, ground path finding, ships, aircraft and transports,
  unit scripts, features and meteors, selection and the computer players of
  skirmish and campaign matches.
- **Presentation:** the 8-bit raster, sprite and polygon layer, the GUI gadget
  engine, the world camera, radar and fog, the 3DO model renderer, the audio
  mixer, speech, CD music and the intro movies.
- **Frontend:** main menu, options, skirmish, campaign and briefings, the
  in-game interface and console, and saving and loading a running game.
- **Network play:** the multiplayer lobby and battle room over TCP/IP, the
  network session and the networked match, and the replay of recorded
  games (`.tad`). It is always built and plugs into the game through the
  extension table. It speaks the 3.1c game's own protocol, so players of the
  original game can join in.

## Requirements

CMake 3.24 or newer, a C++20 compiler, zlib and Python 3.12 or newer. The
engine decodes the movies and the music itself. SDL3 is built
locally by `tools/bootstrap_sdl.py`, and FreeType, HarfBuzz and the fonts
that travel with the game by `tools/bootstrap_text_fonts.py`, into the ignored
`local/deps` directory; nothing is installed globally. The page fonts the
module copies beside the game are fetched by `tools/bootstrap_page_fonts.py`
into that same directory. The fonts bootstrap
installs the fontTools it cuts the CJK font with into a virtual environment
there, which needs Python's `venv` module. On macOS the Xcode Command Line Tools provide
the compiler and zlib.

## Build and test

Build the pinned SDL, FreeType, HarfBuzz and fonts once, then configure, build and
run every test:

```sh
python3 tools/bootstrap_sdl.py
python3 tools/bootstrap_text_fonts.py
python3 tools/bootstrap_page_fonts.py --deps local/deps
python3 tools/bootstrap_accesskit.py
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_PREFIX_PATH="$PWD/local/deps/sdl-install" \
    -DOA_GAME_DIR="/path/to/Total Annihilation" \
    -DOA_KINGDOMS_GAME_DIR="/path/to/Kingdoms"
cmake --build build --parallel 8
ctest --test-dir build --output-on-failure
```

Tests state their expected values plainly: constants, the game data of an
installed copy, or behaviour. Tests that need the game data read an
installation of their game, named by an absolute path set in the environment
or passed to CMake with `-D`:

- `OA_GAME_DIR`: the Total Annihilation 3.1c folder that holds `totala1.hpi`;
- `OA_KINGDOMS_GAME_DIR`: the Kingdoms folder that holds `data.hpi` and
  `IPData.hpi`.

Name the installation of every game your change touches: a change to a shared
module (anything under `src` outside `src/totala` and `src/kingdoms`) runs both
games' tests. A build tree keeps the values it was
configured with; an empty entry takes the environment variable on the next
configure, and `-DOA_GAME_DIR=PATH` replaces any other. The tests read the
installation's archives as the game does, so an ordinary installation is
enough. Without one, each of those tests prints what it skipped and exits with
code 77, which ctest reports as skipped, not passed; say in the pull request
if they did not run. Configure with `-DOA_REQUIRE_GAME_DATA=ON`, or
`-DOA_REQUIRE_KINGDOMS_GAME_DATA=ON` for Kingdoms, to make a
missing installation fail instead: a test that skips because the installation
lacks optional content, such as a music folder, still reports skipped. The
native checks, which run the game headless over an installation, are added
only when that game's variable names one.

Two more options serve checking builds: `-DOA_REQUIRE_GAME=ON` stops the
configure when the `oa-game` target cannot be built (it needs the SDL3 shell,
`OA_BUILD_PLATFORM`), and `-DOA_SANITIZERS=ON` builds with AddressSanitizer and
UndefinedBehaviorSanitizer under Clang or GCC, stopping at the first report.
Run a sanitizer build's tests as the CI sanitizer job does, because
`platform-shims` ends a child process with SIGFPE on purpose:

```sh
ASAN_OPTIONS=detect_leaks=0:handle_sigfpe=0 ctest --test-dir build --output-on-failure
```

The core builds without SDL or game data; it still needs FreeType and the
fonts. Without HarfBuzz, complex text shaping is off:

```sh
cmake -S . -B build-core -DOA_BUILD_PLATFORM=OFF -DOA_BUILD_INTRO_PLAYER=OFF -DCMAKE_BUILD_TYPE=Debug
cmake --build build-core --parallel 8
ctest --test-dir build-core --output-on-failure
```

On Windows, install zlib with `vcpkg install zlib:x64-windows`, build SDL with
`python tools/bootstrap_sdl.py`, FreeType, HarfBuzz and the fonts with
`python tools/bootstrap_text_fonts.py`, the page fonts with
`python tools/bootstrap_page_fonts.py --deps local/deps`, AccessKit with
`python tools/bootstrap_accesskit.py`, and configure with the vcpkg
toolchain:

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="$pwd/local/deps/sdl-install" -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_INSTALLATION_ROOT/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

From macOS or Linux, `tools/build_windows.sh` cross-compiles the tree for
x86-64 Windows with mingw-w64, including static zlib and SDL3 (for 32-bit
x86 with `OA_MINGW_TRIPLE=i686-w64-mingw32`, and for Windows XP as well with
`--xp`), and `tools/test_windows.sh` builds it in a container and runs its
tests under Wine. When the host build's `oa-tool` is `build/oa-tool`, the
script passes it as `-DOA_HOST_OA_TOOL`, so the cross build packs Classic
beside the game. An empty `OA_HOST_OA_TOOL` leaves Classic unpacked.
[docs/development/testing.md](docs/development/testing.md) covers the other
builds, what CI runs, and writing a new test.

## Run

```sh
./run.sh
```

`run.sh` builds the `oa-game` target from the current source and launches the
game it builds, `open-annihilation`; a failed build stops it rather than
starting an old executable. On first start the game asks
for your Total Annihilation folder in the system's folder dialog, checks that
it holds the game's archives and remembers it; `--choose-game-dir` asks again,
and `--game-dir PATH` names one without remembering it; `./run.sh` also
takes the `OA_GAME_DIR` environment variable and passes it on as
`--game-dir`. `./run.sh --game kingdoms` plays Kingdoms, and takes
`OA_KINGDOMS_GAME_DIR` in its place. A headless or scripted run never asks and never reads your
remembered folder: it needs `--game-dir PATH`, or a `--preferences-file`
that holds a folder.
`./run.sh --help` lists the options, including `--skip-intro`, `--mute`,
`--headless-check` and snapshots, and network play's
`--play-demo FILE.tad`, which replays a recorded game, and
`--net-loopback-check N`, which hosts and joins a match in one process.

`oa-tool` inspects game archives:

```text
oa-tool list ARCHIVE
oa-tool extract ARCHIVE ENTRY OUTPUT
oa-tool asset-extract ROOT ENTRY OUTPUT [ARCHIVE...]
oa-tool preview ARCHIVE PCX_ENTRY OUTPUT.ppm|OUTPUT.png
oa-tool decode-pcx INPUT.pcx OUTPUT.ppm|OUTPUT.png
```

## Layout of the tree

| Path | Contents |
|---|---|
| `src/totala` | What Total Annihilation alone uses, in the same groups as below: its records in `src/totala/core` (C11-compatible headers), its simulation, its screens and the game application, `open-annihilation` (the `oa-game` target), in `src/totala/app` |
| `src/kingdoms` | What Kingdoms alone uses, in the same groups |
| `src/base` | Fixed-point arithmetic, geometry and frame timing that every layer above uses |
| `src/platform` | SDL platform layer |
| `src/formats` | Game data formats |
| `src/data` | Game data read through the formats: definitions, campaigns, savegames |
| `src/sim` | Simulation |
| `src/present`, `src/audio`, `src/media` | Presentation and sound |
| `src/ui`, `src/netgame` | Interface; network play's sockets and session |
| `src/app` | The parts of the application every game shares: its window, its Library and its automation endpoint |
| `tools` | Bootstrap, launcher and check scripts, `oa-tool` and the `oa-platform` probe |
| `docs` | The conventions, the testing guide and the index of every document |
| `branding` | The Open Annihilation icon and the icons made from it (`tools/make_icons.py`); not under the project's licence (see [COPYRIGHT](COPYRIGHT)) |
| `res` | Pictures the game carries: the two main menus the game picker shows ([res/README.md](res/README.md)) |

The other rows hold what both games use, and use nothing of either game's;
nor does one game use the other's. Within a game's folder and outside
it, a module uses modules of its own group and of the groups above it in this
table, after the canonical records, except that the platform layer and the formats do not use each other
and the simulation does not use the platform layer. The `engine-layout`
test (`tools/check_layout.py`) holds the tree to this order.

## Extending the engine

The game takes optional features through tables of function pointers, which
each extension library fills once at startup:

- the shell's, `src/app/shell/include/oa/app/shell/extension.hpp`, active
  whichever game plays;
- Total Annihilation's, `src/totala/app/include/oa/app/extension.hpp`;
- Kingdoms', `src/kingdoms/app/include/oa/kingdoms/app/extension.hpp`.

Each has a version of its own. Total Annihilation's network play is an
extension: the engine always registers its
library, `oa-app-netgame`. A project that adds the engine with
`add_subdirectory` registers its own extension libraries with
`oa_add_extension` (`cmake/OaExtensions.cmake`), and the engine combines
their tables. [src/totala/app/README.md](src/totala/app/README.md) describes Total
Annihilation's table and how it changes.

## Documenting code

The rules every change follows are in
[docs/development/conventions.md](docs/development/conventions.md), each with its reason, a good and
a bad example and the directories it covers, and
[docs/development/testing.md](docs/development/testing.md) explains how to run and write tests. In
short: every function has one `///` block directly above its declaration in
the header. It starts with a verb-first summary in the present tense, may
add what a caller needs to know (order of effects, the canonical state it
changes, units), and then has:

- `@param` for every named parameter (leave an unused one unnamed), a
  lower-case phrase with no full stop that states units, written
  `@param[out]` or `@param[in,out]` when the function writes through it;
- `@return` for every function that returns a value;
- `@quirk` for behaviour of the original game the engine keeps on purpose,
  described in game terms; in a shared module it names the game.

Every record field, constant and flag bit is named by what it holds: by the
engine's use of it, by marked evidence (a tentative name has `?` at the
start of its comment), or, for bytes the engine only carries, by their role
and position; none is a numbered placeholder such as `unknown_3`. Comments
add what the name cannot say (units, ranges, truncation); they never restate
the name, and give byte offsets only in file-format code.
Constants have names, and fixed-width types are written unqualified
(`int32_t`, not `std::int32_t`). Comments and documentation describe
behaviour, not how it was worked out:
[the conventions](docs/development/conventions.md#describe-behaviour-never-derivation)
draw the line and give examples, and
[a worked example](docs/development/conventions.md#documenting-code) shows a documented
record and function.

## Checks

The full ctest of [Build and test](#build-and-test) runs every test,
including the source checks (`doc-links`, `style-ratchet`, `format-check`
and `licensing-check`). Before asking for review, run it in a build configured
with the installation of every game the change touches: `OA_GAME_DIR` for
`src/totala`, `OA_KINGDOMS_GAME_DIR` for `src/kingdoms`, and both for a shared
module.

To rerun one check, name it: `ctest --test-dir build -R doc-links`. The
scripts behind the source checks also run on their own, for example
`python3 tools/check_links.py` and `python3 tools/check_style.py`.

## When a source check fails

`style-ratchet` counts, per file, the breaches of the naming and language
rules in [the conventions](docs/development/conventions.md) against
`tools/style-baseline.json`, and a run fails when a count differs from the
baseline. A count that grows is a new finding: it prints as
`path:line: rule: text`; fix it as the rule's section of the conventions
says. A count that fell is slack, which would let a new finding in where an
old one was fixed: lower the baseline in the same change with
`python3 tools/check_style.py --update`. Counts never go up.

`format-check` fails on a source that is not laid out as `.clang-format`
says, and `licensing-check` on a file that states no copyright and licence:
run `python3 tools/format_sources.py` and `python3 tools/spdx_headers.py`,
which fix both (see [the conventions](docs/development/conventions.md#formatting)).

The `doc-links` check fails when a relative Markdown link, an anchor or a
repository path written in backticks does not resolve; fix the link or the
path.

## Licence of contributions

Open Annihilation is released under the GNU General Public License version 3
only (see [LICENSE](LICENSE) and [COPYRIGHT](COPYRIGHT)). By opening a pull
request you agree that your contribution is released under the same licence;
you keep the copyright in it. Commit with an email address that is linked to
your GitHub account, so that your commits are credited to you.

## Pull requests and review

1. Fork the repository and branch from `main`.
2. Keep each pull request to one concern. Keep commits small: each one builds
   and passes the tests on its own.
3. Write commit messages as the history does: a subject line that says in
   plain English, in the imperative, what the change does (under about 72
   characters, no full stop), a blank line, then a short body wrapped at 72
   columns that says why.
4. Describe the pull request the same way: what it changes and why, and how
   you tested it, including whether the tests that read game data ran.
5. Run every check (see [Checks](#checks)) before asking for review.
   Continuous integration builds the tree on macOS, Windows and Linux,
   starts `open-annihilation` on each, and runs the tests that need no game
   data. The tests
   that read game data and the native checks, which run the game headless
   over an installation, run only on your machine.
6. A maintainer reviews the change. Answer comments by pushing further
   commits to the same branch; there is no need to rewrite its history.
7. Pull requests are merged by squashing, so the pull request's title and
   description become the commit message on `main`. Maintainers check the
   title, the description and every commit message against the same wording
   rules as the sources (see
   [the conventions](docs/development/conventions.md#describe-behaviour-never-derivation)).

## Where to read next

1. [docs/development/conventions.md](docs/development/conventions.md): the code conventions in
   full, and [docs/development/testing.md](docs/development/testing.md): running and writing tests.
2. [src/totala/core/README.md](src/totala/core/README.md): the canonical records
   every system of Total Annihilation shares. Kingdoms' are described by the
   module, starting with
   [src/kingdoms/core/unit/README.md](src/kingdoms/core/unit/README.md).
3. [src/totala/app/README.md](src/totala/app/README.md): Total Annihilation's
   application, how to add a screen or overlay, and its extension table.
   [src/kingdoms/app/README.md](src/kingdoms/app/README.md) is Kingdoms'.
4. The README of the module you are changing, such as
   [src/formats/tdf/README.md](src/formats/tdf/README.md) or
   [src/totala/sim/match-runtime/README.md](src/totala/sim/match-runtime/README.md),
   and its `tests/` directory. [docs/index.md](docs/index.md) lists every
   document, the module READMEs among them.
5. [ATTRIBUTIONS.md](ATTRIBUTIONS.md): the third-party components and their
   licences, before you add a dependency.

## Questions

Ask in a GitHub issue on this repository, or on the Open Annihilation
Discord server, <https://discord.gg/btvstShjgX>. Credits are in
[CONTRIBUTORS.md](CONTRIBUTORS.md).
