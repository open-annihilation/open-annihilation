# Command Line and Game Launching

Open Annihilation takes options on its command line, and the switches of
Total Annihilation 3.1c's command line, so a launcher or a shortcut written
for 3.1c starts it the same way. This page lists every option, by what it is
for, and every way to start a network game from another program, a script
or a shortcut: a launch file, options alone, a launcher's settings file, a
launch piped in on standard input, and a launch file opened from the
desktop. `open-annihilation --help` lists the same options.

## Contents

- [Starting the program](#starting-the-program): where the program is, and
  how it reads its options and 3.1c's switches
- [Every option](#every-option), by group: information; game data, folders
  and files; mods; mutators; display and sound; network play; launch; status;
  recordings and video; checks; tools
- [Ways to launch a game](#ways-to-launch-a-game), and
  [examples](#examples) to copy
- [Launch files](#launch-files): the `.oalaunch` file, group by group, with
  a full example
- [Launch settings](#launch-settings): every setting of a launch, its field
  and its option
- [Standard input and pipes](#standard-input-and-pipes): Linux, macOS and
  Windows
- [Opening a launch file](#opening-a-launch-file): the file type, and what
  opening one does
- [Listing what is installed](#listing-what-is-installed):
  `--list-content --json`
- [The 3.1c command line](#the-31c-command-line): 3.1c's switches, the `-c`
  file and where this game differs
- [Exit statuses and refusals](#exit-statuses-and-refusals)

## Starting the program

The program is `open-annihilation`:

| System | The program | Where options go |
|---|---|---|
| Windows | `open-annihilation.exe`, in the install folder or the folder you unzipped | after the program's name in a Command Prompt, or in a shortcut's **Target** |
| macOS | `open-annihilation`, inside the app: `Open Annihilation.app/Contents/MacOS/open-annihilation` | after `open -a "Open Annihilation" --args`, or after the program inside the app, in Terminal |
| Linux and Raspberry Pi | `open-annihilation`, in the package's folder | after the program's name in a terminal |
| Steam Deck | as on Linux | in the game's **Launch Options** in Steam ([Steam Deck](installation/steam-deck.md)) |
| iPhone and iPad | the app you build with Xcode | in the scheme's **Arguments** in Xcode ([iPhone and iPad](installation/ios.md)) |

The examples on this page write the program as `open-annihilation`. On
Windows, in a Command Prompt in the game's folder:

```bat
open-annihilation.exe --version
```

On macOS, in Terminal, either of:

```sh
open -a "Open Annihilation" --args --skip-intro
"/Applications/Open Annihilation.app/Contents/MacOS/open-annihilation" --version
```

`open -a` starts the app as Finder does. The options after `--args` reach
the game only when `open` starts it: a copy that already runs is brought to
the front and gets none. `open` does not connect the game to Terminal, so
what the game prints goes to its log, and nothing typed or piped in Terminal
reaches it. The program inside the app is the same game, started by
Terminal itself: it prints to Terminal and reads its standard input.

On Linux, in a terminal in the game's folder:

```sh
./open-annihilation --version
```

A launcher that starts the game for play and hands it pipes for its output
finds nothing on them: the game writes its log into its `logs` folder, as
it does when started from the desktop. A pipe holds a few kilobytes, 4 on
Windows, and one the launcher never reads would stop the game at its next
line. Output sent to a file stays in the file, so a launcher that wants
the game's log sends it to one, or names a folder with `--log-dir`.
`--status-stdout` and `--mcp` keep standard output for their own lines,
and `--list-content --json` for its listing. A check, and a run with its
own `--preferences-file`, keep all their output where it goes.

### How options and switches are read

- An option begins with `--`, such as `--skip-intro`. The options are this
  game's own. One that takes a value takes the next word: `--game-dir PATH`.
  A few take theirs after `=` instead: `--hardware-acceleration=basic`,
  `--quit-after-game=after-score`, `--tournament=off`, `--closed=off` and
  `--lock-options=off`.
- A word that begins with `-` or `/` and a letter, such as `-c` or `/d`, is
  one of 3.1c's switches ([The 3.1c command line](#the-31c-command-line)).
  Any other word names the language, as in 3.1c: `german`.
- A `.oamod`, `.oalang`, `.oamap`, `.oamut`, `.oabrain`, `.oakeys` or `.oareg` file named on
  its own is opened
  as `--open FILE` opens it. A `.oademo` or `.tad` named on its own is copied
  into `Recordings/Imported` and selected in the Library, and is not played
  at once ([Opening one](replays.md#opening-one)). A launch file is named with
  `-c` or `--launch`: on its own, its name is just a word of 3.1c's command
  line, and no launch starts.
- The options are read first, wherever they stand. They win over the
  switches and over a launch file, whatever their order.
- Each argument the system passes is one word, spaces and all, so a path in
  quotes is one path.
- `--version` prints one line and ends before anything else is read.
  `--help` prints every option and ends.
- An option the game does not know, or a value it cannot use, ends the game
  with status 1 and one line that names it:
  `open-annihilation: unknown option: --nope`. A launch the game cannot use
  ends it with status 2. [Exit statuses and refusals](#exit-statuses-and-refusals)
  lists them all.

## Every option

`open-annihilation --help` lists these options, and the switches of
[the 3.1c command line](#the-31c-command-line), as one line of usage. Each
group below is a table of its options. The options of the last two groups,
[checks](#checks) and [tools](#tools), are for the engine's tests and its
developers; a player needs none of them.

### Information

| Option | What it does |
|---|---|
| `--version` | Prints the version line and ends with status 0. [Below](#--version). |
| `--help` | Prints every option and switch, as one line of usage, and ends with status 0. `-h` as the last word does the same. |
| `--list-content --json` | Prints the installed maps, mods and expansions as one line of JSON and ends ([Listing what is installed](#listing-what-is-installed)). |
| `--print-profile` | Prints the mod profile a run would play and the version line, and ends ([Mods](#mods)). |

#### `--version`

```sh
open-annihilation --version
```

Prints one line and exits with status 0. It does not open a window, look for
the game data, or read or write preferences or a log file.

```text
Open Annihilation 0.8.0 (macos-universal arm64, 2ac0217b)
```

The version is this release's. The platform is the name the release packages
use (`macos-universal`, `windows-x64`, `windows-x86`, `windows-arm64`,
`linux-x86_64`, `linux-arm64`, `linux-armhf`), then the architecture that is
running (`arm64`, `x86_64`, `x86` or `arm`). The last word is the commit the
build was made from, eight digits. On Windows the program writes the line to
the console it was started from.

`oa-tool --version` prints the same line.

`oa-tool replay builds FILE` reads the builds in a `.tad` or a `.ted` without
playing the recording or loading its map ([replays](replays.md#oa-tool)).
`--game-dir` names the installed game; when it is omitted, `OA_GAME_DIR` is
used. The unit names are that game's, or a mod's with `--mod-dir` (the made-up
mod Ridge, for example). `--json` prints JSON Lines. A file that is not a TA
recording is refused, and so is a recording whose header is cut off before
the unit checks end. A recording cut off after that, mid-record, prints the
builds it holds and a last line `truncated at offset N`, and exits 0. A
frame due more than an hour of ticks beyond the ticks already reached is
refused, and the refusal names the packet's offset and the tick. A
recording whose packets hold route batch records is refused with
`route batches are not read as builds`.

### Game data, folders and files

| Option | What it does |
|---|---|
| `--game-dir PATH` | Plays the Total Annihilation folder at `PATH` for this run, as it stands, without remembering it. It cannot be given with `--choose-game-dir`. With `--game kingdoms`, `PATH` is the Kingdoms folder instead. |
| `--game totala` or `--game kingdoms` | Plays Total Annihilation or Kingdoms for this run. An explicit choice locks switching and leaves the last game unchanged. Ordinary starts use the [game chooser](library.md#games) or the remembered game. Unattended starts without a choice or profile default to Total Annihilation. Kingdoms reads `OA_KINGDOMS_GAME_DIR` when `--game-dir` is not given. A full game start plays the logo unless you use `--skip-intro`. Press a character key to skip playback. The [main menu](../src/kingdoms/ui/screens/mainmenu/README.md) opens the selected panel or plays Credits. Escape returns from a panel. Exit ends the game. Play the Machine opens the skirmish setup. Choose a side for each seat and select a map before Play. Escape returns to setup. Kingdoms takes [some of the options on this page](#options-kingdoms-takes). |
| `--choose-game-dir` | Asks for the Total Annihilation folder even when one is remembered, and remembers the answer. A run nobody watches cannot ask, and refuses it. |
| `--content GAME[:EXPANSION,...]` | The base game and expansions this run plays, by their ids, such as `totala:core-contingency,battle-tactics`, in place of the Library's choice, for this run only ([game content](game-content.md)). |
| `--archive PATH` | Reads this archive in place of the archives the game folder holds; give it once for each archive. A relative path is read from the game folder. |
| `--user-folder PATH` | Your Open Annihilation folder, which holds saved games, screenshots, films, recordings and mods, is `PATH` for this run. |
| `--core-prime-api URL` | Reads Core Prime's replay list from `URL` instead of `https://api.coreprime.net`, and asks that server's `/api/v1` for replay download keys. A check passes a loopback address. |
| `--preferences-file PATH` | Reads and writes the preferences in `PATH` instead of the usual file. Your Open Annihilation folder is then the one beside it ([settings](settings.md#where-the-settings-are-kept)). |
| `--data-dir PATH` | Keeps the data the game unpacks for itself in `PATH`, in place of the system's per-user data folder. |
| `--log-dir PATH` | Writes this run's log into `PATH`, whatever kind of run it is. What the game prints goes into the log too; only `--status-stdout`'s lines stay on standard output. |
| `--open FILE` | Opens a `.oamod`, `.oalang`, `.oamap`, `.oamut`, `.oabrain`, `.oakeys` or `.oareg` file once the main menu shows, as opening it from the desktop does; give it once for each file. Each is asked about before it installs, so a run nobody watches refuses it with status 1: a headless, check or benchmark run, and one on SDL's `dummy` or `offscreen` video driver or under CI, whose refusal names the file. A start that hands the file to the copy already running is not refused. |
| `--install-mod FILE` | The same as `--open FILE`. |
| `--no-game-files-screen` | With no usable game folder, shows the notice with its look-again button instead of the Game files screen, where a system offers both ([game files](game-files.md)). |

The installation guides say where the usual folders are
([macOS](installation/macos.md#where-it-keeps-its-files),
[Windows](installation/windows.md#where-it-keeps-its-files),
[Linux](installation/linux.md#where-it-keeps-its-files)).

#### Options Kingdoms takes

With `--game kingdoms` these are the options of this page that work:

<!-- names: src/kingdoms/app/src/runtime_startup.cpp kingdoms-options without
--check-map-side --check-first-run --update-feed --update-key --update-install-folder
--update-and-quit --updated-from --rolled-back-from --roll-back-reason -->

| For | Options |
|---|---|
| The game, folders and files | `--game`, `--game-dir`, `--user-folder`, `--preferences-file`, `--data-dir`, `--open`, `--install-mod` |
| Mods, mutators and keys | `--mod`, `--mod-dir`, `--base-game`, `--mutator`, `--no-mutators`, `--keys`, `--keys-reset` |
| Display, sound and language | `--skip-intro`, `--mute`, `--first-run`, `--resolution`, `--language` |
| Network play | `--host`, `--join`, `--player-name`, `--game-name`, `--game-password` |
| Recordings and video | `--play-demo`, `--net-record`, `--capture-video`, `--replay-index`, `--output`, `--content`, `--replay-map-pack`, `--replay-seek` |
| Updates and automation | `--update-channel`, `--fark`, `--fark-address`, `--fark-file` |
| Runs without a player | `--headless-check`, `--frames`, `--snapshot`, `--input-events`, `--terrain`, `--match-ticks`, `--seed`, `--trace-digest`, `--give-orders` |
| Brains | `--brain-match`, `--brain-levels`, `--brain-sides`, `--brain-map`, `--brain-shadow`, `--brain-shadow-sections`, `--brain-shadow-log` |

A run that draws a battle or a terrain picture also takes `--renderer=`,
`--hardware-acceleration` and `--no-hardware-acceleration`. The switches of the
engine's own checks and updates are under [Checks](#checks).

Any other option ends the program with a message naming it and exit status 2.
So does `--frames 0`, and `--snapshot` with a window but without `--frames`.

`--resolution` sizes the window and OA dialogs over the fixed menu. With
`--headless-check`, the game opens no window and draws one frame, or the frames
`--frames` asks for; `--frames` ends a run with a window after that many
frames; `--snapshot` writes the picture the run ends on: the window as its
renderer drew it on the last of those frames (a run that ends sooner says so
and writes none), or, with `--headless-check`, the frame in the window's
colours.

### Mods

| Option | What it does |
|---|---|
| `--mod-dir PATH` | Plays the mod folder at `PATH` for this run. It cannot be given with `--base-game`. |
| `--base-game` | Plays without the mod you chose, for this run. |
| `--mod FILE` | Reads the mod profile from `FILE` instead of the folder's own `oamod.yaml`, for development and for mods that ship none. |
| `--print-profile` | Prints the profile a run would play, and the version line, and ends. [Below](#--print-profile). |
| `--accept-unimplemented-hacks` | Accepts, with a warning each, the hacks this build does not implement yet, for development. It needs a mod: `--mod`, `--mod-dir`, `--game-dir` or `--print-profile`. |

[The OAMOD standard](mods/oamod-standard.md#43-command-line-options) says
more about each, and [mods](mods/README.md) how a mod is chosen.

#### `--print-profile`

`--print-profile` prints the resolved mod profile and then the same version
line, and exits. It needs `--mod FILE`, `--mod-dir PATH` or `--game-dir PATH`.
The profile comes first, so a program that reads the profile's JSON still
finds it at the start of the output. The version line is the last line.

### Mutators

| Option | What it does |
|---|---|
| `--mutator PATH\|ID[:OPTION=VALUE,...]` | Applies one mutator to every match this run starts. Repeat it for several, in the order given, each acting on the game as the ones before it left it. `PATH` is a package folder, one that holds `oamut.yaml`. `ID` is a mutator installed in the Mutators folder. Options follow the first `:` that is followed by a name and `=`, as `name=value` pairs joined by `,`. A path that starts with a drive letter, `:` and `/` or `\` keeps that `:` on every platform, so `C:\Mods\pack:factor=4` is the folder `C:\Mods\pack` with `factor` set to 4. A toggle is `true` or `false`, a choice one of its values, and a number a step inside its range. |
| `--no-mutators` | Plays this run with no mutators. A list `--mutator` or a launch file names is refused and logged, even one that is not installed, and no mutator is applied. The last set of each setup is left as it is. |

`--mutator packages/ridge-swift:factor=4` plays the package at that path
with `factor` set to 4. `--mutator ridge-swift --mutator ridge-tough`
plays two installed mutators, ridge-swift first.

A value that is not that form, including an id followed by `:` and no
option, is refused with status 1. A mutator that is not installed, an
option it does not have, a value outside its choices, or a list the
manifests refuse (one id twice, a prerequisite that is not above it, or
two that conflict) is refused with status 2, before the game starts. An
id is refused the same way when no player folder can be worked out.

### Keys

| Option | What it does |
|---|---|
| `--keys ID\|PATH` | Plays this run with one key layout. `ID` is a layout installed in the Keys folder, or `oa-default` for the game's own layout. `PATH` is a folder holding `oakeys.yaml`, that file itself, or a `.oakeys` file. A `.oakeys` file is read in memory. The player's own changes are not laid on top. Nothing is saved: not the layout preference, not an own layout, and not which mods have had their stored keys carried over. In Kingdoms the layout lies over the game's own key table, as an installed one does. |
| `--keys-reset` | Plays this run with `oa-default` and no own changes. Nothing is saved. |

What a layout is, where it is kept, and the chords `oa-default` ships
with, is [Keys](keys.md). `--keys` and `--keys-reset` together are refused with status 1. An id `--keys` names that is not installed, a path it cannot read, a manifest with an error, or a `.oakeys` file the installer refuses, ends the run with status 2 before the game starts; each problem is printed, and nothing is installed or written. `oa-default` is the built-in layout, not an installed folder. A layout named in the preferences, rather than by `--keys`, that is not installed is left unused for that run and `oa-default` is played instead: that does not end the run.

### Display and sound

| Option | What it does |
|---|---|
| `--skip-intro` | Skips the opening films. In Kingdoms this skips the logo. The first Adventure still plays its story intro. |
| `--mute` | Plays no sound. |
| `--first-run` | Shows the welcome at the first main menu again, even when it is done ([first run](first-run.md)). In Kingdoms this is the [welcome over its menu](first-run.md#in-kingdoms). |
| `--resolution WxH` | Opens the window at that size, for this run only, such as `--resolution 1280x720`. |
| `--max-fps N` | The most frames a second, from 30 through 1000, or 0 for no limit, for this run. |
| `--renderer=software\|hardware-2d\|full-3d` | Sets the renderer for this run. |
| `--renderer=legacy-3d`, `--legacy-3d` | Earlier versions' Legacy 3D renderer, which the game no longer has. For this release both start the game as Full 3D (`--renderer=full-3d`) with a warning on the terminal; `--legacy-3d` beside another renderer flag leaves that flag's renderer. A later release refuses both. |
| `--hardware-acceleration[=off\|basic\|full]` | Sets the renderer for this run as the setting before it named it: `off` is Software, `basic` Hardware 2D, `full` Full 3D; alone it is Full 3D. |
| `--no-hardware-acceleration` | Sets the Software renderer for this run. |
| `--experimental-3d` | Accepted for older launch scripts; camera access is now controlled by Graphics → Allow Full 3D Mode, On by default. |
| `--prototype-root-prefix` | Enables the experimental [Q30 body rendering policy](development/root-prefix-rendering.md) for eligible local ground units in an Enhanced Mode match that also has Graphics → Lighter far units on, using Full 3D. Off by default; its GPU transforms and picking follow the linked policy. |
| `--native-density` | Opens the window at the display's own pixel density for this run. |
| `--touch-controls` | Turns the touch controls on with no touch screen ([touch controls](touch-controls.md)). |
| `--enhanced-mode[=on\|off]` | Sets Enhanced Mode for this launch; alone it is On and plays the highest revision. |
| `--no-enhanced-mode` | Starts this launch with Enhanced Mode Off. |
| `--enhanced-revision N` | Plays Enhanced Mode, revision N, for this launch. N is a revision this build plays. Implies Enhanced Mode On. Refused when Enhanced Mode is turned off on the same command, and refused in a battle room unless N is the highest revision. |
| `--enhanced-features LIST` | Plays this launch with a feature set. LIST is a comma list of feature names, or a list whose every item starts with `+` or `-` and is applied to `--enhanced-revision`, or to the highest revision when that flag is absent. Implies Enhanced Mode On. Refused when Enhanced Mode is off, and refused with `--host`, `--join` and `--net-loopback-check`. |

None of these is remembered: [settings](settings.md#for-one-run-the-command-line)
says what each one shows in Settings. 3.1c's `-d` and `-df` choose a window
or full screen, and `-s` and `-w` turn the sound off
([The 3.1c command line](#the-31c-command-line)).

With **Allow Full 3D Mode** enabled in Graphics, a match starts at the classic view. On a Mac,
hold Option and click-drag to orbit; add Shift to pan. Option+R resets to
classic, and Option+U toggles the saved Unlocked Camera setting. These gestures
work with a trackpad's primary click or an ordinary mouse. On other
platforms use Alt in place of Option. Alt/Option+middle-drag also orbits;
middle-drag pans when middle-click pan is enabled.
While rotated, selection and unit orders use the 3D camera; mouse-wheel
zoom keeps the terrain point under the pointer anchored. Shift shows projected
order queues and queued build sites. Escape still opens the menu. Enhanced AA and shadow
settings apply, subject to the preview's rendering limits. The 3D
renderer needs Full hardware acceleration and a graphics card SDL can draw
on through Metal or Vulkan. See the [preview notes](development/pluggable-renderers.md#interactive-skirmish-preview)
for limitations and a weapon-effect test recipe.

For a skirmish or campaign on Revision 1 with one of its features left out,
run:

```sh
./run.sh --skip-intro --enhanced-revision 1 --enhanced-features -route_corner_advance --hardware-acceleration=full
```

An absolute list such as `capacity,local_flow` names the whole set. A name
this build will not play is refused. A battle room refuses a feature list:
`--enhanced-features` is for skirmishes, campaigns and benchmarks; a battle
room plays a revision. The same applies to `--enhanced-revision` below the
highest revision.

This opens the normal frontend. Start a Skirmish or campaign as usual;
the match starts in the classic 2.5D view, and the camera controls above
switch to 3D independently. The choice lasts for this launch and is not
saved in preferences. Saved games and recordings keep their own revision
and features. After leaving one, the next new game uses the command-line
selection again. With no revision named, Enhanced Mode On plays the highest
revision. A benchmark takes the same two flags, and a `--bench` file takes
`enhanced_revision` and `enhanced_features`. Either one applies to that
measured match.

### Network play

| Option | What it does |
|---|---|
| `--host` | Hosts a TCP/IP game at once and opens its battle room. |
| `--join ADDRESS` | Joins the game at `ADDRESS`, an IPv4 address or a host name, at once, and opens its battle room. |
| `--player-name NAME` | Your name in the game. |
| `--game-name NAME` | With `--host`, the game's name; with `--join`, the game to join when several answer at the address. |
| `--game-password PASSWORD` | With `--host`, the game's password; with `--join`, the password sent. |
| `--dplay-guid GUID` | The application GUID this game hosts under and looks for. [Below](#--dplay-guid). |
| `--dplay-port PORT` | The DirectPlay port this game hosts on and looks for games at, from 1 through 65535, in place of the standard 47624. 0 is any port the system has free, for a game that hosts alone, as the battle room checks do. |
| `--net-route-burst MOVERS` | With `--host` or `--join`, a route burst for testing network play: once the match starts, this machine's player is given `MOVERS` Arm kbots (1 to 9999), 100 a tick, in a block of the map clear of every start position and of the other players' blocks, which every machine lays out alike from each player's place in the match. They stand loose, in staggered rows, and only where each can walk its march, so that every one can reach its goal and stand still. At `--net-route-burst-tick` they all set off one row south at once, and the game prints `route burst: player P movers M tick T`, `P` counting the places from 1. A host in Enhanced Mode opens its battle room with a unit limit that holds them beside the commander, unless a launch names the limit; a match whose limit cannot hold them gives none and says why. As it leaves an Enhanced Mode match, each machine prints its `route batches:` line. It cannot be used with `--net-loopback-check`. |
| `--net-route-burst-tick TICK` | With `--net-route-burst`, the tick of the group move: 300 unless given, and no earlier than the ticks the movers take to make plus 30, so that every machine holds them first. |
| `--play-demo FILE` | Plays back a recording, a network game, a skirmish or a campaign mission, a `.tad` or a `.oademo` ([recordings](../README.md#demo-recorder), [replays](replays.md)). |
| `--demo-export FILE` | With `--play-demo`, writes the recording's units and events to `FILE` while it plays, replacing that file, and runs the playback headless. Chat is left out. It cannot be combined with `--replay-keyframe-check` or `--replay-seek`. `--match-ticks` bounds the stretch, and is 600 ticks when left out. Two plays of the same recording write the same file, and the digest and the summary line stay as they are without this option. An alliance line names each recorded player's allies at the start and again whenever they change: `{"kind":"alliance","tick":T,"slot":S,"allies":[S]}`. Each tracks line has an economy line beside it. [Exporting a recording's events](replays.md#exporting-a-recordings-events). |
| `--match-export FILE` | Writes a live headless match's units and events to `FILE` as they happen, in `--demo-export`'s lines, replacing that file: a skirmish, a brain match, a Brain Lab match or a campaign mission, with `--brain-record` or without. The lines of each tick go to the file after that tick, whole, so a reader following the file never finds half a line between ticks. It needs `--headless-check` and `--match-ticks`, and cannot be used with `--play-demo`, `--host`, `--join`, `--net-loopback-check`, `--replay-viewer` or `--battle-benchmark`. The match plays, records and ends exactly as it does without the option. [A live match's export](replays.md#a-live-matchs-export). |
| `--export-tracks TICKS` | The ticks between two tracks lines, each with its economy line, in a `--demo-export` or `--match-export` file, from 1 through 65535; 30 when left out. It needs one of those two options. |
| `--demo-unit-table strict\|ignore` | `ignore` plays a recording back even when its units differ from the game's, for diagnosis only; `strict`, the default, refuses it. |
| `--replay-keyframe-check TICK` | With `--play-demo`, a headless check of keyframes: it takes a keyframe at the start and another at `TICK`, plays 3,000 ticks and notes the digest, restores the second keyframe and plays the same 3,000 ticks again, and prints `keyframe check at TICK: digest A, restored B, same` (or `differs`) with what the keyframe took; the replay then goes on to `--match-ticks`. [Keyframes](replays.md#keyframes-of-a-playback-session). |
| `--replay-speed SPEED` | With `--play-demo`, watches at `SPEED` times the pace the recording sets. `SPEED` is `1/2` (also `0.5` or `.5`), `1`, `2`, `4`, `8` or `16`. **+** and **-** step the same speeds. It does not by itself run headless. In a `--headless-check` run it does not change how the ticks are run: that loop still steps one tick at a time. [Playback](replays.md#playback). |
| `--replay-seek FROM:TO` | With `--play-demo`, when playback reaches or passes tick `FROM` it jumps to tick `TO` and prints `demo seek FROM -> TO: digest HEX in N ms`. Repeat it for another jump. Only one jump is armed at a time, in the order given; a `FROM` already passed when that jump is armed fires at once. A jump back restores the nearest keyframe and plays the rest as fast as the machine can; a jump past what has been watched catches up the same way. It does not by itself run headless. [Playback](replays.md#playback). With `--game kingdoms`, `--headless-check` and `--match-ticks`, a `.tkd` jump prints `Recording keyframe restored at tick N; jump to T simulated S ticks in M ms.` |
| `--replay-brain BRAIN` | With `--play-demo`, seats a replay seat beside recorded players: a read-only copy of BRAIN that reads each player's view of the game and changes nothing. BRAIN is a brain folder, a `.oabrain` file or an installed brain's id. It makes the run a headless check, and cannot be used with `--replay-keyframe-check`, `--replay-seek` or `--check-recording-hook`. [Below](#--replay-brain). |
| `--replay-brain-seats all\|LIST` | The recorded players the replay seats watch, by slot number from 1, separated by commas: `1,2`. `all`, the default, is every recorded player that did not watch the game. A slot that is not a recorded player stops the run. It needs `--replay-brain`. |
| `--replay-brain-level ID` | The replay seats' level, an id from the brain's manifest; its first level when left out. It needs `--replay-brain`. |
| `--replay-brain-option KEY=VALUE` | One of the replay seats' options, as a brain seat takes it. Repeat it for another. It needs `--replay-brain`. |
| `--replay-brain-millis MS` | Real time one replay seat's turn may run, in milliseconds, from 1 through 10000. Left out, the turn keeps the 250 milliseconds a match seat uses. It needs `--replay-brain`. It does not change a match seat. [Below](#--replay-brain). |
| `--net-record FILE` | Records the next game to `FILE`, a network game, a skirmish or a campaign mission, replacing it, in the recorder hack's layout (a `.tad`), whatever the mod's profile says. In Kingdoms it records the next network game as a `.tkd` ([Kingdoms recordings](kingdoms/recordings.md)). |
| `--record-game FILE` | Records the next game to `FILE`, a network game, a skirmish or a campaign mission, replacing it, whatever `open-annihilation.replays.record` says, in a headless run or a check as well: a `.oademo`, or the recorder hack's layout when the name ends in `.tad`. A headless run or a check records a game only when this option or `--net-record` names a file. [Replays](replays.md#recording-a-game) says what is written. |
| `--replay-viewer` | With `--join`, watches a recording another player's replayer is playing to the session: the game presents itself as a viewer of that replay ([recordings](../README.md#demo-recorder)). When the host ends the replay, the host leaves, or the match ends, and a record of the replay was applied, it prints the same `demo summary` line as `--play-demo` ([replays](replays.md#playing-one)). A host that sends no packet for 60 seconds ends the watch with no summary. `--headless-check` with `--join` and `--replay-viewer` plays to that end without a window, sets READY itself once it is seated in the battle room and has reported its own unit types, and sets it again if the room clears the bit (`replay viewer: READY after the unit sync`, printed once), and exits 0. A failed join, or a session that drops before the end, exits non-zero and prints one line: `multiplayer: could not join ADDRESS: NOTICE` when the join fails; `replay viewer: no session within 3 minutes`; `replay viewer: the replay did not start within 5 minutes of the battle room`; `replay viewer: the session was lost before the replay arrived`; `replay viewer: the session was lost`; `replay viewer: the host refused this player before the replay arrived`; `replay viewer: the match ended before the replay arrived`; `replay viewer: no packet from the host for 60 s; the session dropped`; `replay viewer: the session dropped before the replay arrived`; `replay viewer: the run was asked to quit`. |

`--host`, `--join` and the names, the password and the DirectPlay options
are launch settings too: [Launch settings](#launch-settings) gives each one's
field and limits, and any other launch setting may stand beside them. The
README's [network games from the command line](../README.md#network-games-from-the-command-line)
says what the game prints as it hosts or joins.

#### `--dplay-guid`

`--dplay-guid GUID` sets the application GUID this game hosts under and
looks for. A search lists a game only when that game was hosted under the
same GUID, and a game this one hosts answers a search only when the search
asks for that GUID.

Without the option the GUID is Total Annihilation's own,
`{99797420-F5F5-11CF-9827-00A0241496C8}`. Games then stay visible to 3.1c
and to Open Annihilation started without the option. Nothing else about
hosting or joining changes.

The GUID is written with or without braces, in any case:

```text
--dplay-guid {99797420-F5F5-11CF-9827-00A0241496C8}
--dplay-guid 99797420-f5f5-11cf-9827-00a0241496c8
```

Those two are the same GUID. Anything that is not a GUID of that form is
refused, with the message `--dplay-guid expects a GUID, with or without
braces`, and the game ends as it does for any other refused option.

A launcher written for 3.1c starts each mod under a GUID of its own, a
UUIDv5 of Total Annihilation's GUID and the mod's name. Pass that GUID and
this game hosts under it and lists only games hosted under it. A player of
that mod on 3.1c, started with the same GUID, then sees the game. A player
looking under Total Annihilation's own GUID does not. For a mod such as
Ridge, the GUID is the one the launcher uses for Ridge; this game does not
derive it.

`--dplay-guid` stands with `--host` and `--join`. It needs neither: a game
opened from the multiplayer screens uses it too.
See [which games are listed](multiplayer/application-guid.md).

### Launch

| Option | What it does |
|---|---|
| `-c FILE` | Starts a network game from a launch file: an `.oalaunch` file or a launcher's settings file. `-c -` reads it from standard input. This is 3.1c's switch ([below](#the-31c-command-line)). |
| `--launch FILE` | The same as `-c FILE`; `--launch -` reads standard input. |
| the launch settings' options | `--map NAME`, `--metal N`, `--computer-player SIDE` and the rest, one for each setting: [Launch settings](#launch-settings). |
| `--list-content --json` | Prints the installed maps, mods and expansions, for a launcher to choose from ([Listing what is installed](#listing-what-is-installed)). |

[Ways to launch a game](#ways-to-launch-a-game) shows how they work
together.

### Status

| Option | What it does |
|---|---|
| `--status-stdout` | Writes what the game is doing, and how it ended, as one line of JSON for each event on standard output. |
| `--status-file PATH` | Writes the same lines to a file. |
| `--quit-after-game[=after-score]` | Leaves once the game has ended, or, with `=after-score`, once the player has left the score screen. |
| `--fark` | Serves the automation endpoint, through which a program on this machine drives the game ([automation](automation.md)), either game. Kingdoms refuses it with `--headless-check`. |
| `--fark-address 127.0.0.1:PORT\|[::1]:PORT` | The loopback address and port the endpoint listens at. It needs `--fark`. |
| `--fark-file PATH` | Where the endpoint writes its address and token. It needs `--fark`. |
| `--mcp` | Speaks the Model Context Protocol on standard input and standard output, so a program that starts the game can drive it. |
| `--mcp=observe` | The same, listing only the tools that read. |
| `--mcp-http [127.0.0.1:PORT\|[::1]:PORT]` | Serves the same protocol over HTTP on this machine's loopback address, so a program can attach to a game that is already running. With no address, the game picks a port on 127.0.0.1. |
| `--mcp-clock stepped\|realtime` | With `--mcp` or `--mcp-http`, `stepped` runs a single-player match only when asked; `realtime` is the wall clock. A shared match refuses the stepped clock. |

`--status-stdout` writes what the game is doing, and how it ended for
each player, as one JSON object a line on standard output. The game's
own log goes to the log folder, so the lines are the only text there.
`--status-file PATH` writes the same lines to a file. Both options
together write every line to both. `--quit-after-game` leaves once the
game has ended. `--quit-after-game=after-score` waits until the player
has left the score screen. A launch file's `status` group turns the same
options on.

A missing file, or a file the game cannot open, is refused, and the game
ends as it does for any other refused option, before the first line.
See [what a game reports as it is played](multiplayer/status.md).

`--mcp` speaks the Model Context Protocol on standard input and standard
output, so a program that starts the game can drive it
([MCP](mcp.md)). The game's own
log goes to the log folder. `--mcp=observe` lists only the tools that
read. Both mark the battle room ` REMOTED`. The protocol is served from
the main loop, so `--mcp` cannot be used with an option that runs no
main loop or owns it, the same options `--fark` refuses, nor with
`--status-stdout`, which also writes standard output, nor with a launch
read from standard input, nor with `--list-content`. `--mcp-clock stepped`
holds a single-player match until `clock.step` or `clock.run` asks it to
tick, and frames keep drawing. `--mcp-clock realtime` is the wall clock,
which is also the clock when the option is left out. It needs `--mcp` or
`--mcp-http`. When both are on they share one clock, and a step from either
client runs it. A shared match refuses the stepped clock.

`--mcp-http` serves the same protocol at `http://127.0.0.1:PORT/mcp` or
`http://[::1]:PORT/mcp`. The address, a bearer token and the process id
are written to `mcp.json` beside the preferences file, readable only by
the user that owns it. One client is served at a time. It marks the
battle room ` REMOTED`. It can be used with `--mcp`. It cannot be used
with an option that runs no main loop or owns it. It does not share
`--mcp`'s refusal of `--status-stdout`, a launch read from standard
input, or `--list-content`.

### Recordings and video

| Option | What it does |
|---|---|
| `--capture-video PATH.mp4` | Records what the window shows, with its sound, to an MP4 video, in Total Annihilation and in Kingdoms; a switch to the other game ends the video. It needs the `ffmpeg` program ([capturing video](capture.md)). |
| `--showcase arm-first-mission\|skirmish-battle\|base-construction` | Plays a scripted run for a showcase video, in place of a player ([capturing video](capture.md)). |
| `--showcase-seconds SECONDS` | Sets an explicitly staged skirmish battle's duration from 1 through 600 wall-clock seconds; the default is 60. Requires `--showcase skirmish-battle --stage FILE` in the normal game window ([camera tours](capture.md#camera-tours)). |
| `--showcase-tour FILE` | Samples a camera tour on elapsed presentation time during an explicitly staged skirmish battle, without advancing the simulation. Requires `--showcase skirmish-battle --stage FILE` in the normal game window ([camera tours](capture.md#camera-tours)). |
| `--generate-script RECORDING` | Plans a director script's camera shots from a recorded game ([director scripts](director.md)). |
| `--render-script PATH.oascript\|PATH.oamovie` | Renders a director script, or a bundle of one and its recording, to video with its sound ([director scripts](director.md)). With `--hardware-acceleration=full` its frames are drawn by the graphics card's Full tier, with no window ([drawing on the graphics card](director.md#drawing-on-the-graphics-card)). |
| `--replay-index RECORDING` | Replays a `.tad` or `.oademo` without drawing and writes its index to the file `--output` names: its length, how it ended, the markers a timeline shows, each player's totals, the battle's intensity and the result ([the replay index](replays.md#the-replay-index)). It needs `--output`. |
| `--replay-map-pack PATH` | Mounts one kept map pack while `--replay-index` reads the recording. Refused without `--replay-index`. |
| `--output PATH` | Where `--generate-script` writes its script or bundle, the folder `--render-script` renders into, or the file `--replay-index` writes its index to. |
| `--chunks A-B` | The chunks `--render-script` draws, counted from 0. |
| `--stills F,F...` | The frames `--render-script` also writes as pictures, counted from 0. |
| `--frame-times FILE` | Where `--render-script` writes how long each drawn frame took, part by part, and what the frames imply on one thread ([frame times](director.md#frame-times)). |
| `--effect NAME=PERCENT` | The percent `--render-script` draws an effect at, such as `heat-distortion=0`, in place of the run's settings; once for each effect ([the effects](director.md#drawing-on-the-graphics-card)). |

`--play-demo` and `--net-record` are under [Network play](#network-play).

### Checks

The checks drive the game by themselves, with no player, and end with
status 0 when they pass and 1 when they fail; one that cannot run on this
machine, such as one that needs 2 GiB of memory, ends with 77. The engine's
tests run them ([testing](development/testing.md)). Check and Debug builds
hold the self-checks, the `--check-` options, `--reclaim-check` and
`--weapon-fire-check`; the
release packages leave them out and refuse them with a line that says so.
Network play's own checks, the last rows, are in every build.

| Option | What it does |
|---|---|
| `--headless-check` | Runs without a window or sound: reads the game data and checks the main menu, or plays the run the other options set up. |
| `--frames N` | Ends the run after N frames of the main menu's loop. |
| `--language WORD` | Names the interface language for this run by its word, such as `french` or the word a language pack gives. Kingdoms reads the word after its packs are offered, so a pack can add a language the installation did not ship. A shared language choice that names a language the run can show still wins. |
| `--snapshot PATH.ppm` | Writes a picture of what a headless run ends on, such as the main menu, to `PATH`; a check writes its own pictures beside it. |
| `--terrain NAME` | With `--game kingdoms --headless-check --snapshot PATH.ppm`, draws the ground textures around the first start position on a built-in map, in the 256 colours of the map's kingdom. Give the map name without a folder or extension, as in `--terrain "Alkhest Quadrille"`. The picture covers up to 1280 by 960 pixels at the map's own scale. Select a ground renderer with `--renderer` or `--hardware-acceleration`. Software is the default. This run draws one frame, accepts no `--input-events` and starts no match. It omits features, units, fog and water effects. |
| `--input-events PATH.json` | Plays device events from a file at the frames it names, for Kingdoms: a JSON object whose `steps` list holds objects with `frame`, counted from 1 and rising, and `events`, the events the automation endpoint's `input` request takes ([automation.md](automation.md#input)), given just before that frame is drawn. With a window they reach the game as the window's own events; a run with `--headless-check` takes points in the game's space and keys with their `keycode`. An optional `choose` array supplies input events to the first-start picker before the steps. An optional `setup` object presses the setup's window on the first start and after Library › Games › Install ([first-run.md](first-run.md#for-a-run-that-is-driven)). Total Annihilation uses the automation endpoint for its own menu. |
| `--display-modes MODES` | A made-up monitor for a check on SDL's dummy video driver: `WIDTHxHEIGHT[@RATE][/DENSITY]` modes, separated by commas, or `none`. |
| `--force-capable` | Counts the renderer as one the graphics card can scale frames on, for `--bench`, `--check-render-tiers`, `--check-build-preview`, `--check-dialog-backdrop`, `--check-render-corpus`, `--check-engine-settings`, `--check-kill-board`, `--check-photo`, `--check-underwater-features` and `--check-largest-map`, and for a Kingdoms run with `--input-events`, only. |
| `--check-navigation [GROUP]` | Walks the menus and a skirmish through their keys and buttons: every group, or one of `screens`, `orders`, `outcomes`, `zoom`, `zoom-1366x768`, `zoom-1920x1080`, `zoom-2560x1440` and `campaign`. |
| `--check-match-dialogs` | Opens the help dialog over a live match, then the briefing and the in-game dialogs, in the language the preferences file names, such as an installed pack's. |
| `--check-match-menu-presses` | Plays the in-game menus of a skirmish with Tab, the arrows, their letters, both mouse buttons and the wheel, and the lists of saved games with a press and an arrow, a right press, a double press and Space, and lists every press that differs from 3.1c. |
| `--check-match-layers` | Checks the presented match frame against the processor's composition. |
| `--check-render-tiers` | Checks the accelerated drawing of the main menu and a skirmish against the processor's. |
| `--check-match-orders` | Clicks the order page's buttons and checks what the units do, and that Shift draws a queued building's box as bands of the width the zoom asks for. |
| `--check-side-orders` | Clicks each side's order page buttons, whatever prefix their names carry, and checks what the units do. |
| `--check-skirmish-sides` | Clicks the skirmish Side button through every offered side, and back when the game has more than five, and checks the face each side shows. |
| `--check-mod-limits` | Opens Settings on Engine Limits at the menu and in a two-slot skirmish and checks the weapon-type and side rows. |
| `--check-side-data-per-match` | Plays skirmishes and checks each match reads side data again when `gamedata/sidedata.tdf` has changed. |
| `--check-gadget-art-per-match` | Plays three skirmishes and checks a download button's picture appears only in the match whose mod folder holds it. |
| `--check-picture-frames` | Plays a skirmish with a unit whose page's picture has one frame, presses the picture and checks the match plays on, the button drawn without a picture while held and the fault logged once. |
| `--check-build-page-fallback` | Plays a skirmish with a builder whose second page has no GUI file and checks the side's download page shows in its place with the download entries' units; then, with that page unreadable too, checks the page is passed over, the match plays on and the fault is logged once. |
| `--check-factory-orders` | Gives a Kbot Lab a move and checks the unit it builds carries it out. |
| `--check-factory-departure` | Has each factory with a platform build a unit and checks the unit is drawn over the platform as it leaves, at every row of a small scroll. |
| `--check-unit-speech` | Selects and orders the commander and checks what it says. |
| `--check-mutator-layer` | Plays skirmishes with the mutators `--mutator` named and checks the commanders, and that a mutator which does not apply leaves no layer. |
| `--check-mutator-verdicts` | Writes four made-up mutators and checks their verdicts against the installed game, then again from the verdict file. |
| `--check-mutator-dry-run` | Writes two made-up mutators that stack commander turn rate and worker time, and checks each field is held at 65535 with one note. |
| `--check-replay-loadout` | Checks a recorded loadout against the installed mutators, plays it for one skirmish and puts the player's own list back. |
| `--check-download-builds` | Builds a unit from a download page, and checks the queued counts on its buttons. |
| `--check-stockpile-builds` | Queues and builds rounds for every unit that stockpiles, through a save and a load. |
| `--check-unit-page-memory` | Checks each unit keeps its order page through reselection, a save and a load. |
| `--check-side-column` | Checks the commander's build pages fit the side column at several window sizes. |
| `--check-match-bars` | Checks the top and bottom bars reach the window's edge at several shapes. |
| `--check-unit-pages whole\|scaled:TYPE,...` | Checks the named unit types' pages at several window sizes. |
| `--check-kill-board` | Checks the kills board F4 shows. |
| `--check-paused-save` | Checks that a paused skirmish loads running both with `--load` and from the dialog, and that Restart starts it running too. Checks the first turn of a sonar station in a skirmish saved running and the first frames of moving trees on Aqua Verdigris. |
| `--check-saved-brains` | Saves a skirmish a brain plays, loads it with that brain's state, and asks to load with the built-in player when the brain is missing. |
| `--check-simulation-hash` | Checks the simulation hash with no mod, with a mod and after a Developer Mode override. |
| `--check-game-restart` | Starts a headless skirmish, shuts it down and starts it again, and compares the two match digests. Desktop builds also compare against a fresh process. |
| `--check-game-switch` | Plays a skirmish, switches to Kingdoms and back in the same process, and compares the two match digests. Desktop builds also compare against a fresh process. |
| `--check-enhanced-mode` | Checks the highest revision and named feature sets, independent graphics choices, fixed match rules and save/replay restoration. Requires an isolated `--preferences-file`. |
| `--check-zoom-memory` | Zooms a large battlefield out and back with a small model budget. |
| `--check-unit-language TAG` | Checks units' names and descriptions show in the language `TAG` names. |
| `--check-language-switch` | Changes the language over the main menu and over a skirmish, from Simplified Chinese, or the installed pack's language `--check-language TAG` names, to English and German and back. |
| `--check-language-registry` | Lists every language the game knows. |
| `--check-language-notice` | Shows the notice for a language that is only available to download. |
| `--check-first-run` | Walks the welcome at the first main menu. Kingdoms walks nothing by itself: with `--first-run`, its welcome also lists the language packs of the check's own registry. |
| `--check-setup-window` | Walks the window before the game: the language, the game and the copy. |
| `--check-window-place` | Checks the next start opens the window at the same size and place. |
| `--check-progress` | Shows the progress dialog for a slow piece of work. |
| `--update-channel stable\|testing` | Every build. For one run, looks for a new release on that channel in place of Settings › Developer › Update channel, which it does not change ([the testing channel](updates.md#the-testing-channel)). |
| `--update-feed URL` | For one run, looks for a new release at this feed instead of the published one. With the testing channel, the run reads `testing-2.json` beside it. A self-check. |
| `--update-key ID=ed25519:KEY` | A key that may sign the `--update-feed` feed. Give it once for each key. Needs `--update-feed`. A self-check. |
| `--check-engine-feed` | Checks looking for a new release against a feed the check serves, and the report of a check to the address that feed names on the same server. |
| `--updated-from VERSION` | Every build. The version this start replaced. The first settled main menu shows "Updated to …" once when this copy is newer. |
| `--rolled-back-from VERSION` | Every build. The version this start replaced by rolling back. Used with `--roll-back-reason`. The first settled main menu says "Back on …". |
| `--roll-back-reason failed-starts or player` | Every build. Why the roll back happened. Used with `--rolled-back-from`. |
| `--check-update-roll-back` | Checks confirming a version, the roll-back prompt, Settings' Roll back… and that a check is not counted as a start. The confirm case also leaves the receipt of a failed install and checks the recovery screen shows it once and holds its release. |
| `--roll-back-case NAME` | With `--check-update-roll-back`, which part to run: `guard`, `confirm`, `prompt` or `settings`. Needs `--check-update-roll-back`. |
| `--update-install-folder DIR` | A self-check. With `--update-feed`, the route is that folder, so a download can be handed to the helper in a test. Needs `--update-feed`. |
| `--update-and-quit` | A self-check. Needs `--update-feed`. At the settled main menu, downloads where there is a route, with no prompt, and quits when the file is ready so the hand-off follows. With no offer or no route, quits with status 1. |
| `--check-update-offer` | Shows the update question against a feed the check serves, including its notes, and checks it waits out a match, a message and Settings, and asks for a release on the testing channel. |
| `--check-update-download` | Serves a feed and a package and checks the download, Pause and Resume from the main menu's update pill and from the update centre it opens, the pause during a match, the ready prompt, Settings and the recorded hand-off. |
| `--update-download-case NAME` | With `--check-update-download`, which part to run: `corrupt` (a package that fails its check is deleted and nothing is queued), `background` (Download automatically fetches with no offer, the ready prompt shows first, and Keep it ready schedules nothing), `no-offer` (with `--update-and-quit`, a feed with nothing newer), `cancel` (Cancel download in the update centre keeps no part and no file and goes back to the offer) or `pictures` (draws every update screen in each state at 640x480, 1280x720 and 1920x1080 from made-up states, writes `update-<screen>-<state>-<w>x<h>.png` to its folder and fetches nothing). With none, the whole download is checked. Needs `--check-update-download`. |
| `--check-icloud-wait` | On macOS, holds one evicted archive's read and checks the window keeps drawing the iCloud line, then continues. Elsewhere, checks the line never names iCloud. |
| `--check-text-fit` | Opens every Open Annihilation screen in each built-in language and Simplified Chinese at two sizes, and fails when a text does not fit. |
| `--check-language TAG` | With `--check-text-fit`, the language to check in place of those, such as an installed pack's (`uk`); give it once for each. With `--check-language-switch`, the language it starts in. The language must be one the game shows. |
| `--check-folder-chooser` | Chooses the game folder in the game's own locator. |
| `--check-patrol-reclaim` | Checks a construction kbot on patrol reclaims on its way. |
| `--check-reclaim-cursor` | Checks the cursor over trees, features and wrecks. |
| `--check-wreck-pick` | Checks a sunken wreck and a wreck on high ground are picked where they are drawn. |
| `--check-map-feature-sight` | Checks a map's dragon's teeth out of sight are drawn with `ui.map-features-ignore-los` on and hidden with it off, in a running skirmish. Needs a profile with the hack on. |
| `--check-underwater-features` | Draws metal patches under the water, in open water, at a shore and at the edge of a unit's sight, in every tier, and checks each against the processor's picture. |
| `--check-click-snap` | Checks the cursor RECLAIM shows beside a wreck, and where a RECLAIM click there and a metal extractor's build click beside a deposit land, with `ui.click-snap` on or off. |
| `--check-player-mute` | Checks that `.mute` and `.unmute`, typed in the chat line and in the silent player's window, are not sent, and that a muted player's chat is hidden, with `ui.player-mute` on. |
| `--check-build-past-edge` | Checks the build cursor refuses a geothermal plant over a vent past the map's bottom edge, which the simulation lets through, and places sites within the map, in a skirmish on a map with such vents (Kill the Middle). |
| `--check-build-preview` | Checks the building drawn under the build cursor. |
| `--check-dialog-backdrop` | Checks that the briefing, the save dialog and the help dialog over a paused match leave the battlefield as the match showed it, in every tier. |
| `--check-render-corpus FILE` | Draws eight scenes of Total Annihilation's default view at `640x480` and `1280x1024`, zoom 1, in Software and in Full 3D (Full tier), and checks them against the digests and the counts of differing pixels pinned in `FILE`, and against the limits on how far Full 3D may differ from Software ([testing.md](development/testing.md)). |
| `--check-share-dialog-size` | Checks the share dialog in a 1024x768 window, with `--mod-dir`: the game's own at the interface's scale, and one laid out for 1024x768 at its own size where the game places it, a press on its OK landing on OK. |
| `--check-megamap-clicks` | Checks clicks on the megamap. |
| `--check-single-player-offers` | Opens Single Player and checks New Campaign and Any Mission when a side has a campaign, and when neither side has one, and that Any Mission's bone meets no other button and draws without its backdrop. |
| `--check-radar-orders` | Checks presses on the radar for every order, and the view it outlines when turned and tilted. |
| `--check-pointer-interfaces` | Drives the pointer's buttons in both interface types. |
| `--check-hardware-cursor` | Checks the Hardware cursor setting in a window: the system's pointer shows the game's cursor on the main menu and in a skirmish, and the game draws it when the setting is off. |
| `--check-key-latches` | Checks a latched Shift and Space, then sticky Ctrl and Alt, on a skirmish, and that a click on a latch's chip gives no order and selects nothing. |
| `--check-typed-lines` | Edits the chat line, a whiteboard marker's text and a save's name in a skirmish with the editing keys, types and pastes into each, and checks that the view stays. Needs a mod with `ui.whiteboard` on. |
| `--check-hold-confirm` | Checks Hold to confirm: self-destruct, the order button and the surrender question, on a skirmish. |
| `--check-away-pause` | Checks When the window loses focus: Pause single player pauses while the window is away and goes on a moment after it is back, the player's own pause stays, Keep playing plays on, and a multiplayer game never pauses. With `--campaign` and `--mission` it starts that mission; otherwise it starts a skirmish. |
| `--check-order-wheel` | Checks the order wheel on a skirmish: a held right or middle button opens it, a short click and a drag do not, the cursor follows the mouse while it is open, letting go or clicking on a wedge gives that order, and one click elsewhere closes it; a hold over the keys overlay, over Settings or under a modal screen opens none; in full screen too, and in the turned view when the graphics card's Full tier draws it. |
| `--check-key-table FILE` | Drives every key, click and wheel turn the match answers and compares what each did with FILE. |
| `--check-key-timing` | Checks slow keys, bounce keys, the double-press time, the player's key repeat and the drag threshold. |
| `--check-pointer-keys` | Drives the pointer from the numpad on the main menu and in a skirmish. |
| `--check-pad-controls` | Drives the gamepad controls with SDL's virtual pads ([controllers](controllers.md)). |
| `--check-touch-controls` | Drives the touch controls with finger events ([touch controls](touch-controls.md)). |
| `--check-running-while-inactive` | Checks the game keeps running while its window is inactive, when it must. |
| `--check-game-files` | Drives the Game files screen through a route ([game files](game-files.md)). |
| `--game-files-route folder\|demo\|copy-yourself\|manage` | The route `--check-game-files` takes. |
| `--game-files-expect main-menu\|stopped-kept\|resumed\|not-a-game\|short-space\|next-start` | What `--check-game-files` expects the route to reach. |
| `--game-files-source PATH` | The folder or installer the check's picker answers with. |
| `--game-files-free-bytes N` | The free space the check reports. |
| `--game-files-copy-rate BYTES` | The bytes a second the check's copy is held to. |
| `--game-files-stop-after BYTES` | Presses STOP once the check's copy has copied this much. |
| `--check-content-copy PATH` | Copies a small fixture into `PATH` and checks the copy, and does nothing else. |
| `--check-installer FILE` | Lists the bundles a recognised installer holds and every file's SHA-256, and copies nothing. |
| `--check-multiplayer-menu` | Clicks MULTI and checks the multiplayer screens. |
| `--check-load-save` | Checks the save and load dialogs. |
| `--check-frontend-controls` | Clicks every option of the skirmish, campaign and options screens. |
| `--check-scroll-bars` | Drives the scroll bars of the lists and the options. |
| `--check-engine-settings` | Drives Open Annihilation's own settings. |
| `--check-registered-kit` | Drives a settings page, a screen, a notice and a prompt registered from inside the engine. |
| `--check-brain-lab` | Opens the Brain Lab setup from the Library's Brains tab and checks it: a map chosen in the map browser by keys and by pointer, the start positions marked, ten seats at five window sizes, and a map with too few start positions. Then it starts a match and checks how it is watched, Restart, the views, that nothing selects a seat's unit, and then its panels: the seat bar, the clock, the console and the timeline, with a brain that prints, is refused and stops, and the unit inspector, whose fields must be the match's own and which must leave the match's digest as it was; then a brain's `brain.debug` drawing, which must show in its colours, hide with D and with the console's seat filter, and leave the digest as it was too; then a click on a stop's line, which must open the editor at its line; then an installed brain edited in its Workbench copy: the editor must leave E and R to the match until a click gives its lines the keys, mark a mistake's line on save, fold and unfold the brain's blocks with the fold keys and marks, keep a fold through a save and a change from another editor, and show what Find finds; a reload mid-match whose `start` must receive what `save` kept, and the match played again to a tick it passed, which must reach the digest it had there and keep the camera, the seat's view and the console's filters; then a brain that calls `brain.debug.pause`, which must stop the match at each call with the editor at its line, be run past with Ignore pauses, and leave the digests as they were whether its pauses stop it or not, played or replayed. With `--snapshot`, writes the setup, the panels, the inspector and the editor at 640x480, 1280x720, 1920x1080, 2560x1440 and 3840x2160 (`setup-`, `panels-`, `inspector-` and `editor-` and the size), and `setup-map`, `picker`, `setup-hover`, `setup-random`, `setup-few-starts`, `setup-pack` (when a map pack is installed), `match-whole-map`, `match-seat-1`, `panels-collapsed`, `panels-resized`, `panels-inspector`, `panels-inspector-sections`, `panels-floating`, `panels-brain`, `panels-debug`, `panels-editor`, `panels-folded`, `panels-find`, `panels-replayed` and `panels-paused`. |
| `--check-kit-gallery` | Opens the UI kit's gallery at three window sizes. |
| `--check-user-folder` | Drives your Open Annihilation folder and its buttons in Settings. |
| `--check-mod-switch` | Switches the mod thirteen times and checks the memory in use stays level. |
| `--check-map-packs` | Checks which maps of two map packs the skirmish list shows. |
| `--check-map-pack-lists` | Installs a map pack while both map lists exist. |
| `--check-mod-map-settings` | Checks a mod's settings for a map pack's map, with `--mod-dir`. |
| `--check-map-side` | With `--mod-dir`, writes a map of 1,282 attribute cells and checks `select_map`. With no profile it returns 0 and the refusal is "This map is larger than this game plays." With `--mod` whose `limits.map-side` is 2,040, `select_map` keeps the map. |
| `--check-largest-map` | With `--mod-dir` and `--resolution 640x480`, writes one map, starts a match on it and steps the view to Whole map. With `--mod` whose `limits.map-side` is 2,040 the map is 2,040 attribute cells; with no profile it is the original 1,280. A second tile fills the far corner of the map the player sees. The run prints the renderer, the zoom, the peak resident memory, the bytes of the grids that grow with the side, and the digests of the minimap and of that far view, and compares the digests with the ones stored beside the check. The three renderers write the same pictures. It stops when the peak passes that renderer's ceiling for the side: the highest peak measured (30 runs at 2,040 cells, 10 at 1,280) plus 4 MiB. At 2,040 cells software and hardware-2d must also stay under the 256 MiB floor, which is printed beside the peak. The match reads the prepared map's height ranges, metal and feature words into its canonical plots and releases each grid once read, and another player's coverage is made only when a stamp first counts for that player, so the grid account checks that none of those copies is held. A build with the address sanitizer prints the peak and asserts no ceiling. `--renderer=hardware-2d` and `--renderer=full-3d` need `--force-capable`. |
| `--check-map-browser` | Checks the map browser at four window sizes, and More maps… on the skirmish map picker and, in a battle room it hosts alone, the room's map dialog: a button in the dialog's own art, as large as Cancel and on its row, its right edge the list's, clear of every other control and of the frames painted round them. |
| `--check-key-editor` | Checks the key editor at 640x480, 1280x720 and 1920x1080, on the menus and in a paused skirmish. |
| `--check-replay-viewer` | Records a short skirmish of two players and one of three, and checks each replay opens over the host's commander; then watches the three-player one and presses the playback bar. The players' stats stand at the battlefield's top right at each size and on a phone, list every recorded player and no watcher in the View control's colours, and F4 hides them. The top bar shows only with one player's view. The skirmish's in-game menu offers Save Game, and the replay's shows it greyed, out of reach of a click, its key and the focus. Choosing a player none of whose units is in the picture moves the camera onto their commander; choosing one with a unit in it, or every player, leaves the camera. With `--snapshot`, writes `replay-viewer-<w>x<h>.ppm` at 640x480, 1280x720 and 1920x1080, `replay-viewer-852x393-phone.ppm`, `replay-viewer-1280x720-player.ppm` with one player's view, and `replay-viewer-game-menu.ppm` with the replay's in-game menu. The run's digest matches a straight playback. |
| `--check-key-capture` | Captures a chord and settles a clash in the key editor, over a paused skirmish: the clash question's outcome written only by its confirm button, the question opening and following the pointer in under 100 ms each, Escape held for a second, Find by key, and a draft clash settled from Settle…. |
| `--check-key-views` | Checks the key editor's keyboard and mouse at 640x480, 1280x720 and 1920x1080. |
| `--check-key-share` | Checks sharing, pasting and importing a key layout at 640x480, 1280x720 and 1920x1080, then a dropped layout that is refused and one that is installed. With `--snapshot`, writes key-share, key-paste and key-import pictures. |
| `--check-keys-overlay` | Checks the keys overlay in a skirmish, with `--mod-dir` and `--user-folder`: Primary+/ and Escape, Edit keys…, the order and build cell badges, the help lines, the rotate hint and a latched QUEUE in the overlay. Then the overlays' places: Settings › Accessibility's Move overlays, off by default, turned on; Arrange… opening a picture of the match on the main menu and in a match, its handles dragged on the 8-point grid, Cancel and Reset; the keys overlay, a latched QUEUE's chip and the chat line at their places in a second skirmish, and back where they lay themselves out with Move overlays off; the in-game menu's OA Settings button as wide as Resume. Run again on the same preferences, it finds the keys overlay and the chat line where they were left. With `--snapshot`, writes the overlay and the badges at 640x480, 1280x720 and 1920x1080, Arrange Overlays in both looks at 640x480, 800x600 and 1280x720, and the placed overlays, the in-game menu and the rounded Settings at 640x480 and 1280x720. |
| `--check-build-cards` | Checks Build cards in a skirmish with the pointer over the commander's build pictures: off draws none, on draws one at 640x480, 1024x768, 1920x1080 and 3840x2160, inside the battlefield and clear of the picture, with the bottom bar's line unchanged; the card goes with the pointer, is drawn in the modern fonts and in French, and a solar collector takes the time its card gives. With `--snapshot`, writes the pictures. |
| `--check-selection-keys` | Presses each of 3.1c's Ctrl+letter keys in a skirmish as the system sends them, with the pointer moving between the key's events, and checks the selection each makes from the units' Category words (Ctrl+R the radar, sonar and jammer units, with their rings on the minimap; Ctrl+P the combat aircraft), Ctrl+Shift+R and Ctrl+Shift+P adding, Ctrl+1 and its group key, Group keys centre the view each way (one press leaves the view, two quick presses centre it, two slow presses do not, Never leaves it, and On every press centres a later press past the double-press time), and Primary+/ opening and closing the keys overlay. Runs under a mod with `--mod-dir`. |
| `--check-mutator-button` | Checks Mutators on the skirmish setup and the campaign launch at 640x480 and 1280x720: the room's own on and off button, as large as Previous Menu, right of the title and clear of every frame the setup's picture paints (on the skirmish setup left of Enhanced Mode; on NEWGAME and Any Mission at the top of Difficulty's column), reading "Mutators", automation "Mutators · off" and "Mutators · N on", the card the pointer shows on it and which goes when the picker opens, Tab, a finger's reach, Y, the remembered set and the set a start hands on. |
| `--check-mutator-room` | Hosts a battle room alone and checks Mutators left of the Enhanced Mode switch, the room's own on and off button as large as Select Map, with room between it, the title, the switch and the columns' titles, at 640x480 and 1280x720, reading "Mutators", automation "Mutators · off" and "Mutators · N on" with its lamp, the remembered multiplayer set, the chat lines, the button while the room's options are locked, and, with the room's controls moved where some mods' GUIs put them, the button meeting no control and returning beside the switch once they return. |
| `--check-brain-room` | Hosts a battle room alone and checks each computer row at 640x480 and 1280x720: its Resolution cell naming the brain and its Mem cell the level over the room's greyed difficulty, the notch on its name opening the brain menu, the built-in player and its level, a press on the Mem cell stepping the built-in player's difficulty, with and without a brain installed, and a brain's level, Use for every computer seat, the hover card, and the cell meeting no control of the room but its row's empty screen-size column. |
| `--check-enhanced-room` | Hosts a battle room alone and checks its Enhanced Mode switch at 640x480 and 1280x720: the label "Enhanced Mode" over the switch right of BATTLE ROOM, its right edge the player list's, meeting no control of the room nor Mutators; in rooms laid out afresh, the room's own controls moved into that strip where some mods' GUIs put them, the switch at a free place, still meeting no control, and back in the strip once they return; its text for automation, "Enhanced Mode · Revision 2" or "Enhanced Mode · off", and its lamp; the switch starting from Settings, a press and Return turning it, Tab reaching it after the host's own row; a seated 3.1c Visitor and an Open Annihilation Visitor without a revision each turning the room Off with its line, and their leaving bringing Revision 2 back with one line; the line beside START while a record is on its way; a launch that locks the room's options and a Boneyards room; and the lines in each language 3.1c ships with. It writes `enhanced-room-<state>-<w>x<h>.png` in the working folder. |
| `--check-guest-mutators` | Joins a battle room another game hosts (with `--join`) and checks the guest's Mutators button at 640x480 and 1280x720: left of the Enhanced Mode switch in the 3.1c room, both grayed with their lamps out, and, with the room's own controls moved where some mods' GUIs put them, meeting no control of the room nor the Enhanced Mode switch, inside the room, and back beside the switch once the controls return, and that Yes and Information on new keys open the host's mutators and the button's card. It writes `guest-mutators-<state>-<w>x<h>.png` in the working folder. |
| `--check-enhanced-skirmish` | Opens the skirmish setup and checks its Enhanced Mode switch at 640x480, 1280x720 and 2560x1440: the label "Enhanced Mode" over the switch right of SKIRMISH SETUP, at the head of the rules column with Commander's edges, meeting no gadget and no other part of the layer; its text for automation, "Enhanced Mode · Revision 2" or "Enhanced Mode · off", its lamp and its card; a press, Return, Space, the pad's A and a finger turning Settings' Enhanced Mode and saving it, Tab reaching it after Previous Menu and Up from Commander; Settings showing its choice, and Settings' choice showing on it; and a skirmish started On recording Revision 2 and one started Off recording 3.1c's rules. With `--enhanced-mode` or `--no-enhanced-mode` it checks instead that the switch shows the run's choice grayed, with Settings' lock words, and saves nothing. It writes `enhanced-skirmish-<state>-<w>x<h>.png` in the working folder. |
| `--presence-without-enhanced-mode` | Sends no Enhanced Mode revision in the battle room's presence record, as Open Annihilation 0.9.2 and older do, so a room this machine sits in plays Off. For the battle room's checks. |
| `--check-mutator-picker` | Checks the mutator picker at four window sizes, including a cancelled download, a check after an install, USE THESE fetching one, a download already under way, and the runtime's own feed. |
| `--check-brain-picker` | Checks the brain picker at four window sizes: the row order, a locked brain, the level, USE THIS, every computer seat, CANCEL, the keys, the controller, and the runtime's own feed. |
| `--check-brain-seat-buttons` | Checks each computer row's brain on the skirmish setup at 640x480 and 1280x720: the row's own Player button naming it, with the notch at its right end, the label, Tab, the brain menu from the notch, Return and the right button, its levels, Options… opening the brain picker, Use for every computer seat, the hover card, the left button keeping 3.1c's own press, and the brains a start seats. |
| `--check-brain-campaign` | Checks the campaign computer player's button on NEWGAME and Any Mission at 640x480 and 1280x720: its place under Difficulty, the label, Tab, the brain menu without Use for every computer seat, the brain the first mission seats and the seat a loaded campaign save leaves. |
| `--check-mutator-prompts` | Checks the questions a stopped skirmish start, a crash and Get mutators ask: Start without it, Back, Forget it and Retry. Then the host's "The game did not start" for a guest without its release and for one with it. |
| `--check-mod-warning` | Checks the warning for a mod whose files are missing. |
| `--check-mod-install` | Installs, rolls back and replaces made-up mod packages. |
| `--check-language-install` | Installs a language pack from a dropped file. |
| `--check-shader-install` | Opens both example shader packages and answers the main menu’s install questions. |
| `--check-challenge` | Shows a made-up check that you are a person. |
| `--check-registries` | Adds, switches and removes a registry in Settings › Downloads. |
| `--check-library` | Opens the Library over made-up packages and carries out its actions. |
| `--check-library-install` | Installs made-up mod packages from three registries while the Library shows. |
| `--check-library-map-previews` | Checks the Library's map pictures. |
| `--check-library-content` | Turns Core Contingency off in the Library, and chooses the demo when its installer is there. |
| `--check-library-update-question` | At 640x480, confirms a rules-changing update fifty times and requires the Library to stay open with its tabs. |
| `--check-library-replays` | Writes made-up replays, from the recorded game `library-replays-source.oademo` in the working folder, into the player's folder and walks the Library's Replays section: third in the section list with no replay and with some, Watch and the way back to the same row, Keep read back from `kept.json`, the filters, the kind menu, the search and the sort, Turn on recording, and Export of one replay as a `.oademo` and of three as `.tad` files into `Exported replays`. Then the old-replays question, Keep them all, a second consideration that asks nothing, and Let them go, which moves the replays that are due and leaves a kept replay, one whose bytes changed after Keep, an imported one, a downloaded one, one marked exported and both copies of one kept recording. Exporting a replay older than the span marks it, and the next consideration leaves that replay while one of the same age goes. A cut `exported.json` is set aside, and while that file is there an export writes nothing and old replays stay. Deleting a replay while `exported.json` is damaged writes no new file, and the next start leaves the exported replays. Delete, confirmed beside the button, moves marked replays to the trash; deleting one copy leaves the other kept; a delete the trash refuses leaves the file and says so; a damaged `kept.json` is set aside and its whole marks are kept, a kept file whose bytes changed still reads Kept, and pressing Keep on another replay and considering again leaves the earlier kept replays. With `--snapshot`, the section and the Export dialog at 640x480, 960x540, 1280x720 and 1920x1080. Removes what it wrote as it ends. |
| `--check-library-replay PATH` | Walks one replay already in the player's `Recordings` folder (`PATH` below it, `/` between folders) through the Library, whatever its length: listed with what its file says, given its timeline by the Library's own background read, watched to the middle and left, watched from there by the replay's own jump to its end with no error, and exported into `Exported replays` as a `.oademo` holding the same recording and as a `.tad`, each the size the Export dialog measured. Prints `library replay:` lines and its own peak memory after the replay has played. A replay the background read cannot read is pressed Watch on all the same: the walk prints what its card says, then fails. Removes `Exported replays` as it ends. `tools/check_native_library_replays.py` places the replay and runs it. |
| `--check-replay-import` | Copies a made-up `.oademo` and a made-up `.tad` into `Recordings/Imported`, selects each in the Library, copies nothing when either is opened again, leaves sector 6 out of the `.tad`, and refuses a damaged file and a version this game does not play, each with its sentence. Clears `Recordings` as it starts and again as it ends. |
| `--check-replays-content` | Reads `replays-content.facts` in the working folder. `prepare` writes the packages. `play` adds the loopback registry the facts name, shows a replay that needs that registry's older map pack and its mutator, fetches both with one press and plays, and shows a release the catalogue does not list. `offline` reads the same replay with the registry stopped. `beside` starts with Ridge 2.9 installed, fetches 2.8 into `Replay releases` beside it, plays, and puts 2.9 back, including after a stop. With the registry then stopped, Watch plays the kept 2.8 and puts 2.9 back again. That copy is then moved to `Mods/ridge-2.8`, as Install alongside leaves it, and Watch plays that folder. `update` starts with Ridge 2.8 in `Mods/ridge` and No Mod chosen, updates it to 2.9 with **Update all**, and in the same run the replay offers **Get Ridge 2.8 and watch**. `packs` plays a replay of a hand-copied map pack with no fetch, then fetches an older release of that pack into `Replay releases`, plays it, and leaves the pack in `Maps`. With `--snapshot`, the card at 1280x720. |
| `--check-replays-core-prime` | Reads `core-prime.facts` in the working folder. `play` lists the loopback feed `--core-prime-api` names, asks for the next page, filters by planet, downloads a replay, reads a release that changed, refuses a file whose digest differs, and watches the replay it saved. `offline` reads the list with that server stopped. With `--snapshot`, the section at 1280x720. |
| `--check-renderer-proof` | Draws a fixed terrain scene offscreen from the installed game and compares its classic projection with the experimental renderer. `--snapshot` names the output location. |
| `--check-live-renderer` | Checks the live renderer headlessly in a TA skirmish. In Kingdoms it turns the view of a `--terrain` snapshot. The processor draws that view, or a graphics card where the environment's `SDL_VIDEO_DRIVER` names a display that reaches one; the report's `Renderer:` line says which. |
| `--check-renderer-ladder` | Forces each renderer failure in TA and checks that play continues. For a Kingdoms terrain, skirmish or campaign snapshot, compares the named renderer to Software: Hardware 2D pixel for pixel, Full 3D by the [blend rule](kingdoms/rendering.md#the-blend-rule). Omit `--renderer` to check every renderer and save Software. |
| `--render-fault POINT[@FRAME]` | Forces only that failure, for `--check-renderer-ladder`. |
| `--check-briefing-narration` | Checks a briefing's narration plays and stops when it should. |
| `--check-director-view` | Checks the director's view of a headless skirmish. |
| `--check-photo [mode\|time\|camera\|capture\|live\|keys\|panel\|sizes\|pad-touch\|looks\|replay\|depth-live\|tiles\|poster\|tiles-live\|close]` | Checks photo mode in a window. `mode` enters, hides the interface and leaves. `time` freezes, steps, draws between ticks and runs slowly, then holds a picture in a shared match. `camera` frames from the whole map to eight times, pans, follows and turns. `capture` saves a photo of the battlefield in the render mode in use. `live` saves a photo of the turned view, and skips when no graphics device can draw it. `keys` presses each photo command, then Take photo moved to K. `panel` walks the photo panel, hides it, cycles the guides and crops a square photo. `sizes` saves Screen, smooth edges and photos larger than the window, in the render mode in use. `pad-touch` opens photo mode with a controller, takes a photo, freezes, hides the panel and leaves with its buttons, then opens it from a phone's MENU and frames and takes a photo by touch. `looks` saves a photo of each colour grade on the capture check's fight, and the same fight with no look. `replay` plays the recording named by `--play-demo`, seeks, steps and takes a photo, then plays on to the recording's end. `depth-live` saves one frozen turned frame with depth of field, one with haze, and that frame with both off, and skips when no device can draw the turned view or the card keeps no depth. `tiles` freezes one Full frame and draws a 2× photo whole, then again in tiles, and requires the pictures to match within 0.01% of their pixels, with no seam along a tile edge (0.5% below zoom 1 on SDL's software renderer). Without `--force-capable` it needs a graphics card to draw Full and skips with status 77 where none does. `poster` freezes one frame and saves a poster two views wide at the game's own scale, equal to two photos of that tick placed side by side. With `--hardware-acceleration=full --force-capable` that poster is drawn in tiles and held to those photos within the same tile bound. `tiles-live` freezes one turned frame and draws a photo whole, then again in tiles, and requires no differing pixel on a tile edge. It skips with status 77 when no device can draw the turned view. `close` asks a request to close the window over photo mode, answers No, then Escape, each going back to photo mode as it was, then Yes, which ends the run. |
| `--check-director-render` | Renders a small director script and checks the files it writes; with `--hardware-acceleration=full`, on the graphics card's Full tier. |
| `--check-interpolation` | Checks the frames drawn between ticks, and the frames at whole ticks with Smooth motion Off. |
| `--check-unit-playout` | Checks another machine's units move evenly. |
| `--reclaim-check` | Has the commander reclaim the nearest feature in a headless skirmish. |
| `--weapon-fire-check TYPE` | In a headless skirmish of `--match-ticks` ticks, places `TYPE` and checks its first weapon fires at a unit and a feature. |
| `--net-loopback-check TICKS` | Hosts and joins a match in one process over 127.0.0.1 and compares both worlds after `TICKS` ticks. |
| `--net-loopback-photo` | The loopback check's host enters photo mode, holds the picture and leaves. |
| `--net-loopback-watcher` | The loopback check's joiner watches. |
| `--net-loopback-computer` | The loopback check's host seats a computer player. |
| `--net-loopback-shooter TYPE` | The loopback check's host makes one finished `TYPE` beside its commander, and that unit fires at the ground beside the commander's aim point. |
| `--net-loopback-route-burst MOVERS` | The loopback check's host is given `MOVERS` units and, at tick 300, moves them all at once; with `--enhanced-mode` the check reports the route batches that carry the burst and requires both worlds to agree. |
| `--net-loopback-loss PERCENT` | With `--net-loopback-route-burst`, once the movers stand on both machines each machine loses `PERCENT` of the frames it sends, as `-e` does. |
| `--net-loopback-each-ai` | The loopback check's host and joiner each seat a computer player. |
| `--net-loopback-fixed-starts` | The loopback check's host fixes the start positions. |
| `--check-host-not-found` | Checks a joiner whose host is never found. |
| `--check-opened-launch start\|menu FILE` | Opens `FILE` as the system opens a launch file: as the game starts, before its window opens, or once the main menu has settled. |
| `--check-recording-hook` | Checks the game declines bytes that are no recording and refuses a cut one. |

### Tools

These options set up and measure a run without a player, mostly a headless
one, for the engine's developers.

| Option | What it does |
|---|---|
| `--benchmark FRAMES` | Draws a skirmish and a campaign mission, each still and scrolling, for `FRAMES` frames each, at the zoom `--zoom` gives, and reports the zoom, the frame times and the memory in use. |
| `--bench FILE` | Plays a staged skirmish in the game's window, the camera where the view file `FILE` says, and reports its frame rate, its frame times and how long each part of the frame took. [Below](#--bench). |
| `--bench-shot FILE` | With `--bench`, writes the frame presented once the measured span has ended, as the player saw it, to `FILE` as a PNG, and prints a `SHOT_FILE` line. It is taken after the measures, so it costs them nothing. |
| `--bench-offscreen` | With `--bench`, draws without showing a window: each frame is drawn to a picture on the card that is never shown, and waits for the card to finish it. Its numbers compare only with each other, never with a window's. |
| `--benchmark-suite quick\|battle\|full\|SCENE[,SCENE...]` | Plays the Benchmark Suite, or the scenes named, each run in a fresh child process of the game, and writes one result file. It needs `--benchmark-out`. [Below](#--benchmark-suite). |
| `--benchmark-out FILE` | Where `--benchmark-suite` writes its result (schema 1, JSON). |
| `--benchmark-runs N` | Plays each scene of `--benchmark-suite` N times, 1 to 100; Quick and Battle play each once, any other suite three times. |
| `--benchmark-shots DIR` | Leaves in `DIR` the frame each drawn run of `--benchmark-suite` presented once its span ended, `+stats` panel and all, as `SCENE-RUN.png`. |
| `--benchmark-resolution WxH` | Plays `--benchmark-suite`'s drawn scenes in a window of this size, 640x480 to 7680x4320, in place of 1920x1080: one that every machine of a comparison holds, such as 1280x720 for a laptop's screen. |
| `--benchmark-offscreen` | Plays `--benchmark-suite`'s drawn scenes with `--bench-offscreen`, so that no window opens. The result says so. |
| `--benchmark-check` | Plays `--benchmark-suite`'s scenes as the engine's checks do: a tenth of their units, 30 ticks of warm-up and a short span, with no rests and no wait for a quiet machine. Its numbers measure nothing. |
| `--match-ticks N` | With `--headless-check`, plays a skirmish, a campaign mission or a recording for `N` ticks. For Kingdoms, use `--terrain NAME` with one frame for a skirmish or `--input-events FILE` to enter and play a two-player LAN game through the battle room. Zero requests the start alone. The snapshot is optional. A blocked start reports pending work, exits with status 2 and writes no tick trace. |
| `--campaign NAME` | The campaign of the mission a headless run plays. It needs `--mission`. |
| `--mission N` | The mission of `--campaign` a headless run plays. |
| `--past-outcome` | Plays the mission on past its victory or defeat. |
| `--restart-at TICK` | Restarts the mission at that tick and checks it starts again alike. |
| `--combat UNITS` | Gives each side of the headless skirmish an army of that many units. |
| `--busy-combat` | Adds every kind of drawing to the `--combat` armies. |
| `--stage FILE` | Places units and gives orders, as the file lists them, in the headless skirmish. |
| `--camera X,Z` | Places the camera's top left at that map pixel. |
| `--zoom FACTOR` | The battlefield's zoom in a headless run or a benchmark, held within the view's limits. |
| `--frame-rate FPS` | Draws every frame of a headless skirmish at that rate, between its ticks. |
| `--frame-log FILE` | Writes one line a frame of that run. It needs `--frame-rate`, as do the next four. |
| `--scroll-camera` | Sweeps the camera right and back over the army. |
| `--march` | Orders the army to march south. |
| `--follow` | Has the camera follow a unit. |
| `--frame-clock MS` | Starts that run's clock this many milliseconds in. |
| `--save-after TICK` | Saves the headless run once it reaches that tick. |
| `--save-file PATH.sav` | Where `--save-after` saves. |
| `--load PATH.sav` | Starts the headless run from a saved game. |
| `--give-orders` | Gives the units orders in a headless run. With `--mcp` it also gives those orders when a skirmish starts. In a Kingdoms network match, each machine's monarch also attacks the monarch of the next player in the room at tick 60. |
| `--seed N` | Starts the random numbers from `N`, so two runs play alike. Kingdoms requires `--match-ticks` and takes the seed for both match generators. |
| `--brain-match A,B` | Plays a two-seat headless skirmish. Each seat is an installed brain id, a brain folder, or `builtin`. It needs `--headless-check`, `--match-ticks` and `--brain-map`. [Below](#--brain-match). |
| `--brain-levels L1,L2` | The level of each `--brain-match` seat. A built-in level is `easy`, `medium` or `hard`, the difficulties 0, 1 and 2 whatever names the mod gives them, and `hard` when the word is left out. A brain's level is a level id from its manifest, and its first level when the word is left out. It plays the difficulty its manifest names, read by the mod's names: under a mod whose menus call difficulty 0 Hard, a level that declares `hard` plays difficulty 0 and earns its income ([3.2 Levels](brains/oabrain-standard.md#32-levels)). |
| `--brain-sides S1,S2` | The side each `--brain-match` seat plays, as the side's number in the game's side list: 0 for its first side (Arm), 1 for its second (Core), and so on through a mod's sides. Left out, seat 1 plays side 0 and seat 2 side 1. Both seats may name one side. A side the game does not have is refused. It needs `--brain-match`. [Below](#--brain-match). |
| `--brain-map NAME` | The map a `--brain-match` plays. |
| `--brain-match-millis MS` | Real time one `--brain-match` seat's turn may run before the time past it is owed, in milliseconds, from 1 through 10000. Left out, the turn keeps the 250 milliseconds every other seat uses. It needs `--brain-match`. It does not change any other seat. [Below](#--brain-match). |
| `--world-shots DIR` | Writes pictures of the whole map into the folder `DIR` as a `--brain-match` plays: one at the match's last tick, and one at each multiple of `--world-shot-ticks`. Each is a PNG named by its tick, such as `world-000018000.png`, and `world-shots.jsonl` there lists them. The match plays and ends exactly as it does without the option. It needs `--brain-match`. [Below](#--world-shots). |
| `--world-shot-ticks N` | The ticks between two `--world-shots` pictures, from 1 through 4294967295. Left out, only the last tick is pictured. It needs `--world-shots`. |
| `--world-shot-scale 1\|2\|4\|8` | The map pixels one pixel of a `--world-shots` picture covers on each side; 2, the map at half size, when left out. A map too large for the scale is pictured at the next that fits. It needs `--world-shots`. |
| `--brain-lab SETUP` | Starts the Brain Lab match the setup file names: 2 to 10 computer seats, watched. In a window it starts once the main menu shows. With `--headless-check` it plays `--match-ticks` ticks and prints a report. [Below](#--brain-lab). |
| `--brain-shadow BRAIN` | Runs BRAIN beside the built-in player on every computer seat of a skirmish, a campaign mission or a loaded game on this machine. BRAIN is an installed brain's id, or a brain folder. The built-in player still plays the seat. [Below](#--brain-shadow). |
| `--brain-shadow-sections LIST` | Sections to compare, separated by commas: `start`, `schedule`, `sort`, `task1` to `task9`; [Kingdoms has others](#--brain-shadow). Left out, every section is compared. It needs `--brain-shadow`. |
| `--brain-shadow-log DIR` | Writes the shadow's call logs into DIR. It needs `--brain-shadow`. |
| `--brain-trace FILE` | Writes a brain log of every computer seat's calls, orders and draws. It needs `--headless-check` and `--match-ticks`. [Below](#--brain-trace-and---brain-record). |
| `--brain-record FILE` | Writes the features and decisions a brain records, and after a brain match or a Brain Lab match each seat's result. It needs `--headless-check` and `--match-ticks`; a recording played back with `--play-demo` stops at 600 ticks, or `--match-ticks`. [Below](#--brain-trace-and---brain-record). |
| `--brain-turn-times` | With `--brain-record`, writes one line for each computer seat's turn: the game thread's processor time and the instructions charged. [Below](#--brain-trace-and---brain-record). |
| `--order-log FILE` | Writes one JSON line for every order a seat gives a unit. It needs `--headless-check` and `--match-ticks`, and cannot be used with `--load`. [Below](#--order-log). |
| `--minimap-movie FILE` | Writes a movie of the match's minimap, an animated PNG: a dot for every unit in its player's colour, a flash where a unit dies, the match's clock. It needs `--headless-check`, and works in any headless match and in a replay played with `--play-demo`. [Below](#--minimap-movie-and---minimap-track). |
| `--minimap-track FILE` | Writes the movie's frames and the deaths it shows as JSON lines, for tools that draw their own. It needs `--headless-check`. [Below](#--minimap-movie-and---minimap-track). |
| `--minimap-movie-speed TIMES` | How many times real time the movie plays at, from 0.1 through 1000, with up to two decimals; 5 when left out. It needs `--minimap-movie` or `--minimap-track`. |
| `--minimap-movie-fps N` | Frames in one second of the movie, 1 through 60; 10 when left out. It needs `--minimap-movie` or `--minimap-track`. |
| `--minimap-movie-scale N` | Movie pixels across one pixel of the map's minimap picture, 1 through 8; 2 when left out. It needs `--minimap-movie` or `--minimap-track`. |
| `--trace-digest FILE` | Writes a digest of the match at each tick. Kingdoms requires `--match-ticks`. Until the simulation advances, it cannot write a trace. |
| `--trace-units FILE` | Adds a line for each unit to it. It needs `--trace-digest`. |
| `--trace-lookups FILE` | Writes every game file and listing the run looks up, and, for a path a mutator serves or hides, which mutator. |
| `--trace-input` | Prints each press of the pointer's buttons, and where it lands, each move of the pointer over a match, the game's window, its display and the pointer as a match begins and at each change of the window or a display, and each action event, on standard error. [Below](#--trace-input). |
| `--debug-order-lines` | Draws each construction beam as a plain line, to debug it. |
| `--draw-threads N` | The threads that draw, and that load a battle, from 1 through 32. |

#### `--bench`

For Kingdoms, [run the three battle views](../tools/bench/README.md#kingdoms)
with one command. This uses a headless Full 3D skirmish with a fixed number
of frames, including the turned picture's readback. A view file with `map`
and `units_per_side` is instead played in the game's window, as the run
below is in Total Annihilation: two armies of that size on that map, placed
by the game and sent at each other.

```sh
open-annihilation --skip-intro --mute --hardware-acceleration=full --resolution 1512x917 --bench tools/bench/turning.bench
```

The frame bench measures the game drawing a battle the same way on every
build. It brings the game's window to the front and makes the game the
active program, as a player opening it does, so that a game started
from a shell or a test runner is not measured behind another program's
windows. It plays in the game's window, on the application's own loop, its
frames paced and presented as a player's are, in place of a player: the main
menu, SINGLE, SKIRMISH and START, so the skirmish is the one the
preferences set up (its map, sides and rules), with the view file's
players. The file's stage is played into the match as `--stage` plays one
([the stage's lines](../src/totala/app/README.md)), the +stats overlay is shown,
the view is held at the file's zoom and centre and turned to its yaw and
pitch, and the pointer rests over the battlefield's middle. The bench
takes no input from the keyboard, the pointer, a finger, a pad or a pen,
so that a key pressed by mistake changes nothing it measures; closing the
window still ends it. The match plays
on to the warm-up tick, and then the bench measures up to `measure_ticks`
match ticks, bounded by `measure_seconds`, or for `measure_seconds` alone.
Outside gameplay mode, the match plays on while the window is away, whatever
Settings › Controls › When the window loses focus says. A bench is seeded
as a showcase is, so every run plays the same
battle; `--seed` changes it. The
bench cannot be used with the checks, `--headless-check`, `--benchmark`,
`--showcase` or `--capture-video`.
[tools/bench](../tools/bench/README.md) holds the engine's battle, its views
and preferences, a script for one run in a fresh folder and one that runs
builds back to back.

The view file holds one `KEY VALUE` a line; a line that begins with `#` is
a comment. Every key may be left out:

| Key | What it sets | Left out |
|---|---|---|
| `label NAME` | The run's name in its lines. | the file's name without its extension |
| `stage FILE` | A stage played into the match once it starts; a path that is not absolute is taken from the view file's folder. | none |
| `players N` | The skirmish's players, from 2 to 10. | 2 |
| `enhanced_revision N` | Enhanced Mode revision for this benchmark session. Requires Enhanced Mode On. N is a revision this build plays. | the launch's revision |
| `enhanced_features LIST` | Feature names, or `+name` and `-name` against the revision. Requires Enhanced Mode On. | the revision's features |
| `menu_seconds S` | Seconds on the main menu first. | 1 |
| `warmup_ticks N` | The match tick the measured span starts at. | 600 |
| `warmup_frames N` | Additional rendered warm-up frames after staging and the tick warm-up. | 0 |
| `measure_seconds S` | The longest the span lasts. | 25 |
| `measure_ticks N` | The span's match ticks, within `measure_seconds`; 0 measures for `measure_seconds`. | 0 |
| `measure_frames N` | Require this many measured frames within the time and tick limits; stop with an error if a limit ends the run first. | 0, unchecked |
| `expected_live_units N` | Require this live population after the tick warm-up and throughout the frame warm-up and measurement. | 0, unchecked |
| `expected_initial_units N` | Require this live population immediately after staging; later births and deaths are allowed. | 0, unchecked |
| `expected_initial_per_side N` | Require this initial population in each of player slots 0 and 1. | 0, unchecked |
| `expected_output_width W`, `expected_output_height H` | In gameplay mode, require the renderer output and window's physical pixels to have this size; give both keys together. | 0, unchecked |
| `display_number N` | Centre the window on SDL's Nth real display, numbered from 1; with output dimensions, also request that window size. | 0, keep its place |
| `require_gameplay 1` | Require active, unpaused, normally clocked Full presentation with a fixed camera. | 0, off |
| `require_paused 1` | Require a paused, unchanged world and fixed camera. Needs `warmup_ticks`, `measure_ticks` and `turn_rate` set to 0. | 0, off |
| `shot_at S`, `shot_ticks N` | When in the span the SHOT line is printed, in seconds, or in ticks when `shot_ticks` is above 0. | 12 seconds |
| `centre_x X`, `centre_z Z` | The map pixel the view is centred on. | 2048, 2048 |
| `yaw D`, `pitch D` | The camera's turn and tilt from the classic view, in degrees; both 0 keep the classic view. | 0, 0 |
| `zoom Z` | The battlefield's zoom, within the view's limits; 0 is the farthest out. | 1 |
| `turn_rate D` | Degrees of yaw a second through the span. | 0 |
| `turn_ticks N` | The match ticks in which the camera turns once round through the span, so that every build sees the same view at the same moment of the battle; not with `turn_rate`. | 0, no turn |
| `map NAME` | Kingdoms: the map the battle is played on, in the game's window. | none |
| `units_per_side N` | Kingdoms: the units each army fights with. Needs `map`. | 0 |
| `tour TICK cut\|move X Z ZOOM YAW PITCH` | One key of a camera tour through the span, given once for each key: the showcase tour's key lines ([camera tours](capture.md#camera-tours)), timed by the span's match ticks instead of seconds. The first key is at tick 0, the keys' ticks are whole and strictly increase, and the last is at most `measure_ticks`, which a tour needs. The warm-up holds the first key's view. A tour sets the camera alone: `centre_x`, `centre_z`, `zoom`, `yaw`, `pitch`, `turn_rate`, `require_paused` and `require_gameplay` cannot be given with it. | none |
| `hold_after S` | Seconds the match plays on after the span, before the game closes. | 0 |
| `stage_timers 0` | Measures the frames with the stage timers off. | 1, on |
| `frame_log 1` | Prints `FRAME` and `SIM_FRAME` lines for each frame of the span once it ends. | 0, off |

A key the bench does not know, a value that does not read and a key given
twice stop the bench with the file and line, and so do a skirmish that
does not start, a match that ends in the warm-up and a closed window: the
bench prints `bench: FAILED` and what went wrong, and the game ends with
status 1.

To compare feature sets, put `enhanced_revision 1` in the view file, and
optionally `enhanced_features` with a comma list of names or with `+` and
`-` items, while Enhanced Mode is On. The selection applies to this
benchmark session and is released when it finishes or fails; preferences
keep their normal setting. Leaving both keys out keeps the launch's choice,
including Enhanced Mode Off when that is selected. The benchmark checks the
started match's revision and features before measuring it and reports them
in `INITIAL`. Renderer and graphics choices remain independent; selecting
rules leaves the gameplay mode's real-window, clock, focus and presentation
requirements in force.

For a fixed rendering workload, pause in the stage, set `warmup_ticks 0`,
and use `warmup_frames` to prepare the actual rendering caches. Set
`expected_live_units`, `measure_frames` and `require_paused 1` to reject
partial staging, resumed simulation or a changed camera. The bench checks
the roster before and after the run, checks live counters and the held tick
each frame, and compares the saved-state digest outside the measured span.
A successful paused span prints a `STATIC` line with its world digest and
verified frame count. Its `RENDER` line identifies the actual presentation
path and drawn population. Software frames include the final world image's
byte count and SHA-256 outside the timed span; accelerated frames require
a separate image readback check. These are rendering measurements, not a running battle's
simulation or frame-rate guarantee.
Paused benchmark scenes also hold presentation animation time and hide the
live frame-statistics panel, whose changing numbers would contaminate the
software image comparison. The benchmark's timing clock remains real time.

For running combat, use `require_gameplay 1`, a nonzero `measure_ticks` and
an explicit `--seed`. Use the initial population keys so deaths can change
the live counts; `expected_live_units`, `require_paused` and a nonzero
`turn_rate` are refused. This mode requires a real foreground window and
the requested Full path throughout, with no fixed clock, scripted frame
clock or capture. Turned frames must remain on the graphics card without
readback. A lost focus, fallback renderer, changed camera or mismatch with
the requested output size ends the run with an error.

A tour's camera is placed each frame at the span's tick the match has
reached and the part of a tick the wall clock has gone since that tick
began, so a machine that runs the battle slowly shows the same moment of
the battle at each key, only later, and the frames between ticks still
move the camera.

The `GAMEPLAY` rate counts successful presentations separately from loop
iterations. It also reports achieved simulation ticks per wall second and
the minimum and final actual game-speed settings alongside the requested
setting. If the time or frame limit ends before the tick target,
`complete 0` identifies a partial run. `ACTIVITY_BASELINE` records the
post-warm-up counters; `COMBAT_DELTA` reports only measured activity.
Per-second `ACTIVITY` counters remain cumulative since staging completed.
Its `moving_xz` counts still-live original units whose X/Z position changed
since the previous sample; `sample_ticks` and `sample_seconds` give that
sample's actual interval.

The bench prints its lines on standard output, which the game writes into
its log (or into the folder `--log-dir` names), each beginning `bench:`:

| Line | What it says |
|---|---|
| `WARMUP label=NAME to tick N` | The warm-up has begun. |
| `DEVICE output WxH pixels WxH refresh R density S vsync V max_fps N vram_mb M turned_vram_mb T unified U driver=D turned_driver=T adapter=A turned_adapter=B` | Before the span: the renderer's output and the window's pixels, the display's refresh rate, the window's pixel density, the vertical sync and frame cap in effect, the video memory in megabytes the system lets the game use on the renderer's adapter and on the turned view's (0 where its interface does not say), 1 where that is memory shared with the computer, SDL's render driver and the turned view's graphics device driver, and their adapters' names (`-` where none was read). |
| `MEASURING label=NAME tick=N seconds=S` | The span begins at match tick N. |
| `SEC N frames F frame MS sim MS draw MS units A+B vertices V tick T` | Each second of the span: its frames, their mean frame, simulation and drawing times, the live units of the local player and of the others, the turned view's vertices in the last frame and the match tick. |
| `INITIAL ... enhanced_mode B revision R features F requested_revision R2 requested_features F2` | Every run's actual Enhanced Mode state, revision and feature names, plus the view file's request. A feature list is names separated by commas, or `-` when none was asked or none is on. A requested revision of 0 and requested features of `-` mean the view file named neither. Gameplay also reports `units`, `owner0`, `owner1`, `seed`, `controller0`, `controller1` and `setup_clock_reanchored 1`: its staged population, seed and controller statuses, with synchronous setup excluded from the game clock. |
| `REAL_WINDOW output WxH pixels WxH display D refresh R density S vsync V max_fps N warmup_complete B` | Gameplay's actual renderer output, physical window pixels, display, refresh rate, density, pacing choices and warm-up status. |
| `ACTIVITY_BASELINE tick T shots A+B damage A+B deaths A+B births A+B` | Gameplay counters after warm-up, before measurement. Counts refer to player slots 0 and 1; damage is positive weapon damage received. |
| `ACTIVITY tick T moved A+B ... moving_xz A+B sample_ticks N sample_seconds S` | Original units observed changing position since staging, cumulative combat counters, current projectiles, and still-live original units displaced in X/Z over the stated sample interval. |
| `COMBAT_DELTA tick T shots A+B damage A+B deaths A+B births A+B` | Gameplay activity during the measured span, excluding warm-up; damage is received, not inflicted. |
| `GAMEPLAY presented N loops N fps R ticks N target_ticks N achieved_tps R complete B ...` | Successful presentation rate and achieved tick rate, completion, minimum/final/requested game-speed settings, frame-sampled peak projectiles, final live counts, and presentation intervals exceeding 16.67, 33.33, 50 and 100 ms. These four stall counts overlap. |
| `SHOT label=NAME` | Outside gameplay mode, the moment for a screenshot of the window, which `tools/bench/run.sh` takes. |
| `RESULT label=NAME seconds S frames F fps R low1_fps L ticks T (R/s) game speed A of B` | The span: its length, its frames, its frame rate, the frame rate of its slowest 1% of frames, its match ticks and their rate, and the game speed it ended at. |
| `AWAY label=NAME frames N of F: ...` | Printed only when the window was away (without the focus, minimised or in the background) for N of the span's frames: another window may have covered it, or the system slowed it, so the run may not measure what a player sees. |
| `PATH label=NAME frames F turned T fallback X` | The span's frames, those the turned view drew, and those the requested path did not draw: not presented on the graphics card, not the Full tier, a turned view that failed or was not there, or a view drawn turned or classic other than as the camera asked. |
| `SEGMENT N ticks A to B frames F fps R low1_fps L p50 P p99 Q` | With a tour, each of its segments, from one key to the next: the frames whose moment of the battle fell between the keys' ticks (the last segment keeps the frames past its end), their frame rate, the frame rate of their slowest 1%, and their median and 99th percentile frame times in milliseconds. |
| `MEASURE NAME min M avg A p50 P p95 P p99 P low1 L max X` | The spread of a time over the span's frames, in milliseconds: the least, the mean, the median, the 95th and 99th percentiles, the mean of the slowest 1% of frames (at least one) and the most. `frame` is from the end of one frame to the end of the next, `work` the loop's pass without its wait, `sim(per frame)` the match ticks the frame ran, `draw` composing the frame and `present` uploading and presenting it. `MEASURE tick(per tick) avg MS` is the mean time of a match tick. |
| `MEASURE presented interval ...` | Gameplay's intervals between successful presentation timestamps. Classic Full also reports `classic Full stage+upload` and `classic Full first execute`; these are wall spans, not isolated GPU execution time. |
| `PRESENTED label=NAME HOW` | How the frames were shown: in a window, or offscreen. |
| `COMBAT tick T shots A+B damage A+B deaths A+B births A+B` | What each side did in the span, the local player's first: shots fired, damage its units took, units lost and, in Total Annihilation, units made. |
| `COPIED upload_mb U readback_mb R a frame` | How many millions of bytes the renderers copied to the graphics card and read back from it in each frame of the span, on average. The pictures, models and tables are counted; the lists of shapes the graphics library sends for its own draws are not. A readback also makes the processor wait for the card. |
| `STAGE NAME MS` | Each stage timer's mean milliseconds a frame, in a fixed order, the parts of a stage indented under it: the match frame (`frame(render_match_surface)`), the turned view (`live_total`) and its scene (`scene_build`: the terrain's survey and plan, the terrain, the effect cards on the ground, the units' shadows, the foundations, the models, the projectiles, the effect cards, the particles, and the water and the rest; the passes after the terrain run at once on the drawing threads, so each of their lines is the time the pass took on the threads it ran on, and together they come to more than `scene_build`), the graphics card's frame (`gpu_total`: the vertices' check, the upload, the submission and the waits, the download), the picture's copy, the pick's triangles, the effects with the depth they test against (the processor's part: where the graphics card adds the lights, which its frame then includes, the lights' projection alone, and no depth), the overlays, the parts of the match frame one after another (`ds_setup`, `ds_hud`, `ds_plan`, `ds_post`, `ds_live`, `ds_after`), the pointer's pick, and the overlay of a turned frame the graphics card keeps, sent for the card to add (`overlay_on_card`; the card's frame is then submitted and not waited for, so `submit+wait` holds no wait and nothing is downloaded or copied). Left out with `stage_timers 0`. The names stay the same from one release to the next, so that runs of different builds compare. |
| `COUNTS units N (player0 A, others B) drawn N vertices N terrain N ...` | The live units at the end and the last frame's scene: the units drawn, the turned view's vertices, the ground's, its models, cards, particles and shadows, the terrain cells it surveyed, the projectiles, the match tick, the card's supersampling and its samples a pixel before it (4 multisampled, else 1), the battlefield's size, the atlas rows sent a frame, the frames that sent the whole atlas, and the models the graphics card drew from the models it keeps (`card_models`; the frame's other models are among its vertices). |
| `GROUND revisions N in F frames` | The frames whose kept ground changed. |
| `ATLAS terrain_packs N a frame, atlas_resets N in F frames` | The terrain tiles packed into the atlas a frame and the frames whose atlas was emptied to fit, then `ATLAS packed by STAGE N materials T texels a frame` for each stage that packed materials afresh. |
| `SLOW frames N of F, the slowest 1%: frame avg MS ground_revisions G terrain_packs T a frame atlas_resets R atlas_rows A a frame full_atlas_uploads U` | What the slowest 1% of the span's frames were made of, those the 1% low frame rate is taken from: their mean frame time, the frames among them whose kept ground changed, the terrain tiles they packed a frame, the frames among them whose atlas was emptied, the atlas rows they sent a frame and the frames among them that sent the whole atlas; then `SLOW STAGE NAME MS`, each stage timer's mean milliseconds over those frames in the order of the `STAGE` lines, and `SLOW ATLAS packed by STAGE N materials T texels a frame`. Left out with `stage_timers 0`. |
| `FRAME N frame MS work MS draw MS ground G terrain_packs T atlas_resets R atlas_rows A materials M stages MS...` | With `frame_log 1`, each frame of the span from 0: its frame, work and drawing times, whether its kept ground changed, the terrain tiles it packed, whether its atlas was emptied, the atlas rows it sent, the materials it packed, and each stage timer's milliseconds in the order of the `STAGE` lines. |
| `SIM_FRAME N sim_ms MS tick_before B tick_after A ticks T steps S max_step_ms MS max_step_tick K` | With `frame_log 1`, the same frame's simulation wall sum, native ticks before and after it, their unsigned wrapped difference, completed clock-advancing step calls, and the first slowest step's wall time and ending tick. A normally clocked frame can run zero to five ticks. A hook may advance several ticks in one step call, so `steps` and `ticks` are distinct. With no measured step, the maximum and its tick are zero. These are wall measurements, including waits or preemption, not CPU times; a frame's sum is not an individual tick's cost. |
| `DONE label=NAME` | The bench has finished; the game closes. |
| `FAILED WHAT` | The bench stopped before it finished, and why; the game ends with status 1. |

The stage timers measure only in a bench: in any other run each costs one
test of a flag.

#### `--benchmark-suite`

```sh
open-annihilation --game-dir "/path/to/Total Annihilation" --benchmark-suite quick --benchmark-out quick.json
```

The Benchmark Suite plays a fixed ladder of staged battles the same way on
every machine and every build, and writes one result file any two machines
or builds can be compared by. Every scene but the classic, battle and idle ones
plays one battle scaled to its count (`battle_stage` in
[src/app/benchmark-suite](../src/app/benchmark-suite/README.md)): on Core Prime
Industrial Area, a CORE army against a computer ARM, light kbots with rocket
kbots behind them, placed by `formation` lines and sent on patrol through
each other. Every scene plays seed 7 and 600 ticks before it measures.

| Scene | Units | Rules | Camera | Measures |
|---|---|---|---|---|
| `ticks-UNITS-RULES` | 2,000, 5,000, 10,000, 20,000 | `off` and `r1` to 10,000, `r1` at 20,000 | none: `--battle-benchmark` headless, 900 ticks | tick times at the median, 95th and 99th percentiles, ticks over budget, each phase's mean |
| `classic-low-across`, `classic-turning` | 550 | `off` | [tools/bench](../tools/bench/README.md)'s views, built in | the frame bench's numbers, for continuity with earlier releases |
| `overview-UNITS-RULES` | as the ticks scenes | as the ticks scenes | still, the whole battle, as far out as the view goes | frame rate, 1% low, frame, work and draw times, stage timers, counts, for 750 ticks |
| `flyover-UNITS-RULES` | as the ticks scenes | as the ticks scenes | a 60-second tour keyed to the battle's ticks: along the front, round its centre, in to CORE's army and out | as above, and each of the tour's seven segments |
| `close-2000-r1` | 2,000 | `r1` | zoom 2 over the middle of the clash | as the overview |
| `battle-top-software`, `battle-top-hardware-2d`, `battle-top-full-3d` | 1,000 against 1,000 | `r1`; none in Kingdoms | still, straight down, zoom 0.5 over the middle of the map | as the overview, by the renderer named, with the shots, damage and deaths of both armies |
| `battle-turning-full-3d` | 1,000 against 1,000 | as above | zoom 0.5, tilted, one turn round the middle in the 750 ticks | as above; Full 3D is the one renderer with a turned view |
| `idle` | the two commanders | `off` | tools/bench's idle view | the frame's fixed cost |

`quick` plays the overview and the fly-over at 2,000 and 5,000 units,
Revision 1, once each; `battle` plays the four battle scenes once each, in
about five minutes; `full` plays every scene three times; scene names
separated by commas play those, three times each. `--benchmark-runs`
changes the runs.

The battle scenes measure what a renderer and a camera cost, with the same
armies, seed and moments for each:

```sh
open-annihilation --game totala --game-dir "/path/to/Total Annihilation" --benchmark-suite battle --benchmark-out ta.json
open-annihilation --game kingdoms --game-dir "/path/to/Kingdoms" --benchmark-suite battle --benchmark-out kingdoms.json
```

They are the only scenes Kingdoms has: `quick`, `battle` and `full` all play
them there, on Tarosian Plain, an army of Taros against a computer player's
of Aramon. A turning camera follows the battle's ticks, not the clock, so a
slow machine draws fewer frames of the same turn. Total Annihilation's
armies, the scaled battle's kinds, stand face to face on Painted Desert, so
that they fight along their whole front from the start.

Each run is the game started again with `--bench` (or `--battle-benchmark`
for a ticks scene) in a folder of its own under the system's temporary
folder: its own preferences, data and log folders, so that the player's
settings are neither read nor changed. The preferences are pinned: Full
3D with 4x anti-aliasing, the 3D camera, vertical sync off, units drawn
rendered at every zoom, Lighter far units off, the scene's Enhanced Mode
choice and a unit limit of half its units, and the run is played in a
1920x1080 window (or the size `--benchmark-resolution` names) with no frame
cap (`--max-fps 0`). Off's scaled battles
play with a profile that raises the unit limit to 6,553 a side, which is
all it changes, so that every count plays the same way. A scene plays the player's frame: an interactive
frame's choices, never the director's render policy. A ticks scene plays
the simulation on the one thread this build has.

Before each run the suite waits up to five minutes for a quiet machine:
a 1-minute load under 2 for every 8 logical processors (on Windows,
processors under a quarter busy over a second) and no process using more
than 20% of a core. It records what it saw, with the power source, the
battery and, where the system says, its thermal state and low-power mode,
and plays the run anyway once the wait is up, marked busy. `battle` waits
at most 30 seconds. Between runs it
rests 10 seconds. A run whose window was away for any frame, whose frames
the Full tier's card path did not all draw, or whose game stopped, is not
measured, and the result says why; its folder is kept and named. The
drawn scenes need the system's own video driver: under a dummy one every
drawn run falls back.

The result file is JSON, `"schema": 1`: the engine's version and commit;
the machine's platform, system, architecture, model, processor and its
cores, and memory; the graphics card, driver, display and the video memory
the game may use (`vram_mb`, and the turned view's card's
`turned_vram_mb`; `unified` where it is the computer's own memory) the
first drawn run reported; the settings every run held to; and for each
scene its pinned preferences, each run's pre-flight, numbers and segments,
and each number's median and spread over the runs that measured it. A
drawn scene's numbers include `fps`, its mean frame rate, and `fps_min` and
`fps_max`, the frames drawn in its slowest and its fastest whole second. A
battle scene's include `battle_shots`, `battle_damage` and `battle_deaths`,
both armies together: runs that fought the same battle hold nearly the same
numbers. `upload_mb` and `readback_mb` are what each frame copied to the
graphics card and back. The result names its `game`, each battle scene's `renderer`, and
whether it was `offscreen`; a file without them is of Total Annihilation in
a window.
The suite writes the file after every scene, so a stopped suite leaves the
scenes it finished. `tools/bench/suite_result.py` checks a result, prints
its tables, a battle's renderers side by side, compares two builds, and with `--matrix` sets the results of several
machines side by side, a row each with its processor, cores, memory,
graphics card and video memory and each drawn scene's FPS min, average and
max:

```sh
tools/bench/suite_result.py before.json after.json
tools/bench/suite_result.py --matrix --labels "Mac Studio,MacBook Pro" studio.json laptop.json
```

#### `--trace-input`

```sh
open-annihilation --trace-input
```

On Windows, add `--trace-input` at the end of the game shortcut's Target,
or run `open-annihilation.exe --trace-input` from a command prompt in the
game's folder. The lines go to standard error, which the game writes into
its log (or into the folder `--log-dir` names).

Each action event writes one line:

```text
input action pressed order.attack chord=A context=play
```

The word after `input action` is `pressed`, `released`, `repeated`, `double`, `held`, `active` or `inactive`. Then the action's id, the chord that matched, and the context that took the event, such as `play`. The ids and the default chords are in [Keys](keys.md#the-default-keys).

Each move of the pointer over a match writes one line:

```text
input match pointer x=960 y=0 hud=none
```

`x` and `y` are the pointer's place on the match's screen, in its pixels
from the top-left corner, and `hud` the HUD button under it. The view
scrolls toward an edge while the pointer is on that edge's outermost column
or row: `x=0` at the left, `y=0` at the top, the screen's width or height
less one at the right or the bottom.

The game's window writes one line as a match begins and after each event
of the window or a display, once the game has answered it:

```text
input window leave window=0,0,1920x1080 pixels=1920x1080 display=1 bounds=0,0,1920x1080 usable=0,0,1920x1040 scale=1.25 edges=covers flags=full-screen,input-focus,grabbed keep=yes mouse-rect=none pointer=960,0 pointer-on=window
```

| Word | What it says |
|---|---|
| `input window` and a word | What the line is for: `match` as a match begins, or the event: `shown`, `hidden`, `moved`, `resized`, `pixel-size-changed`, `minimised`, `maximised`, `restored`, `enter` and `leave` (the pointer entering and leaving the window), `focus-gained` and `focus-lost` (the input focus), `full-screen-entered`, `full-screen-left`, `display-changed` (moved to another display), `scale-changed`, `safe-area-changed`, and a display's `display-added`, `display-removed`, `display-moved`, `display-turned`, `display-desktop-mode-changed`, `display-mode-changed`, `display-scale-changed` and `display-usable-area-changed`. |
| `window=x,y,WxH` | The window's contents: their top-left corner on the desktop and their size, in the window system's units. |
| `pixels=WxH` | The contents' size in pixels. |
| `display=N` | The display the window is on. |
| `bounds=x,y,WxH` | Where that display lies on the desktop, and its size. |
| `usable=x,y,WxH` | The part of the display without the taskbar, the menu bar or the dock. |
| `scale=S` | The display's scale: `1.25` at 125%. |
| `edges=covers`, or `edges=left:L,top:T,right:R,bottom:B` | How far each edge of the window lies inside the display. `covers` is a window lying exactly over it, as full screen does. A number below 0 lies past the display's edge, where the pointer cannot reach that edge of the window. |
| `flags=` | The window's state: `full-screen`; `exclusive`, full screen on a display mode of its own; `maximised`, `minimised`, `hidden`, `borderless`; `input-focus`, the keyboard's focus; `mouse-focus`, the pointer in the window; `grabbed`, the window holding the pointer in itself; `mouse-capture`, a button held. `none` is none of them. |
| `keep=yes` or `keep=no` | Whether full screen keeps the pointer on the window now: in full screen with the input focus. |
| `mouse-rect=x,y,WxH` or `mouse-rect=none` | The part of the window the pointer is held in; `none` is the whole window. |
| `pointer=x,y` | The pointer's place on the desktop. |
| `pointer-on=` | `window` over the window, `display` outside it on its display, `elsewhere` off that display. |

When the view stops scrolling at one edge in full screen, the window's
lines should show `edges=covers`, `full-screen`, `input-focus`,
`mouse-focus` and `grabbed` among the flags, and `keep=yes`, and the match
pointer lines should reach that edge's column or row. Then:

- A `leave` line as the pointer reaches the edge, with `pointer-on=window`
  and `edges=covers`: the pointer is still over the window's place, but
  another window lies over the game there, such as a taskbar or a tool bar
  on that edge, or an overlay. The pointer's moves go to that window, and
  the view scrolls again only once the pointer is back over the game.
- A `leave` line with `pointer-on=elsewhere`: the pointer has left the
  window's display across that edge, onto another display. Without
  `grabbed` or `keep=yes` the window was not holding the pointer.
- No `leave`, but `edges` gives that side a number below 0: the window lies
  past its display there, so the pointer cannot reach the window's
  outermost row or column on that side; with `top:-8` the match pointer
  lines stop at `y=8`. A line after `scale-changed` or
  `display-mode-changed` shows when the window moved there.

#### `--brain-match`

```sh
open-annihilation --headless-check --brain-match steady-commander,builtin --brain-levels medium,hard --brain-map "Ashap Plateau" --seed 4242 --match-ticks 1800
```

Both seats are computer players. `A` and `B` are separated by one comma and
are not trimmed. `builtin` is the built-in computer player. A seat that
holds `/` or `\`, or starts with `.`, is a brain's folder. Any other seat
is the id of a brain installed under the user folder's `Brains`. The
installed id `classic`, when its files are not this build's Classic, plays
the `classic.oabrain` shipped with the game. A seat chosen in a setup uses
the same rule. The game says so on standard error when it plays its own
Classic in place of the installed copy. A folder is played as its own
files. In Kingdoms the same holds for `classic-kingdoms`, which plays from
the package beside the game when no copy is installed.
`--brain-levels` is two levels in the same order, or left out. A brain
match needs `--headless-check`, `--match-ticks` and `--brain-map`.
`--brain-levels`, `--brain-sides`, `--brain-map`, `--brain-match-millis` and
[`--world-shots`](#--world-shots) need `--brain-match`. A brain match cannot be combined with `--stage`,
`--combat`, `--load`, `--save-after`, `--campaign`, `--frame-rate` or
`--benchmark`.

`--brain-sides` is two side numbers in the same order, such as
`--brain-sides 1,0`, or left out. A side is its number in the game's side
list, 0 for the first side, the number a [Brain Lab setup](#--brain-lab)
gives a seat's `side`. Left out, seat 1 plays side 0 and seat 2 side 1, and
`--brain-sides 0,1` plays that same match; in a game of one side, seat 2
then plays that side, and the game says so on standard error. Both seats
may name one side, and under a mod a seat may name any of the mod's sides.
A named side past the sides the game has loaded, the mod's included, is
refused before the match starts: the run prints `brain match: seat 2: side
5 is not one of this game's 2 sides`, in English as every report line is,
and exits with status 1. Under a mod whose
[`computer-player-sides`](mods/oamod-standard.md#61-identity) leaves a side out, a seat
that names it plays the side the skirmish gives a computer player in its
place; the game says so on standard error, and the report names the side
played.

A seat builds from its commander's build list: the side data's `[CANBUILD]`
entries for that unit, then the entries the download menus add for it.
That list is all the built-in player and Classic choose from, and when the
entry they choose names another side than the builder's, they build nothing
that turn. So on a side whose commander has no list, or only entries of
another side, such a seat starts with its commander and builds nothing; the
match plays on and nothing is reported as wrong. Another brain does what
its script does with the lists `game.build_list` gives it.

A brain seat's turn has 250 milliseconds of real time, as any computer
seat's does, unless `--brain-match-millis` names another limit, from 1
through 10000. A turn past it owes the time past it, is cut short at ten
times it, and a seat that owes a hundred times it has turns skipped until
it owes ninety; a seat stops only when its turns are cut short for 15
seconds in a row ([5.2 Budgets](brains/oabrain-standard.md#52-budgets)).
A whole number of seconds is said as seconds. The instruction allowance
bounds a turn the same way on every computer; the real-time limit does
not, so on a busy or slow computer a seat can have a turn cut short or
skipped where it plays it elsewhere, and the digest changes. A match whose
digests are compared across computers names a limit well above its turns,
such as `--brain-match-millis 10000`. A match whose turns all finish within
both limits prints the same lines either way. A seat outside a brain match
stays at 250 milliseconds.

The match stops at the first tick where one seat has units and the other
has none (that seat wins), or where neither seat has units (a draw). When
both still have units after `--match-ticks` ticks, there is no winner.
With `--seed`, the same command prints the same lines on every run;
without it the seed is the clock's. Each line starts
with `brain match: `, and every number is a whole decimal. A stored
amount with a fraction is cut toward zero. Seats are numbered 1 and 2.

```text
brain match: map Ashap Plateau seed 4242 ticks 1800
brain match: seat 1 steady-commander 1.0 level medium side 0
brain match: seat 2 built-in level hard side 1
brain match: end tick 1800 winner none reason time
brain match: seat 1 units 5 built 5 lost 0 kills 0 metal 568 energy 0 metal-produced 43 energy-produced 1212 instructions 742644 status playing
brain match: seat 2 units 2 built 2 lost 0 kills 0 metal 1000 energy 1000 metal-produced 96 energy-produced 1525 instructions - status built-in
brain match: digest a6390b3685346c12
```

| Word | What it says |
|---|---|
| `map`, `seed`, `ticks` | The map, the seed the match played, and the tick count the command asked for. |
| `seat N` and a brain | The brain's id, its version, the level id it played, and the side the seat played, as its number in the game's side list. A folder is named by its last piece, never by the path. |
| `built-in` | This seat is the built-in computer player, at `easy`, `medium` or `hard`. |
| `end tick` | The tick the match stopped on. |
| `winner` | `seat 1`, `seat 2`, or `none`. |
| `reason` | `last-standing` when one seat still has units, `draw` when neither does, or `time` when the tick count is spent with both still in play. |
| `units` | Live units of that seat. |
| `built`, `lost`, `kills` | Units the seat has built, lost and killed. |
| `metal`, `energy` | Metal and energy in store. |
| `metal-produced`, `energy-produced` | Metal and energy the seat has produced. |
| `instructions` | Instructions the brain's calls have used, or `-` for a built-in seat. |
| `status` | `playing`, `stopped-at` and the tick the brain stopped, or `built-in`. |
| `stopped:` | The next line of a seat whose brain stopped, naming the script and the line. The match plays on. |
| `digest` | The world digest, 16 lower-case hex digits. |

A seat whose brain could not be seated is not played. The run prints
`brain match: seat 2 ridge-raider was not seated:` and the reason, and
exits with status 1. A map that cannot be played prints
`brain match: map NAME could not be played` and exits with status 1. A
seat on a side the game does not have prints `brain match: seat N: side S
is not one of this game's C sides` and exits with status 1. An
option the command refuses also exits with status 1. Status 0 means the
match played to the end above, whoever won.

Kingdoms takes `--brain-match`, `--brain-levels`, `--brain-sides` and
`--brain-map`, and prints the same lines. `--brain-match` is two library
specs, separated by a comma. Each spec is an installed brain id, a brain
folder, or `builtin`. `builtin` is the original computer player, and it
plays on either seat.
`--brain-levels` is one level for each of those seats, in the same order, or
left out. A brain's level is a level id from its manifest. Left out, it uses
the first level. A level the manifest does not name unseats that brain. A
built-in level is `easy`, `medium` or `hard`, and `hard` when the word is
left out. The original Kingdoms computer player has one profile and no
difficulty pass, so the named level is stored and printed and the computer
plays that one profile. `--brain-sides` numbers the sides as Kingdoms' side
list does: 0 Aramon, 1 Veruna, 2 Taros, 3 Zhon, and 4 Creon where the game
data has it. Left out, seat 1 plays Aramon and seat 2 Veruna. A side the
list does not have, or one with no monarch, prints `brain match: seat N:
side S is not one of this game's C sides` and ends the run with status 1
before the map is read. `--brain-map` is the map, and `--terrain` wins when
both name one. A monarch's death is that seat's loss: the units rule is fed
one when the monarch is alive and zero when the monarch is dead. The metal
columns carry mana. Energy, energy produced, built, lost and kills stay 0.
Kingdoms does not take `--world-shots`: the option ends the run with a
message naming it and status 2.

#### `--world-shots`

```sh
open-annihilation --skip-intro --mute --headless-check --brain-match classic,builtin --brain-map "Ashap Plateau" --seed 4242 --match-ticks 216000 --world-shots shots --world-shot-ticks 18000
```

A brain match with `--world-shots DIR` writes pictures of the whole map
into the folder `DIR`, which it makes when it is missing: the terrain, the
features, and every player's units, buildings, shots and wreckage, with no
fog, nothing hidden by what either player sees, and no interface. With
`--world-shot-ticks N` a picture is written after each tick that is a
multiple of `N`, and one is always written at the tick the match stops on,
once when that tick is a multiple too. A picture is a PNG named `world-`
and its tick in nine digits: `world-000018000.png`.

`--world-shot-scale` is the map pixels one picture pixel covers on each
side: 1, 2, 4 or 8, and 2 when left out, which pictures the map at half
size. Each picture pixel is the mean of the map pixels it covers. No
picture is longer than 8192 pixels on a side: a map too large for the
scale asked is pictured at the next scale that fits, so a map 20448
pixels wide asked at 2 is pictured at 4, and the index says which. A
picture takes about 14 bytes of memory for each of its pixels while it is
written.

`world-shots.jsonl` in the same folder is the index, emptied as the match
starts and given one line after each picture is whole, so a line never
names a file still being written. Pictures an earlier run left in the
folder stay there; the index lists this run's alone.

```json
{"tick":18000,"file":"world-000018000.png","width":2048,"height":2048,"scale":2,"world":{"x":0,"z":0,"width":4096,"height":4096}}
```

| Key | What it holds |
|---|---|
| `tick` | The tick the picture shows. |
| `file` | The picture's name in the folder. |
| `width`, `height` | The picture's size, in pixels. |
| `scale` | The map pixels a picture pixel covers on each side: the scale asked, or the larger one a large map needed. |
| `world` | The rectangle of the map the picture covers, in map pixels: its left column `x`, its top row `z`, and its `width` and `height`. The whole map, from 0, 0. |

A map pixel is one world unit across and down, the units of a
[match export's](replays.md#a-live-matchs-export) `x` and `z`. A point at
world `x` and `z` on ground of height `h` is drawn at column
`(x - world.x) / scale` and row `(z - h / 2 - world.z) / scale` of the
picture: flat ground at height 0 lies at its own `x` and `z`, and higher
ground is drawn up the picture by half its height.

The pictures change nothing the match computes. They are drawn between
ticks, never inside one, by the processor alone, in the strips a photo
mode poster is drawn in, with no window and no graphics card; the sight
each player has, the camera and the random numbers are as they were
afterwards. The report, its digest and a `--match-export` file are the
same with the option and without it, and no brain's turn includes a
picture's time. Each picture adds its time to
the run, most of it the PNG's compression: roughly a second for each eight
million picture pixels, so about half a second for a map 4096 pixels a
side at scale 2. The run says what each took on standard error:

```text
open-annihilation: world shot: tick 18000, 2048 by 2048 pixels at scale 2, drawn in 59 ms, written in 458 ms
```

A folder that cannot be made, or an index that cannot be written, stops
the run before the first tick with status 1. A picture that cannot be
drawn or written later is reported on standard error, gets no index line,
and the match plays on. `--world-shots` needs `--brain-match`, and
`--world-shot-ticks` and `--world-shot-scale` need `--world-shots`.

#### `--brain-lab`

```sh
open-annihilation --skip-intro --mute --headless-check --match-ticks 18000 --brain-lab lab.yaml
```

A Brain Lab match is a skirmish where every seat is a computer player;
[Brain Lab](brains/brain-lab.md) says how it is
watched. The setup file is the YAML, or the JSON, that director scripts
are written in, such as:

```text
brain-lab: 1
map: Painted Desert
seats:
  - brain: ./steady-commander
    level: medium
    options:
      attack: soon
  - brain: classic
    level: medium
    side: 1
  - brain: builtin
    level: hard
    side: 1
seed: 4242
```

| Key | What it holds |
|---|---|
| `brain-lab` | `1`, the file's version. |
| `map` | The map, as the skirmish map list names it. |
| `seats` | 2 to 10 seats, player 1 first. |
| `brain` | `builtin`, an installed brain's id, or a brain's folder. A folder holds `/` or `\`, or starts with `.`; one that is not absolute is read from the setup file's folder. |
| `level` | A level id. Left out, the built-in player plays `hard` and a brain its first level. The built-in player's levels are `easy`, `medium` and `hard`. |
| `side` | 0 for the game's first side (Arm), 1 for its second (Core), and so on. Left out, 0. |
| `team` | `none`, or 1 to 5. Seats with one team number play together; a seat with no team plays for itself. At least two teams, or lone seats, must face each other. |
| `options` | A brain's options, each id with its value. The built-in player has none. |
| `seed` | The match's random seed, 0 to 4294967295. Left out, `--seed`, or the clock's. |
| `time-limit` | The tick the match stops at, 30 a second. Left out or 0, none. |
| `end` | `last-standing`, the default: the match ends when one team or lone seat has units left. `first-defeat`: it ends when the first team or lone seat has none. |

The file is at most 64 KiB, and a seat names at most 32 options. A key
the table does not name is refused with its line and column, as `line 4,
column 5: a seat has no key colour`, and so is a value of the wrong
shape, as `line 2, column 6: map is the map's name`. A setup that reads
but cannot play is refused by what is wrong, with no line: `a Brain Lab
match names its map`, `a Brain Lab match has 2 to 10 seats`, `seat 2: a
built-in level is easy, medium or hard`, `seat 3: the built-in player
has no options`, or `every seat is on one team, so nobody plays against
anybody`.

The match also ends when no seat has units (a draw), at its time limit,
or when the game's own victory rule ends it. Headless, it ends too after
`--match-ticks` ticks, and prints on standard output:

```text
brain lab: map Painted Desert seats 3 seed 4242 ticks 18000
brain lab: seat 1 steady-commander 1.0 level medium side 0 team none
brain lab: seat 2 classic 1.0 level medium side 1 team none
brain lab: seat 3 built-in level hard side 1 team none
brain lab: end tick 18000 winner none reason time
brain lab: seat 1 units 17 built 17 lost 0 kills 0 metal 0 energy 1100 metal-produced 444 energy-produced 15724 instructions 6590958 status playing
brain lab: seat 2 units 25 built 25 lost 0 kills 0 metal 214 energy 0 metal-produced 2585 energy-produced 35570 instructions 15332608 status playing
brain lab: seat 3 units 31 built 31 lost 0 kills 0 metal 0 energy 1550 metal-produced 4149 energy-produced 56883 instructions - status built-in
brain lab: digest 6d733bc770631e24
```

The lines are the [brain match's](#--brain-match), for every seat, with
the seat's team after its side. `winner` lists the winning seats, such as
`1,3`, or says `none`. `reason` is `last-standing`, `first-defeat`,
`draw`, `time` or `game-rules`. A brain that could not be seated prints
`brain lab: seat 1 ridge-raider was not seated:` and the reason, and
anything else that stops the start prints `brain lab: cannot start:` and
the reason; the run then exits with status 1. Headless, `--brain-lab`
needs `--match-ticks`. It cannot be combined with `--brain-match`,
`--stage`, `--combat`, `--load`, `--save-after`, `--campaign`,
`--frame-rate` or `--benchmark`.

In a window, `--brain-lab` starts the match once the main menu shows. A
file that cannot be read, or a match that cannot start, is told in a
message box over the main menu, "Brain Lab could not start:" and the
reason, and on standard error as `brain lab: cannot start:` and the
reason. Every match, headless or not, prints
`brain lab: started Painted Desert with 3 seats, seed 4242` on standard
error as it starts, a Restart and a replay included. A windowed match
prints its other lines on standard error too:
`brain lab: reload seat 1 at tick 3397: steady-commander 1.0, save
stored 47 bytes` for each [reload](brains/brain-lab.md#save-and-reload)
(the save is `stored`, `omitted`, `absent` or `failed`), with `, not
seated:` and the reason when the new code did not take the seat;
`brain lab: replay to tick 600` for each
[replay](brains/brain-lab.md#replay-to-here); `brain lab: pause of seat 1
at tick 2497: brain.lua:129 factory #5 is ready` for each
[pause](brains/brain-lab.md#pauses-and-ignore-pauses) that stopped the
match, or `brain lab: ran past a pause of seat 1 …` while Ignore pauses
is on; and at the end, after a reload,
`brain lab: changed by a reload at tick 3397; reloads 1@3397` (each
reload's seat and tick) before `brain lab: end tick`.

#### `--brain-shadow`

```sh
open-annihilation --skip-intro --mute --headless-check --seed 1234567 --match-ticks 600 --brain-shadow tests/data/brains/steady-shadow --brain-shadow-sections task9 --brain-shadow-log /tmp/shadow-logs
```

BRAIN is an installed brain's id, or a folder (a path that holds `/` or
`\`, or starts with `.`). The brain is seated beside every computer seat
this machine plays, in a skirmish, a campaign mission or a loaded game. A
seat a brain already plays keeps that brain. A network game seats no
shadow. The built-in player plays each seat as before. The brain's orders
are recorded and not applied. An installed id `classic` whose files are
not this build's Classic is the `classic.oabrain` shipped with the game,
the same rule as a seat, and the game says so on standard error. In
Kingdoms the id is `classic-kingdoms`, and needs no installed copy.

At the end of the run, one line is printed for each shadowed seat:

```text
brain shadow: seat 1: start not compared, 601 ticks, no difference
brain shadow: seat 1: start same, 601 ticks, first difference at tick 29 in sort, 20 ticks differ
brain shadow: seat 1: stopped at tick 12: brain.lua:4: something failed
```

The load's player pass is compared too, once, before the ticks
`--match-ticks` runs. A run of 600 ticks compares 601, and the first squad
sort is at tick 29.

`start` is `same`, `differs` or `not compared`. The seat number is the
engine's player index. A stopped brain prints only the stopped line.

`--brain-shadow-sections` is a comma-separated list. A word that is not
`start`, `schedule`, `sort` or `task1` to `task9` is ignored. Left out,
every section is compared. `--brain-shadow-sections` and
`--brain-shadow-log` need `--brain-shadow`.

In Kingdoms the sections are `start`, `schedule`, `muster`, `builder`,
`strike`, `rally`, `air-patrol`, `rest`, `retarget` and `picture`. The brain
plays its turn on the match, and the match is put back before the built-in
player plays the same turn. A second line gives what the turns cost:

```text
brain shadow: seat 0: start same, 6001 ticks, no difference
brain shadow: seat 0: most instructions 32049 at tick 5656, lowest bank 59967951 of 60000000, longest turn 2 ms
```

`--brain-shadow-log DIR` writes `seat-<p>-start-builtin.log`,
`seat-<p>-start-brain.log`, and, for the first differing tick and the two
before it, `seat-<p>-tick-<t>-builtin.log` and `seat-<p>-tick-<t>-brain.log`.

#### `--replay-brain`

```sh
open-annihilation --skip-intro --mute --headless-check --play-demo "match.tad" --match-ticks 3000 --replay-brain ./steady-commander --replay-brain-seats 1,2 --brain-record records.jsonl
```

A replay seat is a read-only copy of a brain beside a recorded player, for
collecting with `brain.record` what a brain would see in games already
played. It is not [`--brain-shadow`](#--brain-shadow), which runs a brain
beside the built-in player of a live match to compare their calls. BRAIN
is a folder (a path that holds `/` or `\`, or starts with `.`), a
`.oabrain` file, or an installed brain's id, read as a brain seat reads it.
A brain that cannot be read, or a level or an option it does not have,
stops the run with status 1, and so does a `--replay-brain-seats` slot that
is not a recorded player or that watched the game.

The recorded players stay recorded: the replay seat does not play them.
Each replay seat loads and runs `fits`, `start` and a turn each tick as a
computer seat in that slot would, on the same allowance. A turn still stops
at 250 milliseconds unless `--replay-brain-millis` names another limit, from
1 through 10000. A whole number of seconds is said as seconds. A match seat
stays at 250 milliseconds either way. The seat reads that
player's view of the game under the recorded game's own visibility rules:
its mapping, line of sight and true (altitude) sight. Playback shows its
viewer the whole map; a replay seat sees only what its player saw, and the
whole terrain only when the game was played with it mapped. Its orders are
refused, its chat is not sent and it cannot draw the game's shared random
numbers, so the playback prints the same `demo tick`, `demo player:` and
`demo summary:` lines, and exits with the same status, as it does without
replay seats. A `--demo-export` file is the same byte for byte too.
[The brain standard](brains/oabrain-standard.md#103-replay-seats) says what
a replay seat reads, and where it differs from a computer seat on purpose:
`brain.strengths` is nil, since a match refreshes those bytes with draws
from the shared random numbers; map sharing between recorded allies is not
followed; with line of sight off a point reads the player's own mapped
ground; and its sight is brought up to date once a tick, before its turn.

```text
replay brain: slot 1 watches steady-commander 1.2 at calm
replay brain: slot 2 removed: steady-commander: tick: brain.lua:4: something failed
```

Each replay seat prints the first line as it is seated, before the playback's own
lines. A replay seat that does not fit, fails its load, `fits` or `start`,
or whose turn fails or runs past its allowance, is removed and prints the
second line, and the playback goes on. A line a replay seat prints goes to
standard error, after `replay brain: slot N tick T: `.

#### `--brain-trace` and `--brain-record`

```sh
open-annihilation --skip-intro --mute --headless-check --seed 4242 --match-ticks 1800 --brain-match tests/data/brains/steady-commander,builtin --brain-map "Ashap Plateau" --brain-trace log.txt --brain-record records.txt
```

Both need `--headless-check` and `--match-ticks`. They work in a brain
match, a Brain Lab match, a shadow run, and any headless skirmish or
campaign mission where brains are seated; a loaded game (`--load`)
writes neither.
`--brain-record` works in a headless playback too, where it writes what
[`--replay-brain`](#--replay-brain)'s replay seats record; there the playback's
own tick count, 600 or `--match-ticks`, bounds it. Without
`--match-ticks` a playback stops at 600 ticks.
The files are created when the match starts. A file that cannot be
created stops the run with status 1. Writing either file leaves the
report, the digest and a `--trace-digest` stream unchanged, and a brain
is charged the same instructions whether or not the record file is open.

`--brain-trace FILE` writes a brain log for every computer seat this
machine plays. The first line is `brain log 1`. Each tick then follows
the call log: a brain's hook calls, orders and draws, and a built-in
seat's orders and draws. A shadow run writes both sides. In the log,
`<p>` is the engine's player index. A brain match's report numbers those
same seats 1 and 2, so report seat 1 is log seat 0.

```text
brain log 1
tick <t> seat <p> builtin|brain
call <hook> <n>…
own-draw <low> <high> <value>
own-draw float <16 hex digits>
order <name> <slot> <n>…
section <name>
draw <bound> <value>
assign <slot> <squad>
move <slot> <x> <y> <z> <queue>
patrol <slot> <x> <y> <z> <queue>
attack <slot> <target>
build <slot> <type> <x> <y> <z>
queue <slot> <type> <count>
on <slot> <0|1>
attack_point <slot> <x> <y> <z>
stance <slot> <move> <fire>
refused <name> <slot>
resync <state>
debug line <colour> <x> <z> <x> <z>
debug circle <colour> <x> <z> <radius>
debug text <colour> <x> <z> <text>
debug mark <colour> <slot> <generation> [<text>]
debug dropped <count>
debug pause <file>:<line> [<message>]
debug pauses dropped <count>
```

Numbers are decimal. Coordinates are signed 16.16 integers. `call` is
written before the hook runs. A unit is its slot, a player is its index,
and an amount is the amount the hook receives. A timer is named `timer`.
`fits` and `start` are logged under tick 0. `brain.random(n)` is
`own-draw 1 n`, and `brain.random(0)` is `own-draw 0 0` with the raw word.
`math.random(m, n)` is `own-draw m n`. `math.random()` is
`own-draw float` and 16 lower-case hex digits of the value's bits.
`brain.shared_random` is a `draw` line. An order the lines above already
name is written as that line. Any other order is `order` and its numbers
follow in the order the brain passed them.

A `debug` line is a shape a brain drew with
[`brain.debug`](brains/oabrain-standard.md#57-debug-drawing). Its places
and radius are whole world units, its colour `seat` or `#` and six
lower-case hex digits, and a mark's unit is its slot and the slot's
count of units made. A turn writes its first 256 shapes, then
`debug dropped` and how many it left out. A `debug pause` line is a
[`brain.debug.pause`](brains/oabrain-standard.md#58-pausing-in-brain-lab):
the file and the line of the Lua code that called it, as the package
names the file, and its message; `?:0` when Lua cannot tell. A turn
writes its first 16, then `debug pauses dropped` and how many it left
out.

`--brain-record FILE` writes JSON lines, UTF-8, one record a line. Keys
stay in the order shown. Numbers are whole. The same match writes the
same bytes on every machine: the file holds no time, path, user or
engine version, unless `--brain-turn-times` is set. A record's seat
number is the engine index plus one.

```text
{"kind":"header","format":1,"map":"Ashap Plateau","seed":4242,"seats":[{"seat":1,"brain":"learned-scout","version":"1.0","level":"rule"},{"seat":2,"brain":"builtin","level":"easy"}]}
{"kind":"sample","tick":300,"seat":1,"features":{"sectors":{"shape":[2,8,8],"values":[0,65536]}},"decision":17}
{"kind":"result","seat":1,"winner":false,"tick":1800,"units":4,"team":5,"outcome":"draw","reason":"time"}
```

The header lists each computer seat this machine plays, in index order.
A brain's seat names its id, version and level. A built-in seat names
`builtin` and that seat's own level, `easy`, `medium` or `hard`, and has
no version. In a Brain Lab match that level is the seat's, the same word
the `brain lab:` report line prints, not the match's difficulty. In a
playback the header states the recorded game's visibility rules after the
seed, `"visibility":{"mapping":false,"line_of_sight":true,"altitude_sight":true}`:
whether the terrain had to be explored, whether line of sight was on, and
whether it was true sight; a replay seat follows them. The header then lists
each replay seat, by its recorded player's slot from 1: the brain's id,
version and level, then `"replay":true` and the recorded player's side. It
never names the player. A sample is
one `brain.record` call: features in byte order of their names, each
value a tensor of counts of 65536ths (`65536` is 1), and a decision that
is either an integer or a tensor of the same shape. An integer decision
is that integer, not a count of 65536ths. A sample recorded during a turn
is written after that turn returns. After a brain match or a Brain
Lab match that played to its report, one result line follows for each
seat, from 2 to 10. `units` is how many units that seat still has.
`winner` is true only for a seat that won. `team` is the seat's alliance
number: 0 to 4 for teams 1 to 5, and 5 when the seat is in no alliance,
which is both seats of a brain match. Each seat with 5 is its own side. `outcome` is `won`, `lost` or
`draw`. `reason` is the word the report prints: `last-standing`,
`first-defeat`, `draw`, `time` or `game-rules`. When the match reaches
`--match-ticks` with more than one team still in play, every seat that
still has units has outcome `draw` and reason `time`. A seat with no
units left then has outcome `lost`. A seat with no units is `lost` even
when a teammate won or the team is still in play; a team won when any
seat on it has outcome `won`. A match that does not play writes no
result lines.
When a playback ends, one result line follows for each replay seat seated,
removed or not, in the same key order with no `team`, since a recording
holds no fixed alliance number:

```text
{"kind":"result","seat":1,"winner":true,"tick":42965,"units":0,"outcome":"won","reason":"replay","decided":42711,"alliance":[1,2]}
{"kind":"result","seat":2,"winner":false,"tick":3000,"units":11,"outcome":"unknown","reason":"removed","removed":600}
```

The outcome is decided when the recorded game is: at the first tick at
which every recorded player outside one alliance has no live unit, once
every recorded player has had one, that alliance's players are `won` and
the others `lost`, and `decided` gives that tick. A game that is not decided
by the last tick played has no `decided`: a player with no live unit then
is `lost`, and any other `unknown`, a word a match's result never uses.
`units` is the recorded player's live units at the end, which can be 0 for
the winner too, when its units go before the recording ends. In a team
game every player of the deciding alliance is `won`, even one with no unit
left at that tick. That differs from a match's result, where such a seat is
`lost` and its team's result is read from `team`: a replay result line has
no `team`, so each player's outcome says its alliance's result. `winner` is
true only for `won`. `reason` is `replay`, or `removed` for a seat whose
turn failed or hung, with `removed` giving the tick it
was removed at: its samples stop there. When the game was decided,
`alliance` follows the other keys and lists that alliance's seats, from
1, in slot order, as they stood at `decided`. Seat 1 is recorded slot 0.
A game that was not decided has no `alliance`. The same list is written
on every result line of that playback.

`--brain-turn-times` needs `--brain-record`. It writes one line each time
a computer seat or a replay seat takes a turn, after that turn returns:

```text
{"kind":"turn","tick":30,"seat":1,"micros":15,"charge":1000}
```

`tick` is the game tick. `seat` is the engine index plus one. `micros` is
the game thread's processor time for that turn, in whole microseconds,
not wall time. `charge` is the instructions that turn was charged. A
built-in seat is charged none, so its `charge` is 0. A seat handed back
to the built-in player keeps writing a line each turn, with `charge` 0.
A replay seat writes the same line. `micros` and `charge` are that seat's
turn.
The time is read around the turn, from `CLOCK_THREAD_CPUTIME_ID` on macOS
and Linux and from `GetThreadTimes` on Windows. `GetThreadTimes` moves in
clock-tick steps (about 15.6 ms), so on Windows a single turn often reads
0 and the value is for totals over many turns. A build with no thread
processor clock refuses the flag with `--brain-turn-times needs a thread
processor clock, which this build does not have`. If a read fails partway
through a run, turn lines stop and one line says `--brain-turn-times: the
thread processor clock stopped answering`. A failed read is never written
as 0. A brain is not given a clock, and the match plays out as it does
without the flag. These lines are the only part of the record that can
differ between machines. The same run without the flag writes the same
record with the turn lines left out, and the same digest.

The record file stops growing at 1 GiB. Its last line is
`{"kind":"full"}`, standard error says `brain record is full`, and the
match goes on. A turn's lines are written after the turn returns, in the
order they were recorded. Seats keep that order because one seat finishes
before the next starts. The file is not brought up to date after each line.
It is brought up to date when the match ends, when the full line is written,
and when the file is closed. One turn holds at most the bytes still left
under 1 GiB. Past that, the same full line ends the file.

#### `--order-log`

```sh
open-annihilation --skip-intro --mute --headless-check --seed 4242 --match-ticks 1800 --brain-match builtin,builtin --brain-map "Ashap Plateau" --order-log orders.jsonl
```

`--order-log FILE` writes the orders seats give, from the built-in
computer player and from brains alike. The engine's own orders are not
in the log: a unit sent off a build site, and an order a mission gives
a unit. It needs `--headless-check` and `--match-ticks`, and it cannot
be used with `--load`. It works in a brain match, a Brain Lab match,
and any headless skirmish of `--match-ticks` ticks. The file is created
when the match starts. A file that cannot be created stops the run
with status 1. The same match with and without the file has the same
digest. Pair it with `--record-game` or `--net-record`: the recording
and this log are the same match.

An order that puts nothing new on a unit's queue is left out: a factory
count merged into its last order, and a rally or an attack the unit
keeps instead of taking a new order. The built-in player's stance is
left out too. It writes that stance straight into the unit's flags.

The file is JSON lines, UTF-8, one order a line. Keys stay in the order
shown. Numbers are whole. The same match writes the same bytes on every
machine: the file holds no time, path, user or engine version. A seat
number is the engine's player index plus one, the same numbers a brain
match's report uses. `x` and `z` are signed 16.16 map units.

```text
{"kind":"header","format":1,"map":"Ashap Plateau","seed":4242,"seats":[{"seat":1,"controller":"builtin","brain":null},{"seat":2,"controller":"brain","brain":"learned-scout"}]}
{"kind":"order","tick":40,"seat":1,"unit":12,"type":"ARMCOM","order":"move","x":26214400,"z":23592960,"target":null,"build":null,"queued":false}
```

The header lists each computer seat this machine plays, in index order.
`controller` is `builtin` or `brain`. `brain` is that brain's id, or
null for a built-in seat. An order's `order` is `move`, `patrol`,
`attack`, `attack_ground`, `guard`, `build`, `reclaim`, `repair`,
`capture`, `resurrect`, `dgun`, `stop`, `wait`, `self_destruct`, `on`,
`off`, `stance`, or the engine's own name for any other. `target` is
the unit the order aims at, or null. `build` is the type a build order
constructs, or null. `queued` is true when the order was added behind
the unit's other orders.

#### `--minimap-movie` and `--minimap-track`

```sh
open-annihilation --skip-intro --mute --headless-check --seed 4242 --match-ticks 18000 --brain-match ./work/steady-commander,builtin --brain-map "Ashap Plateau" --minimap-movie match.png --minimap-track match.jsonl
```

`--minimap-movie FILE` writes a movie of the match's minimap, to watch at
a glance what a headless match did. It is an animated PNG (APNG), which
browsers and common image viewers play; a viewer that knows no animation
shows its first frame. Each frame holds:

- the map's minimap picture, the one the game's minimap shows, each of its
  pixels a square of `--minimap-movie-scale` pixels (2 when left out). A map
  with no minimap picture is drawn from its tiles;
- a dot for every unit, in its player's minimap colour: a small square for
  a unit that moves, a square edged in black for a building, and a larger
  square edged in white (in black for a light colour) for a commander. A
  unit's place is its place on the game's own minimap;
- where a unit died, a flash: a white disc, then a ring that widens and
  turns yellow, orange and red, over 0.4 seconds of the movie at 10 frames
  a second (and over at least 3 frames). A building's
  and a commander's flash is larger, and where a building was lost a dark
  red cross stays for 3 seconds of the movie;
- under the map, a strip with the match's time (minutes and seconds), its
  tick after `T`, and each player's colour with its live units, as many
  players as the width holds.

A frame is taken every `--minimap-movie-speed` × 30 ÷ `--minimap-movie-fps`
ticks, from the tick the match was first stepped: at the default 5 times
real time and 10 frames a second, every 15 ticks, so a 10-minute match
plays in 2 minutes. When the match ends a last frame shows its last tick,
the flashes in it play out, and the last frame holds for 3 seconds before
the movie loops. A 10-minute match of three seats at the defaults is about
600 KB at 504 pixels across. Each frame after the first stores only the
rectangle that changed, and in it only the pixels that changed, so a
frame costs well under a kilobyte whatever the map. A movie stores frames
up to 512 MiB of them, the frame that passes it included; standard error
then says `minimap movie is full: no frame after tick` and the tick, and
the frames after it are counted but not drawn. The track goes on.

Once the run ends, the movie is written and one line printed on standard
output (`--minimap-track` alone prints none):

```text
minimap movie: frames 1201 stored 1201 size 504x522 bytes 674725 ticks 0 to 18000
```

`frames` counts the frames taken and `stored` those the file holds; a frame
equal to the one before lengthens it instead of being stored. `size` is the
movie's width and height in pixels, and `ticks` the first and last frame's
ticks.

`--minimap-track FILE` writes the same frames as JSON lines, UTF-8, one
record a line, with or without a movie; the speed and frame rate options
set its frames too. Keys stay in the order shown. Numbers are whole, but
for a `speed` with a fraction. A seat is the player's index plus one.

```text
{"kind":"header","format":1,"map":"Ashap Plateau","map-width":4096,"map-height":4096,"movie-width":504,"movie-height":522,"scale":2,"speed":5,"frames-per-second":10,"start-tick":0,"seats":[{"seat":1,"colour":"#1747e7"},{"seat":2,"colour":"#d32b00"}]}
{"kind":"frame","frame":0,"tick":0,"units":[[1,1,3504,182,"c"],[251,2,848,3574,"c"]]}
{"kind":"death","frame":71,"tick":1051,"unit":1,"seat":1,"x":3105,"y":923,"mark":"c","type":"ARMCOM"}
{"kind":"end","tick":1051,"frames":75}
```

| Record | What it holds |
|---|---|
| `header` | The map and its size in world pixels, the movie's size in pixels, the scale, the speed, the frame rate, the tick of the first frame, and each player the strip lists with its colour as `#rrggbb`. |
| `frame` | One frame: its number from 0 (frame `n` shows at `n` ÷ `frames-per-second` seconds into the movie), the match's tick it shows, and every unit as `[slot, seat, x, y, mark]`. |
| `death` | A unit's death, written with the first frame that shows it: that frame, the tick the unit died, its slot, its seat, its place, its mark and its type's name (FBI `UnitName`). |
| `end` | The last frame's tick and the frames taken. |
| `full` | The track stopped at 1 GiB; standard error says `minimap track is full`. |

`x` and `y` are the unit's place on the minimap in world pixels: `x`
across, and `y` down, which is its ground position less half its height,
as the game's minimap draws it. A movie pixel is at `x` × `movie-width` ÷
`map-width` across and `y` × (`movie-height` − 9 × `scale`) ÷
`map-height` down, rounded toward zero. `mark` is `m` for a unit that moves on
the ground or the water, `a` for one that flies, `b` for a building and
`c` for a commander.

Both options need `--headless-check`. They work in a brain match, a Brain
Lab match, a headless skirmish, a campaign mission, a loaded game, and a
recording played with `--play-demo`, so any replay can be turned into a
movie. The files are created, empty, when the run starts: a file that
cannot be created stops the run with status 1. A run that plays no match
leaves them empty, says `minimap movie: no match was played; nothing was
written` on standard error and ends with status 1 when it would have
ended with 0. A run that plays more than one match keeps the last one's
movie, and its track holds each match from its own header, with an `end`
record after the last. A jump back, or forward by more than two seconds
of movie, as a replay makes, is a cut: the next frame shows the new tick
at once.

The movie and the track only read the match. A run prints the same report,
digest and `--trace-digest` stream with them as without, a loaded game
reaches the same digest, and a replay plays to the same digest.

## Ways to launch a game

A launcher, a server or a shortcut can start a network game with the map,
the rules, the players, the content and the status stream already chosen.
The battle room then opens ready, and the intro is skipped. There are five
ways to say what the game is:

| Way | For example | What it reads |
|---|---|---|
| A launch file | `open-annihilation -c host-now.oalaunch` | an `.oalaunch` file: every setting of the battle room ([Launch files](#launch-files)) |
| Options alone | `open-annihilation --host --map "Acid Foursome"` | the same settings, an option for each ([Launch settings](#launch-settings)) |
| A launcher's settings file | `open-annihilation -c launcher.ini` | the settings 3.1c's `-c` file holds ([The `-c` file](#the--c-file)) |
| A pipe | `cat host-now.oalaunch \| open-annihilation` | a launch file, from standard input ([Standard input and pipes](#standard-input-and-pipes)) |
| Opening the file | a double-click on `host-now.oalaunch` | a launch file, as `-c FILE` reads it ([Opening a launch file](#opening-a-launch-file)) |

3.1c's `-h`, `-n` and `-b` switches work beside `-c` as they do in 3.1c
([The 3.1c command line](#the-31c-command-line)). On their own they start no
game: `-n1:192.0.2.10` alone opens the multiplayer screens over TCP/IP at
that address, as in 3.1c, and the game list shows the games there for the
player to choose.

`-c FILE` and `--launch FILE` are one option. Each names a launch file, which
is either Open Annihilation's own `.oalaunch` file or the settings file a
launcher already writes. The game tells them apart by what the file holds,
whatever its name: a file whose first line is `oalaunch: 1` is an `.oalaunch`
file, and a file with a `[totala]` section is a launcher's. A file that is
neither is refused. `-c -` and `--launch -` read the file from standard
input. `-c` and `--launch` cannot both name a file. `--launch` needs one; a
`-c` with no word after it starts no launch, as in 3.1c.

Each setting of a launch file has an option of its own. An option beside a
file replaces that field of the file, whichever is written first. The
options work without a file too: `--host` or `--join ADDRESS` with any of
them starts a launch of its own. Without a launch file, `--host` or
`--join`, a launch option is refused: `--metal needs --host or --join`.

A value is checked as the file's value is. A launch the game cannot use
ends the game before a window opens, with status 2 and one line that names
the file and the field (`host.oalaunch: rules.metal: 250000 is above
10000`), or the option (`--metal: 250000 is above 10000`). The password is
never part of that line and is never written to the log.

The launch stays active for the whole run, and every battle room applies it
as it opens. A player who joins takes the launch's player settings and
computer players; the host's rules are the ones that play.

A game hosted by a launch, `--host` with a launch option included, is for
players who were started by a launch as well. The GOG release of 3.1c, 3.1c
itself and Open Annihilation from its menus are told "You do not have a
compatible version for this game." Host with `--host` alone, or from the
menus, for a game that anyone can join.

### Examples

Each example names its files from the folder the game is started in. A
launch file named without a folder is looked for there first, then in the
game folder.

#### Hosting from a launch file

`host-now.oalaunch`:

```yaml
oalaunch: 1
game:
  role: host
  name: Friday game
player:
  name: Ann
  side: arm
map: Acid Foursome
rules:
  commander-death: ends
  metal: 2000
computer-players:
  - side: core
    team: 2
    difficulty: hard
```

```sh
open-annihilation -c host-now.oalaunch
```

The battle room of Friday game opens on Acid Foursome, with Ann on Arm and
a Core computer player on team 2 that plays hard, a commander's death ending
that player's game, and 2000 metal to start. `--launch host-now.oalaunch`
does the same. The other players join at this computer's address.

#### Joining from a launch file

`join-friday.oalaunch`:

```yaml
oalaunch: 1
game:
  role: join
  address: 192.0.2.10
player:
  name: Ben
  side: core
  team: 1
```

```sh
open-annihilation -c join-friday.oalaunch
```

The game joins the game at 192.0.2.10 at once, as `--join 192.0.2.10` does,
and takes its seat as Ben, on Core and team 1. A file that joins leaves
`rules` out: the host's rules play. `game.password` is the password sent,
and `game.name` chooses among several games at the address. When no game
answers there, the game list says so, and you can try again by hand.

#### A launcher's settings file

`launcher.ini`:

```ini
[totala]
watching=2
mapmode=2
location=2
cheats=1
los=1
deathopt=2
metal=1000
energy=1000
lockOptions=0
playerlimit=4
pfs=0
session=Friday game
provider=Launcher
mission=Acid Foursome
timelimit=0
registeredonly=0
tournment=1
tournament=1
```

```sh
open-annihilation -c launcher.ini
```

The file names no `connect`, `creator` or `address`, so the game hosts over
TCP/IP at once, on Acid Foursome for four players, with watchers allowed,
a mapped start, random positions, cheats off, true line of sight, a
commander's death ending that player's game and 1000 metal and energy. The
battle room's Previous Menu reads Launcher. The log names `tournment` and
`tournament`, which 3.1c does not read. `--join 192.0.2.10` beside the file
joins that address instead.

#### A launch on one line

The launch of `host-now.oalaunch`, as options:

```sh
open-annihilation --host --game-name "Friday game" --player-name Ann --side arm --map "Acid Foursome" --commander-death ends --metal 2000 --computer-player core:2::hard
```

An option beside a file replaces that field. This hosts the file's game
with 5000 metal instead:

```sh
open-annihilation -c host-now.oalaunch --metal 5000
```

#### A launch piped in

On Linux:

```sh
cat host-now.oalaunch | ./open-annihilation
```

On macOS, to the program inside the app, or to the app through `open`:

```sh
cat host-now.oalaunch | "/Applications/Open Annihilation.app/Contents/MacOS/open-annihilation"
cat host-now.oalaunch | open -f -a "Open Annihilation"
```

On Windows, in a Command Prompt:

```bat
type host-now.oalaunch | open-annihilation.exe
```

A script can write the launch itself, with no file:

```sh
open-annihilation --launch - <<'EOF'
oalaunch: 1
game:
  role: host
  name: Quick game
map: Acid Foursome
EOF
```

A launcher's settings file is read from standard input only after
`-c -` or `--launch -`:

```sh
cat launcher.ini | open-annihilation -c -
```

#### A shortcut

A Windows shortcut's **Target** starts a launch file with:

```bat
"C:\Program Files\Open Annihilation\open-annihilation.exe" -c "C:\Users\Ann\Documents\host-now.oalaunch"
```

On a Steam Deck the same goes in the game's **Launch Options**:
`-c /home/deck/host-now.oalaunch`.

#### A launch the game refuses

```sh
open-annihilation --host --metal 20000
```

prints `open-annihilation: --metal: 20000 is above 10000` and ends with
status 2, before a window opens.

## Launch files

The `.oalaunch` file is YAML. Its first line is `oalaunch: 1`; blank lines
and comments may come before it. A missing header, or another number, is
refused. Every other key is a setting's field, grouped by the field's first
word, and a key that is not one is refused with its full name
(`rules.nope`). Each key is named in full words for what it holds.

| Group | What it holds |
|---|---|
| `game` | The network game: whether this player hosts or joins, the address to join, the game's name and password, the player limit, the launcher's name on the battle room's caption, a tournament game, a game closed to more players, and the DirectPlay application GUID and port (`game.directplay`). |
| `player` | This player's seat: name, side or watching, team and colour. |
| `map` | The map the host plays. |
| `rules` | The host's rules: commander death, starting metal and energy, the unit limit, line of sight, mapping, start positions, cheats, watchers, the time limit, the lock on the options and the unit restrictions. A player who joins does not apply them: the host's rules are the ones that play. |
| `computer-players` | The computer players this machine seats, a list. |
| `content` | The base game, expansions, mod and mutators this run plays. |
| `status` | The status stream ([multiplayer/status.md](multiplayer/status.md)). |

A setting written `on` or `off` may also be written `true` or `false`. A
setting the file leaves out keeps the battle room's own choice.

`game.role` is `host` or `join`. A file that leaves it out needs `--host` or
`--join ADDRESS` on the command line. A host plays over TCP/IP. A player who
joins needs `game.address`, or `--join ADDRESS`.

Each item of `computer-players` is a group of `side` (`arm`, `core`, a
number from 0 through 31 or a name of 1 to 29 characters, matched without
regard to case; a side this game does not have leaves the room's own
choice), `team` (`1` to `5`, or `none`), `colour` (`1` to `10`), `difficulty`
(`easy`, `medium` or `hard`) and `brain`, an installed brain's id. Any but
the side may be left out, and the battle room then chooses it as it does
for a computer player a click seats: no team, the next free colour, hard,
and the room's own brain. A brain that is not installed refuses the launch.
One that does not fit the game plays the built-in player. A refusal names
an item by its place, counting from 1 (`computer-players[2].team`,
`computer-players[2].brain`). A deathmatch or a tournament game seats no
computer players, and the computer players and the player must fit
`game.player-limit`.

`rules.unit-restrictions` is a group of units and their limits, each unit by
its FBI UnitName in any case: `0` cannot be built, `1` to `100` is the most
each player may build, and `no-limit` lifts the limit, as the battle room's
Restrictions does. A unit the game's content does not have is left out.

`content` chooses what this run plays, as the Library's choice would, and
only for this run. `base-game` is the base game's id, `expansions` a list of
expansion ids, which needs a base game, and `mod` a mod's id, or the path of
a mod folder or a mod profile. If this player does not have the base game,
an expansion or the mod, the game ends before a window opens, with status
2, and the line says which (`host.oalaunch: content.mod: "ridge" is not an
installed mod`). A file that leaves `content` out plays what the Library
has chosen.
`--content`, `--base-game`, `--mod` and `--mod-dir` beside the file replace
that choice.

`content.mutators` is the mutators this run plays, in the order they apply,
top to bottom, at most 32. Each item is an installed mutator's id, or a
group of its `id`, the `version` it must be and the `options` it plays with.
An option is `on`, `off`, `true`, `false`, a number or text. A mutator that
is not installed is refused before a window opens, and the line names the
file and the item (`host.oalaunch: content.mutators[2]: "wide-sight" is not
an installed mutator`). A version the file names that is not the installed
one is refused the same way (`host.oalaunch: content.mutators[1]: "wide-sight"
1.2 is not installed; 1.3 is`), and so is an option the manifest does not
have or a value outside it. `--mutator` beside the file replaces the list.
The list applies in a `--headless-check` run too. A file without the field
plays no mutators unless `--mutator` names some.

`map` is the map's shown name, or its key (`name@package` for a pack map). A
map that is not installed is refused before a window opens
(`host.oalaunch: map: "Acid Foursum" is not an installed map`). The game
does not open on a different map.

`status` turns on the status stream. `standard-output: on` is
`--status-stdout`, `file` is `--status-file`, `quit-after-game: on` is
`--quit-after-game` and `after-score` is `--quit-after-game=after-score`.
The options beside the file replace the field they name. A launch from
standard input sets the status stream too.

### A full example

A host on Acid Foursome for four players, Core on team 1, with two computer
players and the made-up mod Ridge, which must be installed for the file to
start. The GUID in the example is Total Annihilation's own; a launcher
written for 3.1c passes the GUID it uses for Ridge.

```yaml
oalaunch: 1
game:
  role: host
  name: Example game
  password: secret
  player-limit: 4
  launcher-name: Ladder
  tournament: off
  closed: off
  directplay:
    application-guid: "{99797420-F5F5-11CF-9827-00A0241496C8}"
    port: 47624
player:
  name: Commander
  side: core
  team: 1
  colour: 2
map: Acid Foursome
rules:
  commander-death: ends
  metal: 1000
  energy: 1000
  unit-limit: 250
  line-of-sight: true
  mapping: mapped
  start-positions: random
  cheats: off
  watchers: on
  time-limit: 0
  lock-options: false
  unit-restrictions:
    CORKROG: 0
    ARMFLASH: no-limit
computer-players:
  - side: arm
    team: 2
    colour: 5
    difficulty: hard
  - side: core
    team: 1
content:
  base-game: totala
  expansions: [core-contingency]
  mod: ridge
  mutators:
    - wide-sight
    - id: fast-builders
      version: "1.0"
      options:
        factor: 2
status:
  standard-output: on
  file: status.jsonl
  quit-after-game: on
```

The battle room then uses commander ends, metal 1000, energy 1000, a unit
limit of 250, true line of sight, a mapped start, random positions, cheats
off, watchers on and a player limit of 4, with the Krogoth out and the Flash
without a limit. The host is Core on team 1 in colour 2, beside an Arm
computer player on team 2 in colour 5 and a Core one on team 1. The map is
Acid Foursome. The run plays wide-sight, then fast-builders at version 1.0
with factor 2. The same launch on the command line, the content and status
groups left out:

```sh
open-annihilation --host --game-name "Example game" --game-password secret \
    --player-limit 4 --launcher-name Ladder --player-name Commander --side core --team 1 \
    --colour 2 --map "Acid Foursome" --commander-death ends --metal 1000 --energy 1000 \
    --unit-limit 250 --line-of-sight true --mapping mapped --start-positions random \
    --cheats off --watchers on --unit-restriction CORKROG=0 \
    --unit-restriction ARMFLASH=no-limit --computer-player arm:2:5:hard \
    --computer-player core:1
```

## Launch settings

Every setting a host or a joining player can choose in the battle room is a
field of the `.oalaunch` file and an option. The fields are grouped in the
file by their first word: `game` for the network game, `player` for this
player's seat, `rules` for the host's rules, then `map`, `computer-players`,
`content` and `status`. On the command line a setting written `on|off` takes
`on` or `off`, and in the file `true` or `false` as well.
`--tournament`, `--closed` and `--lock-options` alone turn their setting on,
and `--tournament=off`, `--closed=off` and `--lock-options=off` turn it off.

What a launch does not set is what a player does in the room rather than
chooses for it: READY, an alliance with a player who has joined, the
screen size the RES column shows, which is the player's own Screen size
setting and which the room only shows, and the buttons a mod adds, which
type a command into the chat.

A host's room lets one player start against computer players. A launch
that locks the options (`rules.lock-options`, `-b lock`, or the `-c`
file's `lockOptions`) arranged its players, so its room keeps 3.1c's rule:
START waits for a remote player.

<!-- netgame-launch-help checks that this table is the table of launch
settings in src/totala/app/netgame/launch_file.cpp, word for word. -->

| Field | Option | What it sets |
|---|---|---|
| `game.role` | `--host \| --join ADDRESS` | Hosts the game, or joins the game at `game.address`: `host` or `join`. A host plays over TCP/IP. |
| `game.address` | `--join ADDRESS` | The address of the game to join, at most 63 characters. A host needs none. |
| `game.name` | `--game-name NAME` | The game's name, at most 16 characters. |
| `game.password` | `--game-password PASSWORD` | The game's password, at most 10 characters. It is never written to the log. |
| `game.player-limit` | `--player-limit N` | How many players the game takes, from 2 through 10. |
| `game.launcher-name` | `--launcher-name NAME` | The launcher's name, at most 15 characters. The battle room shows it in place of Previous Menu when it has at most 11. |
| `game.tournament` | `--tournament[=on\|off]` | A tournament game: `on` or `off`. It seats no computer players, and with `rules.lock-options` the players' sides and teams are locked too. |
| `game.closed` | `--closed[=on\|off]` | Closes the game to more players once the launch's own computer players are seated: `on` or `off`. |
| `game.directplay.application-guid` | `--dplay-guid GUID` | The DirectPlay application GUID the game hosts under and looks for, with or without braces. |
| `game.directplay.port` | `--dplay-port PORT` | The DirectPlay port the game hosts on and looks for games at, from 1 through 65535. |
| `game.platform-key` | `--platform-key KEY\|none` | The launcher's X25519 public key, 64 hexadecimal digits, or `none`. When the mod's recorder has its host send a copy of the game's packet key, the copy is encrypted to this key, and whoever holds the private key can read the game's packets. When this is left out, a game started from a launch file uses the recorder's own key, and any other game sends no copy. |
| `player.name` | `--player-name NAME` | The player's name, at most 16 characters. |
| `player.side` | `--side arm\|core\|watcher\|0-31\|NAME` | The player's side: `arm`, `core` or `watcher` to watch instead of play, a side's number from 0 through 31 (SIDEDATA's sections, counting from 0) or its name, 1 to 29 characters, matched without regard to case. A side this game does not have leaves the battle room's own choice. |
| `player.team` | `--team 1-5\|none` | The player's team, from 1 through 5, or `none`. |
| `player.colour` | `--colour 1-10` | The player's colour, from 1 through 10 in the order the battle room steps through them. A colour another player has gives the next free one. |
| `map` | `--map NAME` | The map the host plays: the name the list shows, or its key (`name@package` for a pack map). At most 63 characters. |
| `rules.commander-death` | `--commander-death continues\|ends\|deathmatch` | What a commander's death does: the game `continues`, the player's game `ends`, or `deathmatch`. |
| `rules.metal` | `--metal N` | Starting metal, from 0 through 10000. 0 leaves the battle room's own amount. |
| `rules.energy` | `--energy N` | Starting energy, from 0 through 10000. 0 leaves the battle room's own amount. |
| `rules.unit-limit` | `--unit-limit N` | The most units each player may have, from 20 through 6553. |
| `rules.line-of-sight` | `--line-of-sight true\|circular\|permanent` | What each player sees: `true` line of sight, `circular` or `permanent`. |
| `rules.mapping` | `--mapping mapped\|unmapped` | Whether the map starts `mapped` or `unmapped`. |
| `rules.start-positions` | `--start-positions fixed\|random` | Whether players start at `fixed` or `random` positions. |
| `rules.cheats` | `--cheats on\|off` | Whether the cheat codes work: `on` or `off`. |
| `rules.watchers` | `--watchers on\|off` | Whether players may watch instead of play: `on` or `off`. |
| `rules.time-limit` | `--time-limit N` | A whole number of 0 or more, kept and passed on with the score report. |
| `rules.lock-options` | `--lock-options[=on\|off]` | Locks the battle room's option controls for a host: `on` or `off`. |
| `rules.unit-restrictions` | `--unit-restriction UNIT=0-100\|no-limit` | Build limits, as the battle room's Restrictions sets them: each unit by its FBI UnitName (such as `CORKROG`), from 0, which cannot be built, through 100, or `no-limit`. Give the option once for each unit. A unit the game's content does not have is left out. |
| `computer-players` | `--computer-player arm\|core\|0-31\|NAME[:TEAM[:COLOUR[:DIFFICULTY[:BRAIN]]]]` | The computer players this machine seats, at most 9, each with a side (`arm`, `core`, a number from 0 through 31 or a name of 1 to 29 characters, matched without regard to case; a side this game does not have leaves the room's own choice), and a team, colour and difficulty (`easy`, `medium` or `hard`) the battle room otherwise chooses, then a brain's id. A brain that is not installed refuses the launch; one that does not fit plays the built-in player. Give the option once for each. |
| `content.base-game` | `--content GAME[:EXPANSION,...]` | The base game this run plays, by its id. |
| `content.expansions` | `--content GAME[:EXPANSION,...]` | The expansions this run plays, a list of ids. It needs a base game. |
| `content.mod` | `--mod FILE \| --mod-dir PATH` | The mod this run plays: in the file a mod's id or a path, and on the command line its profile or its folder. |
| `content.mutators` | `--mutator PATH\|ID[:OPTION=VALUE,...]` | The mutators this run plays, applied top to bottom, at most 32: each an installed mutator's id, or a group of its `id`, the `version` it must be and the `options` it plays with. Give the option once for each. |
| `status.standard-output` | `--status-stdout` | Writes the status stream on standard output: `on` or `off`. |
| `status.file` | `--status-file PATH` | Writes the status stream to this file. |
| `status.quit-after-game` | `--quit-after-game[=after-score]` | Leaves when the game ends (`on`), stays (`off`), or leaves after the score (`after-score`). |

`--computer-player` takes the computer player's side (`arm`, `core`, a
number from 0 through 31 or a name of 1 to 29 characters), then, after a colon
each, its team (`1` to `5`, or `none`), its colour (`1` to `10`), its
difficulty (`easy`, `medium` or `hard`) and a brain's id. A part left out
or left empty is chosen by the battle room: `core:2::hard` is Core on team
2, in the next free colour, playing hard, with the room's own brain.
`core:2::hard:steady-commander` seats that installed brain at the level
hard gives. The difficulty is the built-in player's word, difficulty 0, 1
or 2 whatever names the mod gives them, and a brain plays the level whose
`difficulty` is the mod's name for that number: under a mod whose menus
call difficulty 2 Easy, `hard` seats the brain's `easy` level
([3.2 Levels](brains/oabrain-standard.md#32-levels)). A brain that is not installed refuses the launch. One that
does not fit the game plays the built-in player. The first
`--computer-player` replaces the file's list, and each adds one computer
player.

`--unit-restriction` takes a unit's FBI UnitName, an equals sign and its
limit, such as `CORKROG=0`. In the file the restrictions are a group of
`UNIT: LIMIT` lines under `rules.unit-restrictions`. The first
`--unit-restriction` replaces the file's restrictions, and a later one for
the same unit replaces the earlier.

A deathmatch or a tournament game seats no computer players, the computer
players and the player must fit the player limit, and a host who watches
needs `rules.watchers` on. The game refuses a launch that breaks one of
these, naming the field or the option.

## Standard input and pipes

When the game is given no launch file, and its standard input is a pipe or
a file rather than a terminal, it looks at the first bytes. When they are
`oalaunch:` the game reads the launch from standard input, as `--launch -`
would, so

```sh
cat host-now.oalaunch | open-annihilation
```

starts that launch. The game waits at most a quarter of a second for the
first byte. When none comes, or the bytes do not begin `oalaunch:`, it
starts as usual, so a program that starts the game with a pipe it never
writes to does not hold the start up. Once a launch has begun, the rest of
it must arrive within two seconds, and the game refuses a launch that does
not end by then. A launcher's settings file is read from standard input
only with `-c -` or `--launch -`.

- **Linux:** the program reads its standard input when it is started from
  a terminal or by another program, as above.
- **Windows:** the same works from a Command Prompt:
  `type host-now.oalaunch | open-annihilation.exe`.
- **macOS:** the program inside the app reads its standard input when
  Terminal or another program starts it:

  ```sh
  cat host-now.oalaunch | "/Applications/Open Annihilation.app/Contents/MacOS/open-annihilation"
  ```

  An app started through `open`, from Finder or from the Dock has no
  standard input to read. `open -f -a` hands it the launch as a file
  instead:

  ```sh
  cat host-now.oalaunch | open -f -a "Open Annihilation"
  ```

  `open -f` writes what it is given to a temporary `.txt` file, and `-a`
  opens that file in the app, which reads it by what it holds, as
  [Opening a launch file](#opening-a-launch-file) says: at once when the
  game was not running, or from the main menu when it was.

`open "Open Annihilation"` alone cannot take a pipe: `open` does not pass
its standard input to the program it starts, and without `-a` it looks for
a file of that name. Use `open -f -a "Open Annihilation"`, or the program
inside the app.

## Opening a launch file

`.oalaunch` is one of the file types the game registers, with the game's
icon, so a launch file a lobby or a friend gives you opens with a
double-click, from Open With, or dropped on the game's window:

- **Windows:** the game registers it for you each time it starts, under
  `HKEY_CURRENT_USER\Software\Classes`, and the installer registers it for
  everyone who uses the computer. Both open it with
  `"<install folder>\open-annihilation.exe" -c "%1"`; uninstalling removes
  the installer's association.
- **Linux:** the game adds the MIME type `application/x-oalaunch` to your
  data folder, for files named `*.oalaunch` and for any text that begins
  `oalaunch:`, and a desktop entry of its own that opens it with
  `open-annihilation -c %f`.
- **macOS:** the app declares the type and is its owner, so Finder opens it
  with Open Annihilation. The app also takes a plain text file it is handed
  without being its opener, which is what `open -f -a` sends.

Settings › System › **Launch files (.oalaunch)** chooses whether this copy
opens them, On at first: Off withdraws the registration the game made for
you on Windows and Linux, and on macOS hands them to the program that opens
plain text ([Settings](settings.md#system)). On Windows, Off also hides the
installer's association for everyone from your account alone, so a copy the
installer set up no longer opens them for you either; the other accounts on
the computer keep it.

What an opened launch file does depends on when it arrives:

- **When it starts the game,** it is the start's launch, exactly as
  `-c FILE`: the intro is skipped, the launch's content chooses what the
  game plays, and the battle room opens on the file's map, rules and
  players. A file the game cannot use ends the game before a window opens,
  with status 2 and a message that names the file and the field.
- **While the game shows the main menu,** the game goes to that launch's
  battle room. From the single-player menu it goes back to the main menu
  first. A launch's mutators never keep it from opening, because they apply
  per match rather than choosing the content the game has mounted. Its list
  replaces the running game's list for its battle room's games. A mutator
  that is not installed, or whose version or options do not match, is still
  refused, and the file is not opened.
- **During a match,** while a game is being set up (a skirmish, a campaign
  mission, the multiplayer screens), or on any other screen, the game opens
  nothing and says so: in the match's message log, or with a notice. A
  launch is not opened while another launch is under way either.
- **While the game runs,** a launch whose `content` names a mod, base game
  or expansions other than those the game plays is not opened; the notice
  says to quit the game and open the file again, which then starts it with
  that content. A file the battle room cannot use is not opened, and the
  notice names the file and the field.

The `status` group of a launch file opened in the game has no effect: the
status stream is set up from the command line, before the file arrives.

On Windows and Linux, opening a launch file while the game runs starts a
second copy of the game with `-c FILE`, which starts as any second copy
does. On macOS the system hands the file to the copy that runs.

## Listing what is installed

`--list-content --json` prints the installed maps, mods and expansions as
one JSON object and exits with status 0, without opening a window. The maps
are sorted by key, and the mods and expansions by id. The object is one line
of the standard output the game was started with, whatever the log
settings. With `--log-dir`, or when the game keeps its log in its logs
folder, it is the only line there; otherwise lines of the game's log may
come before it, and the object is the line that begins `{`. A listing asks
nothing: when no game folder is known it ends with status 1 and says to
name one with `--game-dir`.

```json
{"maps":[{"shown-name":"Acid Foursome","key":"Acid Foursome","players":4,"size":"13 x 13"}],"mods":[{"id":"ridge","name":"Ridge","folder":"C:\\Users\\Ann\\OneDrive\\Documents\\Open Annihilation\\Mods\\ridge"}],"expansions":[{"id":"core-contingency","name":"Core Contingency"}],"user-folder":"C:\\Users\\Ann\\OneDrive\\Documents\\Open Annihilation"}
```

A map's `shown-name` is the name players see, `key` the name a launch file
uses, `players` how many it is for and `size` its width and height. A mod
or expansion has its `id` and the `name` players see, and a mod its
`folder`, the whole path of the folder that holds its `oamod.yaml`.
`user-folder` is your Open Annihilation folder, which holds `Mods`, or
null when no folder can be worked out.

A launcher that reads a mod's files reads them from its `folder`, or
from `Mods` in `user-folder`, rather than looking in a Documents folder
itself. Your folder is in the Documents folder the system names, which
Windows and OneDrive may move to another place, such as
`OneDrive\Documents`, and you may have moved it
([Windows](installation/windows.md#where-it-keeps-its-files)). Settings ›
System › **Your files** shows where it is.

`--list-content` without `--json`, or `--json` without `--list-content`,
is refused.

## The 3.1c command line

Open Annihilation takes the command line of Total Annihilation 3.1c, so a
launcher or a shortcut written for 3.1c starts this game the same way. This
section says what each of 3.1c's switches does here, how the file `-c` names
is read, and where this game differs from 3.1c on purpose.

### How the switches are read

The words that do not begin `--` are read as 3.1c reads its command line:

- Each argument the system passes is one word, spaces and all. The shell,
  or Windows' own rules for a command line, has already split the line and
  honoured its quotes, so `-c "/Users/me/Launch Files/host.oalaunch"` names
  one file, and so does `-c"C:\Launch Files\host.ini"`. This differs from
  3.1c, which split its whole line again at spaces and tabs, quotes and
  all, so a quoted name with a space in it was two words there and no
  launcher written for 3.1c relied on it.
- A switch is `-` or `/` and its letter, in either case: `-c`, `-C` and `/c`
  are one switch.
- A switch that takes a value reads the text right after its letter, or,
  when there is none, the next word. That word is then used up: it is never
  read as a switch or a language, even when the switch cannot use it.
- The words are read from left to right, so a later switch replaces what an
  earlier one set.
- A word that does not begin with `-` or `/` names the language. The last
  one counts, and its first 63 characters are kept.
- A letter that is not a switch, a lone `-` or `/`, and a digit are ignored.
- No switch is refused, and no value of the `-c` file. The game ends with
  status 2 and a line that names the file and the key only when it cannot
  use the launch: a launch file it cannot read, or that is neither kind, a
  map that is not installed, or a base game, expansion or mod this player
  does not have. An `.oalaunch` file's values are checked as
  [Launch files](#launch-files) says. A line of game switches of 4096
  characters or more, counting one space between each word and the next,
  is refused too.

The options that begin `--` are this game's own. They are taken out first,
wherever they stand, and they win over a launch file and over the switches,
whatever their order. `-h` with nothing after it shows the help, as `--help`
does; with a word after it, it is the switch below.

A switch that does nothing here, or less than in 3.1c, is named in the log
as the game starts, one line each: `-f`, `-l`, `-w`, `-y`, the developer
switches, a `-b` that does nothing, a `-c` with no file, and `-h`, `-n` and
`-b` that a later `-c` cleared.

| Switch | What it does here |
|---|---|
| `-b WORD` | Sets one of the battle room's options for the launch: `lock` locks the options; `deathplays`, `deathends` and `deathmatch` choose what a commander's death does; `truelos`, `circlos` and `permlos` the line of sight; `mapping` starts the map mapped; `fixedloc` uses fixed start positions; `cheating` allows the cheat codes; and `watching` allows watchers. The word is in any case, attached (`-bdeathends`) or the next word. It applies to the launch `-c`, `--launch`, `--host` or `--join` starts, as the file's key would, and an option such as `--cheats` replaces it. Without a launch, or with a word that names no option, it does nothing. |
| `-c FILE` | Skips the intro and clears the launch, then reads FILE: a launcher's settings file, read as 3.1c reads it ([below](#the--c-file)), or an `.oalaunch` file. `-c -` reads it from standard input. The next word is the file whatever it begins with. With no word after it, `-c` only skips the intro, and no launch starts. |
| `-d`, `-df` | `-d` runs the game in a window, where the intro does not play, and `-df` full screen, for this run only: neither is remembered. Another letter after `d` counts as `-d`. |
| `-e PERCENT` | Drops that percentage of this machine's outgoing network frames at random, to test a poor connection: 0 to 100. Anything else, or a value that begins with `-`, is 0. |
| `-f` | Nothing. |
| `-h NAME` | Marks this machine as the host and names the game; its first 16 characters are kept. A next word that begins with `-` is used up and sets nothing. |
| `-l` | Nothing, as in 3.1c. |
| `-n TYPE[:ADDRESS]` | Skips the intro, and the main menu goes straight to the multiplayer screens on the transport it names: `1` TCP/IP, with the address to connect to after a colon (`-n1:192.0.2.10`), whose games the game list then shows for the player to choose, or, with no address, the screens ask for one; `2` IPX, `3` a modem and `4` a serial cable, which this game does not have, so the screens open on the provider list. Another number only skips the intro. |
| `-p RATE` | The network send rate in packets per second: 1 counts as 2 and above 30 as 30, 0 is 5 a second, and below 0, or a value that begins with `-`, turns paced sending off. A launch file's `pfs` replaces it. |
| `-r TEXT` | Says, on standard output, that this game needs no DirectPlay registration, and ends with status 0 without opening a window. TEXT is the rest of the line. |
| `-s` | No sound. |
| `-t SECONDS` | The network timeout: a player silent for longer brings up the timeout window. 30 to 300; anything else is 30. |
| `-w` | Turns the sound off, as `-s` does. |
| `-y` | Skips the intro. |
| `-memfussy` and the other developer switches | Nothing. The others are `-memnofussy`, `-memfrontalign`, `-gonzo`, `-memset`, `-memnoset`, `-fpufussy`, `-fpunofussy`, `-dprinton`, `-dprintoff`, `-dprintfile`, `-memorystatus`, `-performancestatus`, `-disableimagehlp`, `-enableimagehlp`, `-disableimagehlplines`, `-enableimagehlplines`, `-debughelper`, `-debughelperold`, `-saveresources` and `-assertmethod`. A word that begins with one of them is skipped whole. |
| `LANGUAGE` | A word that is not a switch names the language, as above. |

### The `-c` file

Launchers written for 3.1c write a settings file and pass it with `-c`: a
`[TotalA]` section of `key=value` lines. This game reads it as 3.1c reads it:

- A name with no `\`, `/` or `:` in it is looked for in the current folder,
  then in the game folder: the one `--game-dir` names, or else the one this
  game remembers from its last start. Any other name is used as written. The
  log says when the file came from the game folder.
- Only the first `[TotalA]` section is read, its name in any case. The keys
  are read in any case, the first copy of a key counts, and a key the file
  leaves out takes its default.
- Spaces around a value are dropped, and so are quotes around it. A text is
  cut to fit its field. A number is the whole number the value begins with,
  so `12abc` is 12 and `abc` is 0; an empty value is the key's default.
- No value is refused: each row of the table says what an odd one does.
  Lines that are not `key=value`, other sections, and keys 3.1c does not
  read are skipped, and the log names each key that is not read, once.
  `platformkey` is this game's own and is read; 3.1c skips it.

`connect`, `creator` and `address` decide how the game starts, as in 3.1c.
With TCP/IP and an address, the game is hosted at once when `creator` is not
0, and the game at the address is joined at once when it is. With TCP/IP and
no address, the multiplayer screens ask for the address; with another
transport they open on the provider list; with none, the main menu waits for
the player. When the file names none of the three, the usual case for a
launcher's file, the game hosts over TCP/IP at once: that rule is this
game's own, so that those launchers start a game. `--join ADDRESS` beside such a file joins that
address instead.

`-c` clears the launch before it reads the file, as 3.1c does, so `-h`, `-n`
and `-b` written before `-c` are lost, and the log says so. Written after
`-c`, they replace the file's game name and host flag (`-h`), transport and
address (`-n`), and battle room options (`-b`); `connect`, `creator` and
`address` then decide with those. `pfs` replaces `-p` wherever it stands.
The options that begin `--` replace the file's values whatever their order.

The launch stays active for the whole run, and every battle room applies the
file's options as it opens.

<!-- netgame-launch-help checks that this table is the table of the keys of
the -c file in src/totala/app/netgame/launch_file.cpp, word for word. -->

| Key | Field | What the game does with it |
|---|---|---|
| `connect` | none | The transport: `tcpip`, `internet` or `1` is TCP/IP; `ipx`, `novell` or `2`, `modem` or `3`, and `serial` or `4` name ones this game does not have, and the provider list opens. A word of three letters or more counts when it and one of these begin alike, so `tcp` is TCP/IP. `0`, the default, leaves the transport to the menus. |
| `creator` | `game.role` | Any whole number but 0 hosts, and 0 joins. With TCP/IP and an `address` the game is hosted or joined at once; otherwise the multiplayer screens ask. |
| `registeredonly` | none | Read and not used. |
| `playerlimit` | `game.player-limit` | How many players the game takes, from 2 through 10; above 10 counts as 10, and 1 or less leaves the game's own. 6 when the key is absent. |
| `timelimit` | `rules.time-limit` | Passed on with the score report; it does not end the game. Below 0 counts as 0. |
| `pfs` | none | The network send rate in packets per second, in place of `-p`: below 0 turns paced sending off, 1 counts as 2, above 30 counts as 30, and 0 leaves the rate alone. |
| `provider` | `game.launcher-name` | The launcher's name, its first 15 characters kept. The battle room shows it in place of Previous Menu when it has at most 11. |
| `session` | `game.name` | The game's name, its first 16 characters kept. |
| `mission` | `map` | The map the host plays, by the name the list shows or its key, its first 63 characters kept. A map that is not installed ends the start. |
| `password` | `game.password` | The game's password, its first 10 characters kept. |
| `player` | `player.name` | The player's name, its first 16 characters kept. Empty leaves the player's own name. |
| `address` | `game.address` | The TCP/IP address, its first 63 characters kept. With TCP/IP, a host creates its game at once and a player who joins joins the game there. |
| `lockOptions` | `rules.lock-options` | Any whole number but 0 locks the battle room's options, and 0 unlocks them. |
| `maxunits` | `rules.unit-limit` | The most units each player may have; 0 leaves the battle room's own. Below 20 counts as 20, and above 6553 as 6553. |
| `energy` | `rules.energy` | Starting energy; 0 leaves the battle room's own 1000. Above 10000 counts as 10000, and below 0 as 0. |
| `metal` | `rules.metal` | Starting metal; 0 leaves the battle room's own 1000. Above 10000 counts as 10000, and below 0 as 0. |
| `deathopt` | `rules.commander-death` | `1` the game continues, `2` the player's game ends, `3` deathmatch; any other number leaves the battle room's choice. |
| `los` | `rules.line-of-sight` | `1` true line of sight, `2` circular, `3` permanent; any other number leaves the battle room's choice. |
| `cheats` | `rules.cheats` | `2` allows the cheat codes, any other number but 0 disallows them, and 0 leaves the battle room's choice. |
| `location` | `rules.start-positions` | `1` fixed start positions, any other number but 0 random, and 0 leaves the battle room's choice. |
| `mapmode` | `rules.mapping` | `1` starts the map unmapped, any other number but 0 mapped, and 0 leaves the battle room's choice. |
| `watching` | `rules.watchers` | `2` allows watchers, any other number but 0 disallows them, and 0 leaves the battle room's choice. |
| `platformkey` | `game.platform-key` | This game's own key, which 3.1c does not read: the launcher's X25519 public key, 64 hexadecimal digits, or `none`. Absent or empty, the recorder's own key is used; any other value counts as `none`, and the log says so. |
| `tournament` | none | Not read: 3.1c never reads it. The game logs it and goes on; a tournament game is `game.tournament` in an `.oalaunch` file. |
| `tournment` | none | Not read: 3.1c never reads it. The game logs it and goes on. |

### Where this game differs from 3.1c

- **The file is always read.** Not every 3.1c reads it: on some installs
  3.1c ignores the file, and `-c` only skips the intro. Launchers expect the
  file read, as the 3.1c that reads it does, so this game reads it whenever
  it is given.
- **A bare name is looked for in the current folder first.** 3.1c looks in
  the game's folder alone.
- **A file that names no connection hosts**, as above. 3.1c leaves the
  choice to its menus.
- **A player who joins joins at once**, as `--join` does. 3.1c shows the
  games at the address and waits for the player to choose one.
- **Some launches are refused.** 3.1c refuses nothing: a file it cannot read
  starts with every key at its default, and a map it does not have leaves
  the battle room on the map it had. This game will not start a game nobody
  chose, so it ends with status 2 when the file cannot be read, when the
  file is neither a settings file nor an `.oalaunch` file (it reads both,
  and cannot tell what such a file meant), when the map is not installed,
  and when the content is not.
- **Values 3.1c mishandles are kept in range.** A `maxunits` below 20 breaks
  3.1c's unit slider and is 20 here; an `energy` or `metal` below 0 or above
  32767 goes wrong in 3.1c, and is 0 or 10000 here.
- **`-b` works.** 3.1c compares the whole word, `-b` included, with its list
  of words, so no word ever matches and `-b` does nothing. This game gives
  each word the meaning its name says.
- **`-y`, `-r`, `-f` and `-w` do less.** This game has no built-in internet
  lobby for `-y` to open, needs no DirectPlay registration for `-r` to make,
  reads no disc for `-f` to find, and has no second sound player for `-w` to
  use. `-r` ends with status 0, where 3.1c ends with 1.
- **The launcher's name** (`provider`) replaces Previous Menu for every
  launch. 3.1c shows it only when a lobby program started the game.
- **The window.** Without `-d` or `-df`, a player's run opens full screen on
  Windows and in a window on macOS and Linux. 3.1c always starts full screen.
- **A name with a space in it is one word.** Each argument is one word
  here, so a launch file in a folder whose name has a space works with
  `-c`; 3.1c splits its line at every space, quotes and all.
- **Long lines.** A line of game switches of 4096 characters or more is
  refused; 3.1c reads any length.

## Exit statuses and refusals

| Status | When |
|---|---|
| 0 | The player left the game. `--version`, `--help`, `-r`, `--list-content --json` and a `--print-profile` of a usable profile end with 0 too, and so does a check that passed. With `--quit-after-game`, the game ended. |
| 1 | An option or a value was refused, an error stopped the game, such as game data it cannot read, or a check failed. A `--print-profile` of a profile with errors ends with 1. |
| 2 | A launch the game cannot use: a launch file it cannot read, or that is neither kind; a field or an option out of range, or one that needs another; a map, a base game, an expansion, a mod or a mutator that is not installed, or a mutator option it lacks or a value outside that option's choices, or a mutator list the manifests refuse. |
| 3 | The game ran out of memory, and said so in a box and in `ErrorLog.txt` beside the program. With `--quit-after-game`, the player left the game or lost the connection. |
| 77 | A check that cannot run on this machine. |

A refusal is one line that begins `open-annihilation: `, on standard error,
and in the log when there is one. A game started with no terminal, from
the desktop, shows it in a box instead. A launch's refusal names where the
value came from, the file and its field or key, or the option, then why:

```text
open-annihilation: unknown option: --nope
open-annihilation: --metal: 20000 is above 10000
open-annihilation: --metal needs --host or --join
open-annihilation: -c and --launch cannot both be given
open-annihilation: host.oalaunch: rules.metal: 250000 is above 10000
open-annihilation: host.oalaunch: map: "Acid Foursum" is not an installed map
open-annihilation: launcher.ini: mission: "Acid Foursum" is not an installed map
open-annihilation: nothere.oalaunch: the file: cannot be read from the current folder or the game folder
```

A launch the game cannot use ends it before a window opens: a value
refused on the command line or in the launch file, and a map, base game,
expansion or mod that is not installed. A launch file opened with the game
is checked the same way. Only where the game must first ask where Total
Annihilation is, or show its first setup, does that window come before
the check. The password is never part of a refusal, and never written to
the log.

With `--status-stdout` the status lines own standard output; the refusal
goes to the log, and `--log-dir` names where that is. A launch refused
once the status lines have begun ends them with `exit`, its reason
`refused` and its code 2 ([what a game reports](multiplayer/status.md)).

## Battle performance reports

`--battle-benchmark REPORT.json` runs a simulation-only skirmish and writes
a versioned JSON report. It sets headless operation and a fixed seed unless
`--seed N` supplies another. It never draws measured frames, so the result
is simulation throughput, not an FPS claim. Renderer selection remains an
independent graphics setting.

| Option | Meaning | Default |
|---|---|---|
| `--benchmark-units N` | Initial units per side, including one commander | 128 |
| `--benchmark-scenario idle\|march\|group-march\|combat\|stage` | Hold fire, independent cross-map moves, shared destination patches, explicit attacks, or a staged battle ([below](#staged-battles)) | combat |
| `--benchmark-map NAME` | An installed map with two start positions | Coast To Coast |
| `--stage FILE` | The staged battle's stage; only with the `stage` scenario | |
| `--benchmark-crossing NAME=X0,Z0,X1,Z1` | A measure line of the staged battle, at most eight | |
| `--benchmark-warmup N` | Unmeasured simulation ticks | 30 |
| `--enhanced-revision N` | Plays this benchmark at revision N. Requires Enhanced Mode On. | the highest revision |
| `--enhanced-features LIST` | Plays this benchmark with a feature list, absolute or `+` and `-` against the revision. Requires Enhanced Mode On. | the revision's features |
| `--match-ticks N` | Successful measured ticks required | 300 |
| `--seed N` | Match random seed | the engine's fixed seed |
| `--enhanced-mode[=on\|off]` | Enhanced rules for this run; a bare flag means on | stored choice |
| `--no-enhanced-mode` | Enhanced rules off for this run | |

For example, from the source tree:

```sh
./run.sh --game-dir "/path/to/Total Annihilation" \
  --battle-benchmark /tmp/oa-battle.json --benchmark-units 500 \
  --benchmark-scenario march --benchmark-warmup 60 --match-ticks 600 \
  --seed 7 --enhanced-mode
```

The harness uses two scripted armies without computer-player decisions.
Their added units are ARMPW and CORAK, so a mod without those types is
refused. Placement visits a fixed grid inside the playable map, skipping
blocked terrain and occupied footprints. A map without enough clear space
is refused instead of placing units outside it. The current maximum is
6,553 units per side with Enhanced Mode Off, or 10,000 per side with it On.

The report records the engine version, map, scenario, seed, requested and
actual populations, match unit limit, Enhanced Mode revision and feature
names, simulation hash, final world digest, successful warmup and measured
tick counts, and
minimum, mean, p50, p95, p99 and maximum tick time in nanoseconds. Percentiles
use the nearest-rank method. Warmup and setup costs are excluded.

`tick_ns` continues to measure elapsed wall time. `tick_thread_cpu_ns`
measures CPU consumed by the benchmark's calling thread over the same
successful measured steps, using `GetThreadTimes` on Windows or
`CLOCK_THREAD_CPUTIME_ID` where supported. Wall time includes delays when
the thread is not running; thread CPU excludes those delays and work on
other threads. Both intervals include clock-reading overhead, and coarse
clock resolution can produce zero CPU samples.

Every timing dictionary also records cumulative nanoseconds in `total`
and a count in `over_budget` of samples strictly greater than
`tick_budget_ns` (33,333,333 nanoseconds). A cumulative sum that exceeds an
unsigned 64-bit value is held at that maximum and marked
`total_saturated: true`. Existing maxima and percentiles retain their
meaning, including in the per-phase dictionaries.

`thread_cpu_available`, `thread_cpu_clock` and `thread_cpu_status` state
whether CPU timing was collected. Unsupported clocks or failed reads give
`tick_thread_cpu_ns: null`, with status `unsupported` or `read_failed`;
neither wall time nor process CPU is substituted. A failed CPU read discards
partial CPU statistics while preserving wall timing. These additive fields
keep report schema version 1. They distinguish simulation-thread CPU costs
from elapsed time; a gap can include preemption, waiting or I/O. They make
no claim about unit flow or drawn FPS.

A run that starts atomically replaces its report with an incomplete result.
Only a fully completed measurement marks `completed` true. A failed setup
or tick records the error and returns failure; an unsupported command line
is refused before a run starts. Timing numbers from incomplete reports are
not successful benchmark results.

The legacy `--benchmark FRAMES` measures drawn scenes separately and stops
with failure when a simulation tick fails.

Activity telemetry is sampled after every successful warmup and measured
tick, outside the timed simulation step. `moved_unit_ticks` counts live units
whose position changed since the preceding sample; `damaged_unit_ticks`
counts units whose health fell or which died; `projectile_high_water` is the
largest live projectile count observed at those samples. Projectiles born
and retired within one tick can fall between samples.

`group-march` assigns distinct, terrain-valid terminal footprints in patches
of 512 by 512 map pixels in the opposing half-map. The commander uses its
own movement class and footprint. Arrival sites are checked before the
additional armies are placed, so a moving opponent is not mistaken for a
static obstacle. This is an opposing-flow workload; the installed map is
not claimed to have a choke point.

For an A/B comparison, repeat the same command with each feature set:

```sh
./run.sh --game-dir "/path/to/Total Annihilation" --enhanced-mode \
  --battle-benchmark /tmp/oa-group.json --enhanced-revision 1 \
  --enhanced-features -route_corner_advance \
  --benchmark-scenario group-march --benchmark-map "Core Prime Industrial Area" \
  --benchmark-units 1000 --benchmark-warmup 30 --match-ticks 600 --seed 7
```

`goal_progress` contains one entry per army when `goal_metrics_available`
is true. It records unique units that moved or improved their best
Manhattan goal distance by at least one map cell, units currently within
the arrival tolerance, live units, stationary goal-unit ticks and the
longest stationary run. Initial and final goal distances are summed in
whole pixels. Near, middle and far thirds of initial trip distance expose
progress and arrivals across the army. Stationary samples do not identify
the cause as a collision, and detours need not improve distance every tick.

Shared-route requests, hits, built fields and cells, waits and invalidations
are cumulative over setup, warmup and measured ticks; `routing_metrics_scope`
states that scope. Local-flow counters separately record bounded probes,
moving blockers, accepted steering adjustments, yielding, final occupancy
vetoes and deferred replans. `simulation_phase_ns` summarizes the contribution
of each instrumented phase over measured ticks only. Phase percentiles do
not add up to the total tick percentile.

`activity_observed` is true for idle runs, requires movement for march runs
(including group-march), and requires an observed projectile or damage for
combat runs. A completed
report means that all requested simulation samples ran; a short sample or
an unreachable route can still have `activity_observed` false. Check this
field and the populations before treating a run as a movement or combat
performance result. Combat allows attrition, so its ending population can
be lower than its starting population.

The workload pins session visibility, commander rules, fixed start locations
and starting resources instead of inheriting remembered skirmish choices.
The player's setup choices are restored when the run ends.

### Staged battles

`--benchmark-scenario stage --stage FILE` measures a battle the preferences
and a stage file set up, with computer players. It starts the skirmish the
preferences choose (its map, players, sides, computer players and unit
limit), as a headless `--stage` run does, plays the stage file's lines
([the stage's lines](../src/totala/app/README.md)) and then measures every tick as
the other scenarios do. `--benchmark-units` and `--benchmark-map` are
refused: the stage places the armies and the preferences choose the map.
The report's `map` is the map played and `requested_units_per_side` is 0.

```sh
./run.sh --game-dir "/path/to/Total Annihilation" --skip-intro --mute \
  --preferences-file battle.conf --enhanced-mode --enhanced-revision 1 \
  --battle-benchmark /tmp/oa-staged.json --benchmark-scenario stage \
  --stage battle.stage --benchmark-crossing middle=5120,0,5120,10367 \
  --benchmark-warmup 0 --match-ticks 9000 --seed 7
```

The report's `staged_battle` object (null for the other scenarios) follows,
outside the timed step, every unit live when the stage has run:

| Field | Meaning |
|---|---|
| `stage`, `window_ticks`, `lines` | The stage file, the final measured ticks the stationary counts cover (300), and each measure line with its two ends in map pixels. |
| `players[].tracked_units`, `live_tracked_units` | The player's units when the stage ended, and how many of them are still alive. |
| `births`, `deaths` | The player's units that appeared or died during the run, units born in it included. |
| `goal_units`, `mean_progress_pixels`, `advanced_units` | Units whose first order when the stage ended was a move or a patrol; the mean of each one's straight-line distance to that point at the start less the distance at the end (a dead unit counts where it was last alive); and how many gained 16 pixels or more. |
| `window_live_unit_ticks`, `window_stationary_unit_ticks`, `stationary_throughout` | Over the final 300 measured ticks, the tracked units' live ticks, the ticks among them in which a unit's exact position did not change, and the units alive through all of them that never moved. |
| `crossers` | One count a measure line: tracked units whose step crossed the line and ended on the side opposite where the unit started. Each unit counts once a line. |
| `strike_targets` | Every 30 measured ticks, the player's units whose first order is an attack on a unit: `samples` with at least one, `attackers` and `distinct_targets` summed over them, and `largest_share`, the share of attackers on the commonest target, summed. |
| `computer` | A computer player controls the player. |
| `ownership_audit` | Before the first measured tick, every 150 ticks and after the last: each live, finished, unattached mobile unit's footprint cells must name it on its layer. `ownership_errors` counts cells that name another unit, `units_with_errors` the units with one, `overlap_cells` cells inside two ground units' footprints, `outside_units` footprints past a map edge (not checked), and `first_error_tick` the first audit that found one. |

A measure line changes nothing in the battle. The tracking, samples and
audits run outside the timed step and change no game state: a staged
battle's `--trace-digest` stream is the one a headless `--stage` run of the
same preferences, stage, seed and rules writes.
