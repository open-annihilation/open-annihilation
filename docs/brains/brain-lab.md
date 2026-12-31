# Brain Lab

Brain Lab is the workbench for writing a brain. It plays a skirmish in
which every seat is a computer player, a brain or the built-in computer
player, and you watch: the whole map, every seat's economy and Lua
budget, every line a brain prints, every order it gives and every order
the engine refused, any unit's queues, weapons and script, and the shapes
a brain draws over the battlefield. You can pause the match where your
brain asks, edit its code, reload it between two ticks, and play the match
again to any tick it has passed.

It plays in both games: Total Annihilation, and Total Annihilation:
Kingdoms, where the setup, the panels, the editor, the keys and the loop
are the same. What Kingdoms shows of its own, and the few things it does
otherwise, are [In Kingdoms](#10-in-kingdoms), with Classic Kingdoms as
its worked example.

Brain Lab runs only on your own machine. Nothing in it reaches another
player, and what you watch never changes how the match plays. The format
of a brain is [the OABrain standard](oabrain-standard.md), and how to
write one is [Writing a brain](authoring.md). Choosing a brain for a seat
in an ordinary game is [Playing with brains](../playing-with-brains.md).

![Brain Lab at 1920 by 1080, paused at tick 3397: the seat bar across the top lists Steady Commander, Classic and the built-in player with their metal, energy, units, army, orders, refused orders, instructions, bank and Lua memory; Steady Commander's drawing, an amber circle and labels, lies round its base; the clock strip, the console and the timeline fill the bottom.](../images/brain-lab/match.png)

## Contents

- [1. Getting started](#1-getting-started)
- [2. Watching a match](#2-watching-a-match)
- [3. The panels](#3-the-panels)
- [4. The edit, run and debug loop](#4-the-edit-run-and-debug-loop)
- [5. Keys](#5-keys)
- [6. Headless work](#6-headless-work)
- [7. Packaging and publishing](#7-packaging-and-publishing)
- [8. Troubleshooting](#8-troubleshooting)
- [9. What Brain Lab does not do](#9-what-brain-lab-does-not-do)
- [10. In Kingdoms](#10-in-kingdoms)

## 1. Getting started

### A brain folder

A brain is a folder that holds `oabrain.yaml`, the manifest, and
`brain.lua`, the script the manifest's `entry` names (`brain.lua` when
it names none). Further Lua files go under `lua/`, data tables under
`data/`, and a learned network under `nets/`
([2.1 Folder layout](oabrain-standard.md#21-folder-layout)). This is the
smallest manifest the standard allows:

```yaml
oabrain: 1
id: first-brain
name: First Brain
version: "0.1"
author:
  name: You
description: "My first brain."
tags: [teaching]
works-with: ["*"]
levels:
  - id: normal
    name: Normal
    difficulty: medium
```

The id is lower-case kebab-case, and the folder's name should be the
same. The version is quoted, and so is `"*"`, which says the brain plays
any mod and the base game alone. Every key is
[3. The manifest](oabrain-standard.md#3-the-manifest).

`brain.lua` returns a table of hooks. This one says hello as it starts,
rings its commander and labels it with the tick, and pauses Brain Lab
once, ten seconds in:

```lua
local hooks = {}

local function commander()
    local found = nil
    me:each_unit(function(unit)
        if found == nil and unit.type ~= nil and unit.type.commander == true then
            found = unit
        end
    end)
    return found
end

function hooks.start(game, me, saved)
    print("hello from seat " .. me.player)
end

function hooks.onTick(tick)
    local boss = commander()
    if boss ~= nil then
        brain.debug.circle({ x = boss.x, z = boss.z }, 120)
        brain.debug.mark(boss, "tick " .. tick)
    end
    if tick == 300 then
        brain.debug.pause("ten seconds in: " .. me:unit_count() .. " units")
    end
end

return hooks
```

Name the hooks table something other than `brain`, the global that holds
the brain's own calls. A match runs 30 ticks a second, so tick 300 is ten
seconds in. Outside Brain Lab the `brain.debug` calls draw nothing and
pause nothing, and cost the same, so this brain plays the same in any
game. `oa-tool brain check` loads the folder against your game before you
seat it ([Pack and check](#pack-and-check) says where `oa-tool` is):

```sh
oa-tool brain check first-brain --game-dir "$OA_GAME_DIR"
```

```text
brain: first-brain 0.1 level normal
game: totala
mod: none
load: ok, 0 instructions
fits: none, 0 instructions
start: ok, 1 instructions
lua: 1210420 bytes
networks: 0 bytes
result: ok
```

`fits: none` says the brain has no `fits` hook, which is allowed. A
mistake in the manifest or the Lua is named here with its file and line.
[1. A first brain](authoring.md#1-a-first-brain) walks a fuller brain,
Steady Commander, from an empty folder to a played match.

### Two ways in

A Brain Lab seat plays a brain in one of two ways.

- **An installed brain**, one in the `Brains` folder of your Open
  Annihilation folder, as `Brains/<id>`
  ([where that folder is](../installation/macos.md#where-it-keeps-its-files)).
  The Library's **Get** puts a brain there, and so does opening a
  `.oabrain` file with the game. You can also copy your folder there
  yourself, named after its id. Library › **Brains** lists it, and
  **Open in Brain Lab** opens the setup with it in seat 1. Brain Lab
  never edits an installed brain: the editor works on a copy in
  `Brains/Workbench/<id>` ([Workbench copies](#workbench-copies)).
- **A folder anywhere**, such as a checkout of your own repository,
  named in a setup file and started with `--brain-lab`
  ([A setup file](#a-setup-file)). The editor edits that folder where it
  is, and Brain Lab watches it for changes. This is the usual way to work
  on a brain you keep under version control.

![The Library's Brains tab at 1920 by 1080: the built-in computer player, Classic and Steady Commander listed, and Steady Commander's details with Use by default, Open in Brain Lab, Check with this mod, Uninstall and Open folder.](../images/brain-lab/library-open-in-brain-lab.png)

**Open in Brain Lab** is on every brain in the Library's Brains tab, the
built-in computer player included, and is off during a game.

### The setup

The setup's header reads **Brain Lab** and "Every seat is a computer
player". It opens on the skirmish's map with two seats, the brain it was
opened from in seat 1 and the built-in player at Hard in seat 2, on the
game's first side and its second, with no teams. Until the game quits,
**Open in Brain Lab** opens again on the setup you left, or the one the
last Brain Lab match played, with seat 1 set to the brain it was opened
from.

![The Brain Lab setup over the Library at 1920 by 1080: three seats, Steady Commander at Easy, Classic at Medium and the built-in player at Hard, each with its side and No team; the pointer on seat 2, whose start position is marked large in red on the map's preview; Canal Crossing, 8 players, 17 x 18; Choose map…, Cancel and Start.](../images/brain-lab/setup.png)

**The map** is at the right: its preview, its name, the most players it
takes and its size. **Choose map…**, a press on the preview, the find key
(`Cmd+F` on a Mac, `Ctrl+F` elsewhere, or `/`) or a controller's Y opens
the [map browser](../maps/README.md#the-map-browser) over the setup,
headed "Brain Lab · No Mod", or "Brain Lab · playing" and the mod.
**Select** brings the chosen map back. A map a registry offers and you do
not have is **Download and select**: its pack downloads as the Library's
**Get** does, and the map comes back once it is installed. **Cancel**
leaves the map as it was.

The preview marks every start position of the map faintly, and the line
under the map's name says how many there are: "8 start positions. Point
at a seat to see where it starts." With fixed start positions (the
skirmish's **Location** set to fixed), seat 1 starts at the map's first
start position, seat 2 at its second, and so on, and each position a
seat plays is marked in that seat's colour. Pointing at a seat's row, or
moving the keyboard or controller focus to it, marks its own position
larger, with a light ring, and the line says "Seat 2 starts at position
2." With random start positions the line says "Random start positions:
each seat starts at one of these 8.", and a pointed seat rings every
position in its colour, since the match deals them out as it starts. A
seat past the most players the map takes, or with no start position on
it, has its number in amber, and pointing at it says why.

**The seats.** **-** and **+** set from 2 to 10 seats; a seat added is
the built-in player at Hard, on the first side or the second in turn.
Each row has the seat's player, its side and its team:

- **The player** opens the brain picker: the built-in computer player at
  Easy, Medium or Hard, or a brain with its own levels and options.
  "Use for every computer seat" puts the choice on every seat. The row
  names the player and its level, such as "Classic · Medium"; the options
  are not shown there.
- **The side** steps through the game's sides.
- **The team** steps through **No team** and **Team 1** to **Team 5**.
  Seats on one team play together. A seat with no team plays for itself.

![The brain picker over the setup at 1920 by 1080, titled Computer player, Seat 1 · No Mod: Steady Commander chosen at Hard, its option How soon to attack set to Soon, Works with Any mod, and Use for every computer seat off.](../images/brain-lab/picker.png)

**Start** is off while the map has too few start positions for the seats
("This map has start positions for 4 players."), while every seat is on
one team ("Every seat is on one team. Put them on two teams or more."),
or while no skirmish map is installed. The line above it says which.
Otherwise the line reads "In the match, Tab and Shift+Tab show each
seat's view, and Q the whole map." **Start** closes the setup and the
Library and starts the match. **Cancel**, the close mark, Escape and a
controller's B leave the setup as it is.

The setup screen has no seed, time limit or end rule. A match started
there takes `--seed` when the game was started with it, and otherwise a
seed from the clock. A setup file names all three.

### A setup file

`--brain-lab SETUP` starts the match a setup file describes. In a window
it starts once the main menu shows; with `--headless-check` it plays
without a window and prints a report
([A match without a window](#a-match-without-a-window)). The file is YAML,
or JSON, of at most 64 KiB:

```yaml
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

```sh
open-annihilation --skip-intro --mute --brain-lab lab.yaml
```

A seat's `brain` is `builtin`, an installed brain's id, or a folder: a
text that holds `/` or `\`, or starts with `.`. A folder that is not
absolute is read from the setup file's folder. `level` is a level id;
left out, the built-in player plays `hard` and a brain its first level.
`side` is 0 for the game's first side (Arm), 1 for its second (Core) and
so on. `team` is `none` or 1 to 5. `options` gives a brain's options,
each id with its value. `seed`, `time-limit` (the tick the match stops
at) and `end` (`last-standing` or `first-defeat`) are the match's own.
Every key, and what the file refuses, is
[the command line](../command-line.md#--brain-lab).

After a match started from a setup file, the setup screen shows that
setup. A seat that plays a folder is named there by the folder's last
part, or by the name of the installed brain with that id, and keeps its
folder until you choose its player again in the picker, which seats an
installed brain. Seat 1 takes the brain the setup was opened from.

## 2. Watching a match

You watch a Brain Lab match as a watcher of a ten-player replay does: the
whole map is shown and every unit is a radar contact. Nothing you click or
press selects a seat's unit or gives it an order.

- **A seat's view.** A click on a seat's row in the seat bar shows that
  seat's view: its sight, its resources in the game's top bar, and the
  watcher's radar. **Tab** steps to the next seat's view and then back to
  the whole map, **Shift+Tab** steps back, and **Q** or **Whole map**, at
  the top of the seat bar, shows the whole map again. When none of the
  seat's units is in the part of the picture the panels leave open, its
  view moves the camera onto its commander, in the middle of that part,
  or onto its start position when it has no commander.
- **A view is only what you are shown.** The match keeps the watcher's
  viewpoint and radar whichever view shows, so watching a seat never
  changes how the match plays.
- **A unit.** A click on any seat's unit shows it in the
  [unit inspector](#the-unit-inspector), and a double-click also keeps
  it in the middle of the picture.
- **Speed and pause.** The game's speed keys work as in a skirmish (`+`
  or `=` faster, `-` slower), and so does the game's own **Pause** key.
  The [clock strip](#the-clock-strip) pauses, steps and runs to a tick.
- **Restart**, in the game menu, plays the setup again from tick 0 with
  each brain's code as its folder holds it now. A setup that names a seed,
  or a game started with `--seed`, plays the same seed again; otherwise
  each Restart draws a new one. To play the very match you watched again,
  use [Replay to here](#replay-to-here).
- **Saving.** A Brain Lab match cannot be saved: the game menu offers no
  save. It is recorded as any skirmish is, while
  [recording](../replays.md) is on, and a recording plays the units'
  recorded moves without running any brain.

**The end.** The match ends when one team, or one seat with no team, has
units left, when no seat has units (a draw), when the game's own victory
rule ends it, at a setup file's `time-limit`, or, with `end:
first-defeat`, when the first team or lone seat has none. The
end-of-game screen follows, with no victory or defeat title. The game
prints a line such as
`brain lab: end tick 18342 winner 1,3 reason last-standing` on standard
error; the reasons are `last-standing`, `first-defeat`, `draw`, `time`
and `game-rules`. Your own skirmish setup is as you left it.

## 3. The panels

Three panels lie over the battlefield: the seat bar across the top, and
the dock along the bottom with the clock strip, the console and the
timeline. A fourth, the unit inspector, shows while a unit is inspected,
and a fifth, the editor, while it is open. **F10** hides them all and
shows them again; **G** and opening the editor show them too.

Each panel is a small window drawn as Open Annihilation's own windows
are, in the fonts and colours of Settings and the Library, with the
battlefield showing a little through. In the classic look
([Settings › User Interface › Look](../settings.md#user-interface)) they
draw their text in the game's own fonts.

- **Collapse.** The **−** at the right of a panel's title band collapses
  it to the band alone, and **+** shows it again. The clock strip's
  **−** collapses the dock under it, leaving the clock alone at the
  bottom; a collapsed console or timeline is a short strip at the dock's
  top, and the other takes the width.
- **The dock's height.** The dots at the clock strip's left are the
  dock's handle: drag them up or down to make the dock taller or shorter,
  from 96 points up to three quarters of what the seat bar leaves.
- **The split.** The gap between the console and the timeline is their
  split: drag it to give one more of the dock's width.
- **The inspector.** Drag the inspector's title band, or the dots before
  its title, to move it anywhere over the battlefield, and its bottom
  right corner to resize it. A moved inspector floats, and the dock keeps
  its whole width. Drop it back by the right edge under the seat bar, or
  double-click its title band, to dock it in its column again.
- **Tips.** Resting the pointer on a handle, a **−** or **+**, the
  Instructions column or a shortened text shows a tip: what the handle
  does, or the whole text.

![Panels arranged at 1920 by 1080: the unit inspector moved over the battlefield and made shorter, its Weapons part collapsed; the timeline collapsed to a strip at the dock's right, and the console taking the dock's width.](../images/brain-lab/panels-arranged.png)

How you left the panels (what is collapsed, the dock's height and split,
where the inspector floats and its size, and which of its parts are
collapsed) is kept in your preferences as
`open-annihilation.brain-lab.panels`, and the next Brain Lab match opens
them so. F10's hidden state lasts the run. The game's own messages, such
as "Game Speed +1" or a stopped brain's notice, start under the seat bar
and stop above the dock. The panels step aside while the game menu is
open and in photo mode.

In a small window the clock's buttons and the console's filters go on in
a band under the first, the seat bar's columns narrow before the seats'
names do, the docked inspector stops above the dock, and the editor opens
only where four of its lines fit.

### The seat bar

One row a seat, in the seat's colour: the seat's number and player, then

| Column | What it shows |
| --- | --- |
| **Metal**, **Energy** | Metal and energy stored. |
| **Units** | The seat's units, nanoframes included. |
| **Army** | What the seat's finished units that move cost in metal. A commander alone counts its own cost. |
| **Orders** | Orders the seat gave this tick. |
| **Refused** | Orders the engine refused since the start, in amber once there is one. |
| **Instructions** | The most instructions one tick of the last 30 used, against the 2,000,000 a tick allows, such as `16.4k/2M`. A brain that works in bursts shows its bursts, not the idle tick after one. The ticks of its opening, `fits` and `start` at the start and after a reload, are left out. |
| **Bank** | The instructions the brain's bank holds, in percent of the most it may hold (30 ticks' worth). |
| **Lua memory** | The memory the brain's Lua holds, in KiB or MiB, against its 64 MiB. |

The built-in player has no instructions, bank or memory, and nor has a
brain that has stopped: those cells read `-`, as every cell does before
the seat's first tick. A stopped brain's name turns red and a red mark
ends its row. The row of the seat whose view shows is marked, and
**Whole map** is lit while the whole map shows. What the budgets mean is
[Reading the budget](#reading-the-budget).

### The clock strip

The strip at the top of the dock holds, left to right:

- **Pause** pauses the match, and **Resume**, lit while the match is
  paused, lets it run on.
- **Step** pauses the match and plays one tick.
- **Ignore pauses**, a switch, runs the match past every
  [pause a brain asks for](#pauses-and-ignore-pauses).
- **Run to tick** and **Go**: type a tick and press **Go** or Enter. The
  match pauses and plays on to that tick as fast as it can, at most 600
  ticks or 40 milliseconds of play a frame, then stays paused there. A
  tick the match has already passed is reached by
  [playing the match again](#replay-to-here) from its start. A click in
  the field, or **G**, selects the tick it holds, so the first digit you
  type replaces it; it takes 9 digits, Backspace deletes, and Escape
  leaves it. Pause, Resume, Step and a brain's pause end a run.
- **Editor** opens and closes the [editor](#the-editor), and shows
  pressed while it is open.
- **Reload brain**, lit in the accent while a brain's files have changed,
  [reloads it](#save-and-reload). It is off while nothing has changed.

The line after them reads the tick; "Paused", "Running to tick 600" or
"Replaying to tick 600" while one of those holds; the game's speed,
"Normal speed" or its step from normal such as "Speed +2", with the step
asked for in brackets while the game has not reached it; and, once a
reload has changed the match, "Changed by a reload at tick" and the tick
of the first. The same line says when the editor cannot open, such as
"No seat plays a brain."

### The console

The console shows every seat's lines, newest at the bottom, each with its
tick and its seat's number in the seat's colour.

| Kind | Its lines |
| --- | --- |
| **Prints** | What a brain printed. |
| **Calls** | The hooks a brain was called on, and the timers that ran. |
| **Orders** | The orders each seat gave, a built-in seat's included. |
| **Refused** | The orders the engine refused, with the reasons. |
| **Sections** | The `brain.section` labels a seat entered, and each reload. |
| **Random draws** | The random draws a seat made. |
| **Stops** | A brain's stop, and each turn cut short, with its traceback under it. |
| **Debug** | The shapes a brain drew and the pauses it asked for ([Drawing](#drawing)). |

The kind buttons show and hide each kind; Calls, Random draws and Debug
start hidden. The numbered buttons show and hide each seat, and **All
seats** shows every seat. The filters start so with every match, a
Restart included. The lines other than prints, stops, refusals and
reloads are the seat's [brain log](../command-line.md#--brain-trace-and---brain-record),
the log `--brain-trace` writes.

**Order lines read as words.** Each unit is its number and its type's
unit name, each type its unit name, and each place x, z in map pixels:
`build #1 ARMCOM: ARMMEX @ 7384, 744` for the log's
`build 1 78 483917824 0 48758784`, `move #12 ARMPW -> 1024, 768 queued`,
or `attack #7 ARMFLASH -> #251 CORAK`. The orders and their arguments
keep the names a brain writes them with (`attack_point`, `queued`,
`true`), and a standing order reads such as
`stance #501 CORCOM: move manoeuvre · fire at_will`.

**A refusal line** is `refused` and each reason with how many, in the
words [`brain.order_counts`](oabrain-standard.md#8-what-a-brain-may-do)
gives: `not_own`, `dead`, `not_seen`, `not_buildable`, `over_limit` and
`by_engine`.

**A hook called tick after tick**, as `onTick` is, folds into one line
that counts its calls and moves down with the newest:
`call onTick x38 (4613-4650)`.

**A stop** is the error, then each traceback line indented under it. A
traceback line names the function it was in where Lua knows the name it
was called by (`in field 'think'`, `in local 'raid'`), and otherwise the
line its definition starts on (`in function <brain.lua:250>`), as a hook
the engine called shows. A line too long for the console wraps onto the
rows under it; a line is kept to its first 512 bytes.

The wheel scrolls back three lines a notch, a bar at the right shows where
you are, and a count says how many newer lines are below. Scrolled to the
bottom, the console follows the newest line; changing a filter brings it
back there. Each seat keeps its newest 1,024 lines of each kind.

**A click on a line that names a place in a brain's files**, as a stop
and its traceback do (`lua/build.lua:42:`), opens the editor on that
seat's brain at that line.

### The timeline

The timeline graphs each seat's metal, energy, units and instructions a
tick, from the match's start to now, in the seat's colour; the number at
a graph's right is its top. The instructions graph leaves the built-in
player out, and its top leaves a brain's opening out, so the turns after
it do not lie flat on the floor: the opening's spike is drawn up to the
top. Each seat keeps 1,024 points; a longer match folds two ticks into
one point, keeping the later tick's metal, energy and units and the
larger count of instructions.

The strip above the graphs marks, for the seats the console shows:

| Mark | Colour | Height |
| --- | --- | --- |
| A brain's stop | red | full |
| A reload | green | full |
| A tick with refused orders | amber | two thirds |
| A `brain.section` a seat entered that its turn before did not have | blue | one third |

A stop's tick and a reload's also run down every graph. The newest 2,048
marks are kept, and at most 8 section marks a seat a turn.

A press on the timeline runs the match to a tick: the tick of a mark
within a few points of the press on the marks' strip, and elsewhere the
tick under the press, [played again](#replay-to-here) from the start when
the match has passed it.

What the console and the timeline read leaves the match as it is: the
lines are the brain log `--brain-trace` writes, which changes no result,
and the rest is read from the match after each tick.

### The unit inspector

![The unit inspector at 1920 by 1080, docked at the right under the seat bar: #1 Commander · ARMCOM, owner 1 Steady Commander, health 3000/3000, position 7318, 3, 888 at 140 degrees, stance move hold and fire at_will, flags live, armed, radar contact, active; then Order queue, Path, Weapons with reloads and targets, Orders given with four build orders and their ticks, Script threads and Pieces.](../images/brain-lab/inspector.png)

A click on any seat's unit shows it in the unit inspector; a click on
another unit shows that one, and its **×** closes it. A click on open
ground leaves it open. The inspected unit has the box a selected unit
has. The inspector is a column at the right under the seat bar: where
480 points of dock fit beside it, it runs down to the bottom and the
dock narrows; otherwise it stops above the dock. [Moved](#3-the-panels),
it floats where you put it. The wheel scrolls it, a bar at its right
shows where, and the number at its bottom left counts the rows below. A
value too long for its row ends with an ellipsis; rest the pointer on it
for the whole value.

Its title is the unit's number (its slot, the number the brain log and
the brain API give it), its name and its type. Under the title:

- **Owner**, **Health** (its hit points and the most its type has),
  **Built** while it is a nanoframe, **Position** (x, height and z in map
  pixels, and its heading in degrees), **Stance** (its standing move and
  fire orders, in `unit:stance`'s words) and **Flags**: live, dying,
  structure, armed, air base, not selectable, radar contact (on radar or
  in sight), jammed, cloak on, cloak locked, active, cloaked, build
  stance, busy, yard open, clearing its yard, and carried.

Then each of its other parts, under a header with its count. A click on
a header collapses the part to the header, another shows it again, and
the parts you collapse stay collapsed for every unit you inspect.

- **Order queue**: the orders it carries out, the one it is on first: the
  mission, what it builds and how many, its target unit (such as `#251`)
  and its point; "More orders not shown" when the queue is longer than
  the inspector reads. **Secondary queue** when it has orders there.
- **Path**: the route its navigator holds, a point a row in world x and
  z, or "Searching for a route" while it waits for one.
- **Weapons**: each weapon slot's weapon, its **Reload** (the ticks left
  of the ticks a reload takes), its **Target** (a unit, or a point on the
  ground), and its **Stockpile** while it holds rounds.
- **Orders given**: the last 32 order lines its seat gave it, newest
  first, each with its tick, in the console's words without the unit
  itself, such as `build: ARMMEX @ 7384, 744`. A built-in seat's orders
  are there too. The lines are kept by the unit's slot, and forgotten
  when the slot empties.
- **Script threads**: its unit script's running threads, each with the
  script it is in and what it does: running, sleeping until a tick, or
  waiting for a piece to turn or move or for a script it called. "No
  script" for a unit with none.
- **Pieces**: each of its script's pieces, how far it is moved along x, y
  and z and turned about them in degrees, and whether it is hidden.

The inspector reads the unit when you click it and again at the end of
every tick, so it moves on with the clock: paused, it holds; a step or a
run to a tick moves it on. A unit that dies stays in the inspector as it
was last read, with "Gone at tick" and the tick. Reading the unit leaves
the match as it is: no script runs, no order is given and nothing in the
match changes, and a match played with a unit inspected ends on the same
digest as one played without.

### The editor

![The editor at 1920 by 1080, paused at tick 2497: steady-commander · brain.lua, the files brain.lua and oabrain.yaml at the left, note_finished folded to its first line with an ellipsis and end, Find holding nearest and the word marked on line 134, the pause listed over the lines as brain.lua:129 factory #5 is ready, and the status line Paused at tick 2497 by brain.debug.pause: factory #5 is ready.](../images/brain-lab/editor.png)

**Editor** on the clock strip, or **E**, opens the editor on a seat's
brain: the seat whose view shows, or else the first seat a brain plays.
With no brain seated the clock strip says "No seat plays a brain." The
editor lies between the seat bar and the dock, left of a docked
inspector. Its title is the brain's id and the file shown, with a `*`
after a changed file's name.

- **The files.** The brain's files are listed at the left, each folder's
  part of a path quieter than the name, and the wheel scrolls the list. A
  click on one shows it; the file shown is marked with the accent's bar
  at its left. The list holds up to 512 files, in byte order, leaving out
  links and names that start with `.`. Lua, YAML, Markdown, text, JSON
  and TDF files open, and so do files with no extension; other files are
  listed dimmed and say "{file} is not a text file". A file over 1 MiB, or
  one that is not UTF-8 text, does not open either. The editor opens on
  `brain.lua`, or else the first Lua file.
- **The lines** show with their numbers and in Lua's colours: keywords,
  the names a brain is given (`brain`, `me`, `game` and the libraries),
  strings, numbers and comments, in the colours the key editor gives its
  categories. Each space of a line's indentation is as wide as a figure,
  so indentation lines up, and a tab shows as spaces to the next of every
  four columns. The caret's line is banded, the words Find found are
  marked, and a scroll bar at the right, when the file is longer than the
  editor, shows where the lines shown lie; a press on it goes there.
- **The gutter** left of the numbers holds the fold marks, and the marks
  of the [pauses](#pauses-and-ignore-pauses) that stopped the match.
- **The line under the lines** says what the editor last did, such as
  "Saved brain.lua." or "Editing the Workbench copy of Classic.", or what
  stopped it, and at its right whether the lines have the keys.

**The keys.** The editor opens with the keys left to the match, so **E**
closes it again and **R** reloads. A click in the lines puts the caret
there and gives them the keys. A frame round the lines and a clear caret
show it, and the line under the lines says "Typing: Esc gives the keys
back"; while the keys are the match's it says "Click in the text to
type". Escape gives the keys back, and so does a click on the
battlefield or on the panels outside the editor; a click on Save,
Previous, Next, a fold mark, the scroll bar or a listed pause leaves them
where they were.

While the lines have the keys:

| Keys | What they do |
| --- | --- |
| Typing, Space | Type at the caret. |
| Enter | Breaks the line and keeps its indent. |
| Tab, Shift+Tab | Type spaces to the next of every four columns. |
| Arrows | Move the caret, across line breaks; Up and Down keep the column. |
| Page Up, Page Down | Move by the lines shown, less one. |
| Home, End | Go to the start or the end of the line. |
| `Ctrl+Home`, `Ctrl+End` (`Cmd` on a Mac) | Go to the start or the end of the file. |
| Backspace, Delete | Delete before or after the caret, joining lines at their ends. |
| `Ctrl+V` (`Cmd+V`) | Pastes, taking line breaks, and a tab as four spaces. |
| `Ctrl+F` (`Cmd+F`) | Gives the keys to Find. |
| F3, Shift+F3 | Find the next and the previous match. |
| `Ctrl+S` (`Cmd+S`) | Saves the file shown. |
| Escape | Gives the keys back to the match. |

The other function keys, Alt chords and the other `Ctrl` or `Cmd` chords
stay the match's, so F10 still hides the panels while you type.

**Find.** `Ctrl+F` while the lines have the keys, or a click in **Find**,
gives the keys to the field. Type the words; Enter or **Next** finds them
after the caret, Shift+Enter or **Previous** before it, and F3 and
Shift+F3 do the same. The search goes round the file's ends, ignores the
case of the letters A to Z, and finds words within one line. The words
found are marked, scrolled into view and taken out of a folded block,
while the keys stay in Find. Backspace deletes the field's last letter, and Escape gives the
keys back to the match.

**Save**, or `Ctrl+S` while the lines have the keys, writes the file
shown. A Lua file is then checked as a seat would load it: a mistake's
line is marked red and scrolled into view, and the line under the lines
names the file, the line and what is wrong. A file opened with a mistake
is marked as it opens. Saving does not change the running match: it
plays on with the code it was seated with until you
[reload](#save-and-reload).

**Folding.** Lua's blocks fold: a function, an `if` (and each `elseif` or
`else` on its own), a `for` or `while` loop, a `do` block, a `repeat`, a
table of more than one line, and a long comment or string. A fold mark in
the gutter, pointing down, stands by each block's first line; a press on
it folds the block, which then shows as its first line with a `…` marker
and the words it ends with, such as `function hooks.start(game, me,
saved) … end` (an `elseif` or `else` arm shows the marker alone), its
mark pointing right. A press on that mark unfolds it.
`Ctrl+Shift+[` (`Cmd+Shift+[` on a Mac) folds the innermost block the
caret is in, and again the block round it; `Ctrl+Shift+]` unfolds the
folded block on the caret's line; `Ctrl+Shift+\` unfolds every block.
The fold keys work on the file shown whether or not the lines have the
keys, and are bound by the key's place, so they sit on those keys
whatever your keyboard's layout prints on them. The arrows, the page keys
and the wheel pass over a folded block as one line, and an edit that
would reach into one, or Find landing in one, unfolds it. A fold stays
with its block through saves, lines added or taken away above it, and
changes made in another editor, for as long as the block is there.

**Closing.** Its **×**, or **E**, closes the editor; its files stay open,
with their changes, for when it opens on the same brain again. Its **−**
collapses it to its title band, so the battlefield shows under it while
it stays open. Opening the editor on another brain's files, with **E**
while another seat's view shows, a click on another brain's console line,
or another brain's pause, drops the files open before, changes not saved
included. Save before you switch.

## 4. The edit, run and debug loop

The loop is: watch, pause where the brain asks, read the panels, edit,
save, reload, and play on or play the match again to the moment you
study.

### Workbench copies

A brain played from a folder is edited in that folder. An installed brain
is never edited where it is installed: the editor copies it to
`Brains/Workbench/<id>` in your own folder first, unless a copy is there
already, and edits the copy. From then on the setup's seats of that brain
play the copy, which keeps the brain's id, so **Restart** and later
matches of that setup seat your edits; the seats already playing keep the
installed code until you reload them. The installed brain, its Library
entry and Classic's fingerprint stay as they were. The Library does not
list the Workbench.

A copy that was there already is taken as it is, and since it may differ
from the installed brain the seats play, **Reload brain** lights up as
the editor opens on it. Delete the copy's folder while the game is
closed to start again from the installed brain. When the work is done,
copy the files from `Brains/Workbench/<id>` back to your own folder.

**Classic.** In Brain Lab a Workbench copy of Classic keeps Classic's own
calls (`brain.shared_random`, `brain.setup_random` and `unit:stance`'s
direct write) after you change it, so an edited Classic plays on. The
first time a changed copy uses one, the console says it is Classic's
alone: outside Brain Lab a brain draws `brain.random` instead, and leaves
`direct` out of a stance
([What only Classic is given](authoring.md#what-only-classic-is-given)).

### Save and reload

Brain Lab looks twice a second at the folder each folder seat plays from:
a folder a setup file names, and a Workbench copy once the editor has
made it. When a file's size or time differs from those the seat's code
was last loaded from, at the match's start or its last reload, after a
save in the editor or in another editor, **Reload brain** lights up. A
seat that plays an installed brain is not watched. A file changed in
another editor is read into the editor too, unless you have changed it
there yourself; then the editor says "{file} changed on disk. Your
changes are kept." and keeps yours.

**Reload brain**, or **R**, reloads each such seat before the next tick:

1. The running code's `save()` is called.
2. The folder's code is loaded as a new seat: `load`, then `fits`.
3. Its `start(game, me, saved)` receives what `save` returned.

The match then plays on with the new code, and a brain that keeps its
state across a save keeps it across a reload
([8. Keeping state across a save](authoring.md#8-keeping-state-across-a-save)).
As after a load, the timers, the brain's own random stream and the events
not yet delivered start again, so arm timers in `start`; the seat's
orders and refusals over the match count on. A brain that had stopped
starts again with `nil`. The console has "Reloaded at tick 3397." among
the Sections, and the timeline a green mark.

![After a reload at 1920 by 1080: Steady Commander's circle now drawn in light blue instead of amber, the console's last lines resumes at turn 3398, factory ready: #5 and Reloaded at tick 3397., and the clock strip reading Tick 3400 · Paused · Normal speed · Changed by a reload.](../images/brain-lab/reloaded.png)

New code whose `fits` or `start` fails, or that does not load, leaves the
seat to the built-in player, and the console says "Not reloaded at tick
3397:" and the reason; a script error is also a stop, whose line opens
the editor there. A folder that cannot be read at all, such as one with a
broken manifest or one whose manifest no longer has the seat's level or
options, is not reloaded: the old code plays on, and the console says why. Fix it, save, and reload again.

A reload changes the match: from the first reload on, it no longer
repeats from its setup. The clock strip says "Changed by a reload at
tick" and the first reload's tick, and standard error has a line for
each, `brain lab: reload seat 1 at tick 3397: steady-commander 1.0, save
stored 47 bytes`, and, before the end line, `brain lab: changed by a
reload at tick 3397; reloads 1@3397`.

### Replay to here

Brains repeat themselves on one machine, so Brain Lab can play a match
again from tick 0 to any tick, as fast as the machine plays, and stop
there, just before the moment you want to study. A run to a tick the
match has passed, from **Run to tick** or a press on the timeline, does
that; the clock reads "Replaying to tick" while it plays, and the match
is paused there when it arrives. The camera, the seat whose view shows,
the console's filters and the drawing's switch stay as you left them;
the unit inspector closes. Standard error says `brain lab: replay to tick
600`.

A replay plays the match you watched, not the setup as it is now: the
seed it played, the code each seat started with, as it was read when the
match was built, and each reload made again at its tick with the code it
loaded then. So a replay reaches the state the match had at that tick,
reloads included, even after you have edited the files since. A reload
you make in a replay, before the tick of a later one, replaces the
reloads the replay had still to make: the match goes on from there
another way.

**Restart** is the other way back: it plays the setup from tick 0 with
each brain's code as its folder holds it now, with no reload, a match
that repeats from its setup again when the setup names its seed.

### Pauses and Ignore pauses

A brain can stop the match where it is with
[`brain.debug.pause([message])`](oabrain-standard.md#58-pausing-in-brain-lab).
At the end of that tick the match pauses, a run to a tick stops there,
and the editor opens at the line that called it, with the message on the
line under the lines: "Paused at tick 2497 by brain.debug.pause: factory
#5 is ready". The calls of that tick, from every seat, are listed over
the editor's lines, each with its seat, its file and line and its
message; a click on one opens its line, and the gutter marks the lines of
the calls in the file shown, for the seats that play it. The list takes
at most four rows, and half the editor's; past that its last row says
how many more there are, and the console's Debug lines have every call.
The keys stay with the match: **Resume** or **K** plays on, **Step** or
`.` plays one tick, and the list goes once the match moves on.

![A pause at 1920 by 1080: the editor opened on steady-commander's brain.lua at line 129, brain.debug.pause("factory #" .. unit.slot .. " is ready"), its gutter marked, the call listed over the lines as 1 brain.lua:129 factory #5 is ready, and the console's last line factory ready: #5 at tick 2497.](../images/brain-lab/paused.png)

Each call also writes a Debug line in the console, such as
`debug pause brain.lua:129 factory #5 is ready`, and a line on standard
error, `brain lab: pause of seat 1 at tick 2497: brain.lua:129 factory #5
is ready`.

**Ignore pauses**, the switch on the clock strip, runs the match past
every call; each still writes its console line, and standard error says
`brain lab: ran past a pause of seat 1 at tick 3397: …`. Brain Lab keeps
the switch in your preferences, as
`open-annihilation.brain-lab.ignore-pauses`. A replay runs past the
calls it meets again on its way to its tick.

A brain that stops pauses the match too. When its script raises an error,
or runs fifteen seconds without finishing a turn, the match pauses at the
end of that tick, before the built-in player plays on in its seat. The
editor opens at the line of the error, and the line under the lines says
which seat stopped and why: "Paused at tick 95: seat 1 stopped:
brain.lua:17: chatty stops here". The stop is listed over the lines like a
call, the seat's name in the seat bar is red, and the console has its
usual stop lines. **Resume** plays on with the built-in player in the
seat, as it does without the pause. **Ignore pauses** and a replay run
past a stop as they run past a call; standard error says `brain lab: ran
past a pause of seat 1 at tick 95: stopped: …`.

A pause is the clock's own pause, so the match plays the same whether its
pauses stop it or not, and a replay reaches the same state either way.
Outside Brain Lab the call does nothing.

### Drawing

A brain draws over the battlefield with
[`brain.debug`](oabrain-standard.md#57-debug-drawing):

```lua
brain.debug.line(from, to, colour)
brain.debug.circle(at, radius, colour)
brain.debug.text(at, text, colour)
brain.debug.mark(unit, text, colour)
```

Lines and circles follow the ground, text sits at its place, and a mark
rings a unit with its text above it, follows the unit, and goes when the
unit does. A colour is `0xRRGGBB`, or `nil` for the seat's own.

What shows is each seat's last turn: a turn's shapes replace the turn
before's, so the drawing moves on with the clock, holds while the match
is paused, and is cleared by a turn that draws nothing. A reloaded brain
draws again on its next turn. A brain that stops keeps the drawing of the
turn it stopped in. A turn draws its first 256 shapes; the console's
Debug lines end such a turn with `debug dropped` and how many it left
out.

The drawing lies over the fog and under the panels, for the seats the
console shows: the console's numbered buttons hide and show a seat's
drawing with its lines. **D** hides all of it and shows it again. Photo
mode leaves it out. The text is drawn in the match's small label font,
and a light colour such as `0xffffff` reads best on most ground.

The drawing is read from the brain log after each turn, so it leaves the
match as it is: a brain's calls cost the same 16 instructions and answer
the same whether anything is drawn, and a match played with the drawing
shown ends on the same digest as one played with it hidden.
[Drawing in Brain Lab](authoring.md#drawing-in-brain-lab) works an
example through.

### Reading the budget

A brain's turn may use 2,000,000 Lua instructions a tick. What it leaves
unused goes into its bank, which holds at most 30 ticks' worth, so a turn
can spend a burst of up to 60,000,000 when the bank is full
([5.2 Budgets](oabrain-standard.md#52-budgets)).

- **Instructions** in the seat bar is the most one tick of the last 30
  used. A brain that sits near `2M/2M` every tick lives off its bank.
- **Bank** at 100% is a full bank: the brain's turns fit their tick. A
  bank at 0% means turns now spend past it and the brain owes the rest.
  Split the work: do one placement a turn and let `brain.every` carry
  the rest.
- **The timeline's instructions graph** shows the same tick by tick, with
  the opening's spike left out of its scale.
- **Lua memory** is what the brain's Lua holds. At 64 MiB the brain stops
  with "the script used more than its 64 MiB of memory". A memory that
  only grows is a table that is filled and never emptied.
- **Refused** counts orders the engine would not give: a dead unit, a
  unit not the seat's own, a target never seen, a type the builder cannot
  build, more than 4,096 orders in a turn, or the match's own refusal. A
  refused order returns false to the brain and is counted; it is not an
  error. The Refused lines say which.
- **A turn's real time** has a budget of 250 milliseconds on top of the
  instructions. A turn past either budget runs on, and the brain owes
  what it ran past it; shorter turns pay it back. At ten times either
  budget the turn is cut short: a red line among the **Stops** says "was
  cut short", with where the turn was under it, and the brain plays on
  from its next turn. A brain that owes a hundred budgets has its turns
  skipped until it owes ninety. It stops only when its turns are cut
  short for 15 seconds in a row
  ([5.2 Budgets](oabrain-standard.md#52-budgets)).
- **The game's messages** say, every ten seconds of play, which brains
  owe anything and how many of their turns were cut short or skipped
  since the last such message:
  "{brain} is behind on its turns: it owes {seconds} s and {millions}
  million instructions, and {cut} were cut short and {skipped} skipped
  since the last notice". A brain that owes nothing and lost no turn is
  not named.

## 5. Keys

These answer only in a Brain Lab match. Each can be changed in the
[key editor](../keys.md#brain-lab), under Watching.

| Command | Default keys | Action |
| --- | --- | --- |
| Pause or run on | `K` | `watch.lab-pause` |
| Step one tick (held, it keeps stepping) | `.` | `watch.lab-step` |
| Run to tick: type the tick, then Enter | `G` | `watch.lab-run-to` |
| Show or hide the panels | `F10` | `watch.lab-panels` |
| Next seat's view | `Tab` | `watch.lab-next-seat` |
| Previous seat's view | `Shift+Tab` | `watch.lab-previous-seat` |
| The whole map | `Q` | `watch.lab-whole-map` |
| Show or hide the drawing | `D` | `watch.lab-drawing` |
| Open or close the editor | `E` | `watch.lab-editor` |
| Reload the brains whose files changed | `R` | `watch.lab-reload` |
| Fold the block at the editor's caret | `Ctrl+Shift+[` (`Cmd+Shift+[` on a Mac) | `watch.lab-fold` |
| Unfold the folded block on the caret's line | `Ctrl+Shift+]` (`Cmd+Shift+]` on a Mac) | `watch.lab-unfold` |
| Unfold every block | `Ctrl+Shift+\` (`Cmd+Shift+\` on a Mac) | `watch.lab-unfold-all` |

The game's own **Pause** key (`game.pause`) and speed keys work too. The
editor's own keys, while its lines or Find have them, are
[the editor's](#the-editor); while they do, the letter keys above type
instead. On the setup, the find key (`Cmd+F` on a Mac, `Ctrl+F`
elsewhere, or `/`) opens the map browser, Escape leaves, and Enter, with
no button focused, presses **Start**.

## 6. Headless work

Everything below runs without a window, with `--headless-check`, so a
script or a test can play brains and read the results. The options are
[the command line](../command-line.md#tools).

### A match without a window

`--brain-lab` with `--headless-check` plays the setup file for
`--match-ticks` ticks, or until it ends, and prints a report on standard
output:

```sh
open-annihilation --skip-intro --mute --headless-check --match-ticks 18000 --brain-lab lab.yaml
```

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

That is the setup file of [A setup file](#a-setup-file), with Steady
Commander's folder beside it. The same file and seed print the same lines
on every run on one machine. `status playing` is a brain still being
called; a brain that stopped is `stopped-at` and the tick, and the line
after it names the script and the line. A headless match collects no
console, timeline or drawing: write a trace for those.

### Two brains

`--brain-match A,B` plays two seats on a map against each other, each an
installed brain's id, a folder or `builtin`, with `--brain-levels`,
`--brain-map` and `--match-ticks`:

```sh
open-annihilation --skip-intro --mute --headless-check --seed 4242 --match-ticks 1800 \
  --brain-match ./steady-commander,builtin --brain-levels medium,hard \
  --brain-map "Ashap Plateau"
```

Its report is the same shape, each line starting `brain match: `
([`--brain-match`](../command-line.md#--brain-match)).
[A headless match](authoring.md#a-headless-match) reads one through.

### Tracing and recording

`--brain-trace FILE` writes every seat's brain log: each hook call,
order, random draw, `brain.section`, shape and pause, tick by tick, the
lines Brain Lab's console reads. `--brain-record FILE` writes the
features and decisions a brain passes to `brain.record`, as JSON lines,
for training a network. Both ride on a brain match, a Brain Lab match or
any headless skirmish where brains are seated, and leave its report and
digest as they are
([`--brain-trace` and `--brain-record`](../command-line.md#--brain-trace-and---brain-record)).
A seat's prints also go to its log, `logs/brains/seat-<n>.log` under the
data folder
([The seat log](authoring.md#the-seat-log)).

### Minimap movies

`--minimap-movie FILE.png` writes a movie of the match's minimap: a dot
for every unit in its seat's colour, a larger square edged in white for a
commander, a square edged in black for a building, a flash where a unit
dies, and a strip with the match's time, its tick and each seat's live
units. It is an animated PNG, which a browser or an image viewer plays, at
five times real time, so a ten-minute match is a two-minute movie:

```sh
open-annihilation --skip-intro --mute --headless-check --match-ticks 18000 \
  --brain-lab lab.yaml --minimap-movie match.png --minimap-track match.jsonl
```

```text
minimap movie: frames 1201 stored 1201 size 504x522 bytes 454108 ticks 0 to 18000
```

![A minimap movie of the three-seat Painted Desert match, 18,000 ticks in two minutes: Steady Commander in blue at the top right, Classic in red at the bottom right and the built-in player in white at the left, their bases growing; the strip under the map gives the time, the tick and each seat's units.](../images/brain-lab/minimap-movie.png)

`--minimap-movie-speed`, `--minimap-movie-fps` and `--minimap-movie-scale`
set the speed (0.1 to 1000 times real time), the frame rate (1 to 60) and
each map pixel's size (1 to 8). `--minimap-track FILE.jsonl` writes the
same frames as JSON lines, each unit's place and each death with its
type, for a tool that counts what happened where. The movie only reads
the match: the report and the digest are the same with it as without. It
works too on a recording played with `--play-demo`, so a Brain Lab match
recorded in a window can be turned into a movie afterwards
([`--minimap-movie` and `--minimap-track`](../command-line.md#--minimap-movie-and---minimap-track)).

### Pack and check

`oa-tool` comes with the game on Windows (`oa-tool.exe`, beside
`open-annihilation.exe`) and on Linux (beside `open-annihilation`, or
`current/oa-tool` once the game has updated itself). The macOS app does
not hold it: build it from the engine's source, where it is
`build/oa-tool`. Its brain commands are:

```text
oa-tool brain pack FOLDER [--out FILE] [--force]
    Pack a brain folder as a .oabrain.
oa-tool brain check FILE --game-dir DIR [--mod FOLDER] [--level LEVEL] [--side N] [--json]
    Load a brain against a game and report how it started.
oa-tool brain net MODEL.onnx --calibrate DATA [--out FILE] [--weights int8|int16] [--max-difference X] [--force] [--json]
    Convert an ONNX model to a .oann.
```

`brain check` loads a `.oabrain`, or a folder, against your game, seats
it on a flat stand-in map without ticking the match, and reports each
phase's instructions and the Lua memory: exit 0 when it was seated, 1
when it was not. `--mod` checks it against a mod, `--level` a level and
`--side` a side. `brain pack` writes `<id>-<version>.oabrain`, refusing a
broken manifest, a file outside the layout, Lua that does not compile, a
network whose digest does not match and an icon outside the limits.
[11. Testing](authoring.md#11-testing) quotes both.

### Driving Brain Lab from a script

The [automation endpoint](../automation.md) and the
[MCP server](../mcp.md) list Brain Lab's controls by name, so a script
can press them as a player would: on the setup `oa.brain-lab.map.choose`,
`oa.brain-lab.seats.fewer`, `oa.brain-lab.seats.more`,
`oa.brain-lab.seat.<n>.player`, `.side` and `.team`,
`oa.brain-lab.cancel` and `oa.brain-lab.start`; in the match
`oa.brain-lab-panels.` followed by `pause`, `step`, `ignore-pauses`,
`run-to`, `run`, `editor`, `reload`, `whole-map`, `seat.<n>`,
`seats.all`, `seats.<n>`, `kind.print`, `kind.calls`, `kind.orders`,
`kind.refused`, `kind.sections`, `kind.draws`, `kind.stops`,
`kind.debug`, `console`, `timeline`, the inspector's `inspector`,
`inspector.close` and `inspector.section.<part>`, and the editor's
`editor.find`, `editor.previous`, `editor.next`, `editor.save`,
`editor.close`, `editor.files` and `editor.text`, whose text is the
caret's file and line.

## 7. Packaging and publishing

A brain is shared as one `.oabrain` file. Before you share it:

1. Check the folder against the base game, and against each mod its
   `works-with` names: `oa-tool brain check FOLDER --game-dir DIR`, with
   `--mod FOLDER` for a mod. Each must end `result: ok`.
2. Play it in at least one headless match against the built-in player,
   long enough to see it build, attack and keep `status playing`.
3. Put a `README.md` at the top saying what the brain does and how it
   plays, and its licence as `LICENSE`. Both travel in the package.
4. Pack it from outside the folder: `oa-tool brain pack FOLDER`.

Anyone can install the file: double-clicking a `.oabrain`, or starting the
game with `--open` and its path, asks "Install the brain {name}
{version}?" and installs it into `Brains/<id>`
([Getting one](../playing-with-brains.md#getting-one)).

**Core Prime.** The brains every player's Library offers come from Core
Prime's content library, which the project's maintainers publish. To
offer a brain there today, open a pull request to
[open-annihilation/ai-brains](https://github.com/open-annihilation/ai-brains):
give the brain a folder of its own named after its manifest's `id`, with
its `README.md` and its licence, checked and played as above, as that
repository's README describes. The maintainers review it there and
publish it on Core Prime under your name; it then shows in every
player's Library, on the Brains tab. A brain built on Classic's code
stays under Classic's licence, the GNU General Public License, version 3
only. How a registry serves a brain, and how to run a registry of your
own, are [Packages](../registries/packages.md) and
[the catalogue](../registries/catalogue.md).

## 8. Troubleshooting

### Brain Lab could not start

A setup that cannot start says "Brain Lab could not start:" and the
reason in a message box over the main menu, and
`brain lab: cannot start:` and the reason on standard error.

| Reason | What to do |
| --- | --- |
| `lab.yaml cannot be read`, `lab.yaml is longer than 64 KiB` | Check the path and the file's size. |
| `lab.yaml: line 3, column 1: …` | The YAML or a key is wrong at that place; [`--brain-lab`](../command-line.md#--brain-lab) lists the keys. |
| `seat 2: x is not builtin, a brain id or a folder`, `seat 1: a built-in level is easy, medium or hard` | Fix that seat's `brain` or `level`. A folder holds a `/` or `\`, or starts with `.`. |
| `the map M is not installed` | Name a map as the skirmish map list names it, or get its pack in the Library. |
| `the map M holds 2 start positions, fewer than 3 seats` | Choose a larger map or fewer seats. |
| `every seat is on one team, so nobody plays against anybody` | Put seats on two teams or more, or leave some with no team. |
| `seat 1: x was not seated: …` | The brain could not be seated; the reason is one of [Loading a seat](oabrain-standard.md#142-loading-a-seat), such as `unknown level steady`. Run `oa-tool brain check` on it. |

### A brain stopped, could not start, or does not fit

The built-in computer player then plays the seat, and the game shows one
of these notices under the seat bar:

- "{brain} stopped ({reason}); the engine plays this seat on": an error
  in a hook or a timer, turns cut short for 15 seconds in a row, the Lua
  memory cap or a string past 65,536 bytes. In Brain Lab the seat's name turns red, a red mark ends its row
  and a red mark stands on the timeline, and the console's Stops line has
  the error and the traceback: click it to open the file at that line.
  Fix the code, save and reload: a stopped brain starts again with `nil`.
- "{brain} could not start ({reason}); the engine plays this seat": the
  seat refused the package, its Lua did not load, or its `start` failed.
  The reason names what, with the file and line of a Lua mistake;
  `oa-tool brain check` shows the same.
- "{brain} does not fit this game ({reason}); the engine plays this seat":
  its `fits` returned that reason for this game, its map, mod or side.

[12. When a brain fails](authoring.md#12-when-a-brain-fails) says what
each stop's message means, and the seat's log has the stop with its
traceback.

### The editor

| Message | What it means |
| --- | --- |
| "No seat plays a brain." | Every seat is the built-in player; there is nothing to edit. |
| "{file} is not a text file" | Only Lua, YAML, Markdown, text, JSON, TDF and files with no extension open. |
| "{file} is longer than 1 MiB", "{file} is not UTF-8 text" | The file is too big, or holds a byte that is not UTF-8 or a zero byte. |
| "{file} cannot be written" | The folder or the file is read-only, or the disk is full. |
| A red line, "brain.lua:3: unexpected symbol near '='" | The save was written, and the Lua there does not compile. Fix it before you reload. |
| "{file} changed on disk. Your changes are kept." | Another editor changed a file you had changed in Brain Lab too. Saving writes Brain Lab's version over it. |
| "the Workbench copy of {brain} cannot be made" | Your Open Annihilation folder's `Brains` cannot be written. |
| "Not reloaded at tick N: {reason}" | The new code could not take the seat; see [Save and reload](#save-and-reload). |

### Other questions

- **Reload brain stays off.** Only folder seats are watched: a seat that
  plays an installed brain lights it only once the editor has made its
  Workbench copy. Name your folder in a setup file to edit it in place.
- **The match plays differently after Restart.** A setup with no seed
  draws a new one each Restart. Put `seed:` in a setup file, start the
  game with `--seed`, or use Replay to here.
- **Typing E or R typed a letter.** The editor's lines had the keys:
  Escape gives them back.
- **A drawing does not show.** Check **D**, the console's seat buttons,
  and that the turn drew no more than 256 shapes. A drawing shows only in
  Brain Lab.
- **A pause does not stop.** **Ignore pauses** is on, or a replay is
  running past it. A pause works only in Brain Lab.

## 9. What Brain Lab does not do

- There is no debugger: no breakpoints, stepping, call stack or locals.
  `brain.debug.pause` and `print` stand in.
- The editor has no selection, copy, cut, undo or redo, no horizontal
  scroll (a long line is cut at the right), and makes no new files and
  renames none. Edit in another editor when you need those: Brain Lab
  reads the changes.
- The setup screen has no seed, time limit, end rule or series of
  matches; a setup file has the first three.
- A Brain Lab match cannot be saved, and runs only on this machine.

## 10. In Kingdoms

**Open in Brain Lab** is on every brain in Kingdoms' Library too, the
built-in computer player included. The setup opens with Kingdoms' maps,
its sides and up to eight seats. Everything above holds, with these
differences.

![Brain Lab in Kingdoms at 1600 by 900: My Brain against the built-in player. A yellow ring the brain draws lies round its monarch, light blue lines run to where it sends its swordsmen, the console lists its orders, the timeline has graphs for mana, units and instructions, and the inspector at the right shows the monarch's mana, chosen weapon and three weapons.](../images/brain-lab/kingdoms.png)

*A brain's match in Kingdoms, with its monarch in the unit inspector.*

### The setup and the match

- **Seats and teams.** From 2 to 8 seats, on **No team** or **Team 1** to
  **Team 4**, the four alliances a battle has.
- **Levels.** Kingdoms has one built-in computer player and no
  difficulty, so the picker offers it once, and a brain's difficulty is
  only its own word.
- **Rules.** The match plays with the options of your last skirmish, and
  with no mutators.
- **Start positions, `--seed` and the end** work as in section 1. The
  setup is opened from the Library; there is no `--brain-lab` setup file
  and no headless report for Kingdoms.
- **Saving.** Brain Lab matches are neither saved nor recorded. The save
  and load keys say "A Brain Lab battle cannot be saved or loaded. Use
  replay in its panels to go back to a moment."
- **The whole map** shows the map uncovered and every unit on it. A
  seat's view shows that seat's own fog, its mana in the game's bar and
  its monarch.

### The seat bar and the timeline

Kingdoms has one store, so one column and one graph, **Mana**, stands in
place of **Metal** and **Energy**, and **Army** counts mana.

**Orders**, the console's orders and the inspector's **Orders given** hold
the orders a brain gives its units through `me` and its units. The
built-in player's, and those a brain gives through the `kingdoms` calls as
Classic Kingdoms does, are not counted or listed.

### The unit inspector

A Kingdoms unit's first part has its owner, health, position, stance and
flags as above, and then what only Kingdoms has:

| Row | What it shows |
| --- | --- |
| **Mana** | The caster's own mana and the most it holds, for a unit that has any. |
| **Veteran level**, **Experience** | Its level, and the experience it has gathered. |
| **Kills** | The units it has killed. |
| **Attack**, **Armour** | What its level and the spells on it multiply its attack and its armour by, once that is not 1. |
| **Weapon chosen** | The weapon it is told to use, for a unit that has a choice. |
| **Mind-controlled** | "taken from seat" and the seat it began with, for a unit another seat has converted. |

Its **Flags** add monarch, god and dragon, paralysed, turned to stone and
frozen, and cannot be turned to stone or cannot be frozen for the units
those spells pass by. The build a unit is on shows in its **Order queue**
whether the builder is a building or, as every Zhon builder is, a unit in
the field.

### The worked example: Classic Kingdoms

[Classic Kingdoms](../../brains/classic-kingdoms/README.md) is the
engine's own Kingdoms player written in Lua, so it is the brain to take
apart first. This makes it draw what it is thinking: where each of its
squads stands, whom each strike squad is after, and the sacred stone each
builder squad has claimed.

1. In the main menu open the Library, choose **Brains**, then **Classic
   Kingdoms**, then **Open in Brain Lab**. Choose a map and press
   **Start**.
2. Press **Tab** for seat 1's view, and let it play a minute or so until
   it has squads. **K** pauses.
3. Press **E**. The editor copies the brain to
   `Brains/Workbench/classic-kingdoms` and opens `brain.lua`. A copy
   keeps the `kingdoms` calls and the draws of the match's set-up that
   the installed brain has, so it plays on as the same player.
4. Above `function hooks.onTick(tick)` type:

   ```lua
   local function draw_squads()
       for number = rules.builder_first, rules.gathered_squad do
           local x, _, z = squads.position(number)
           if x and kingdoms.squad.size(number) > 0 then
               local at = { x = x // 65536, z = z // 65536 }
               brain.debug.circle(at, 60, 0xffe080)
               brain.debug.text(at, "squad " .. number, 0xffe080)
               local target = kingdoms.squad.value(number, rules.value_target) & 0xFFFF
               if number > rules.builder_last and target ~= 0 then
                   local unit = kingdoms.unit
                   local to = { x = unit.x(target) // 65536, z = unit.z(target) // 65536 }
                   brain.debug.line(at, to, 0xff6060)
               end
           end
       end
   end
   ```

   and at the end of `onTick`, after `picture.refresh(tick)`:

   ```lua
       draw_squads()
   ```

5. Press **Save**. The line under the lines says "Saved brain.lua.", or
   names the line of a mistake.
6. Press Escape, then **R**, and **K** to play on. The console has
   "Reloaded at tick", and from the next turn each squad has a ring and
   its number, with a red line from a strike squad to its target. A
   builder squad's ring lies on the start or the sacred stone it has
   claimed. The builder squads come first; strike squads need soldiers,
   which take some minutes.
7. To see how it came to that, type an earlier tick in **Run to tick**.
   The match plays again from its start to that tick, with the reload
   made again where you made it.

The drawing changes nothing the brain decides: it makes no draw from the
match's random stream and gives no order. To try a decision instead, open
`lua/tasks/strike.lua` and change the `3` in `score` that divides the
distance, or the `draw(900) + 150` ticks a squad without a target waits,
save, reload, and watch the red lines. Once a copy decides something else
it no longer matches the built-in player, which is what `--brain-shadow`
is there to tell you.
