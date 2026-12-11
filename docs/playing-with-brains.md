# Playing with brains

A brain is a computer player you can choose. The built-in computer player
plays a computer seat unless you choose a brain for it. Classic is an
example of that built-in player, written so it can be read. It is not a
replacement, and it is not the default. What a brain may do is
[Brains](brains/README.md). To make one, read
[Writing a brain](brains/authoring.md).

## Getting one

The Library's **Brains** tab lists the brains the registries offer and
the ones you have installed. The built-in computer player is listed
first. Its name is **Built-in computer player**, and the line under it
reads "Open Annihilation's own computer player. It plays as Total
Annihilation's does." While it is the default, its status is
**Built in · Default**. While it is not, the status is **Built in**. It
cannot be removed: the details offer **Use by default** only while it is
not already the default, and **Open in Brain Lab** ([below](#brain-lab)).

**Get** downloads a brain. **Update** takes a newer release. **Uninstall**
removes one you installed. Uninstalling the brain that is your default
adds "It is your default computer player: new computer seats go back to
the built-in player."

A `.oabrain` file, from a website or a friend, installs too: double-click
it, or start the game with `--open` and its path. It waits for the main
menu and asks "Install the brain {name} {version}?" with **Cancel** and
**Install**. It installs into the `Brains` folder of your own Open
Annihilation folder, as `Brains/<id>`
([where that folder is](installation/macos.md#where-it-keeps-its-files)).
**BRAIN INSTALLED** then says "{name} is installed. Choose it for a
computer player when you set up a game." with **Open folder** and **OK**.
**Brain packages (.oabrain)** in [Settings › System](settings.md#system)
chooses whether the file manager opens these files with the game. The
hint there is "Open these files with the game from your file manager."

The search on the Brains tab reads "Search brains, authors, tags". The
tags a brain carries are Economy, Classic, Rush, Turtle, Air, Naval,
Learned, Teaching and Experimental. Any other tag is shown as written.

## The default brain

**Use by default** on an installed brain makes that brain the one new
computer seats start with. The row's status becomes
**Installed · Default**, and the chip **Default** marks it. **Use by
default** on the built-in computer player, while some other brain is the
default, hands new computer seats back to the built-in player. While the
built-in player already is the default, that button is not shown.

A default brain plays a computer seat you have not given its own brain.
It does not take a seat you already set to another brain, or to the
built-in player on purpose.

## A computer seat's brain

On the skirmish setup, when a brain is installed, each **Computer** row's
own Player button names the seat's brain: **Computer**, the room's own
word, for the built-in player, or the brain's name, cut with "..." where
it is longer than the button. A notch at the button's right end marks it.
A click on the notch, or a right-click anywhere on the button, opens the
brain menu. A left-click elsewhere on the button changes the row as 3.1c
does. Tab stops on the notch just after its Player button. With no brain
installed, the row is 3.1c's own, and the built-in computer player plays
the seat.

The brain menu is drawn as the room's own list box, under the button,
titled "Computer player for this seat":

- **Computer**, the built-in player, with the level the Difficulty button
  sets;
- each installed brain, with its level. The brain the seat plays has a
  tick, and its level reads "< Firm >": its arrows step the level. A brain
  that cannot play this seat is greyed;
- **Options...**, while the seat's brain has options of its own. It closes
  the menu and opens the brain picker on that seat (below);
- **Use for every computer seat**, a box. Ticked, it gives every computer
  seat this seat's choice, and the choices that follow go to all of them;
- **Get more brains...**, which leaves the setup for the main menu and
  opens the Library on Brains.

Up and Down move through the menu, Left and Right step the level on the
seat's row, Return or Space choose, and Escape or a click outside closes
it. While it is open, a card beside it shows the selected brain, its
version and its level. Resting the pointer on the button, or the
information key, shows the seat's card. A brain that sees every unit has
the line "Sees every unit on the map".

The brain picker, opened with **Options...**, is titled **Computer
player**, and the line beside it is "{seat} · {mod}". It opens on the
seat's brain, its level and its options. The list leads with **Built-in
computer player**. A brain that cannot play this seat is greyed, and its
line is the reason, such as "Made for {names}". When the seat's current
brain cannot play, the picker opens on the built-in player and says
"{name} cannot play this seat now, so it starts on the built-in player."

The details name the **Level** and the brain's options. The built-in
player's levels, while the Difficulty button owns them, sit under
"Set by the Difficulty button: {level}". **Use for every computer seat**
is a switch, **Off** or **On**. While it is on, the footer reads
"{label} · every computer seat". **Use this** hands the choice back.
**Cancel**, and the header's close mark, hand nothing back. On a narrow
layout the details are a page of their own, opened with **Details** and
closed with **Back**.

Skirmish, the battle room on this machine, and a campaign each remember
their own computer seats: the brain, the level and the options. An empty
brain in that memory is the built-in player, chosen on purpose. A level
left empty takes the setup's difficulty.

## Full awareness

Some brains see every unit on the map, as the built-in computer player
does. The manifest says so. The Library shows the chip **Full awareness**
and the fact "Sees every unit on the map, as Total Annihilation's own
computer player does". The seat's card uses the shorter line "Sees every
unit on the map". The same chip is the flag on a seat in a network game.
Full awareness is allowed there.

## Campaign missions

A campaign mission uses the default brain. On **NEWGAME** and Any
Mission, when a brain is installed, one button in the room's own button
art sits under **Difficulty** for the campaign's computer player, with
the OA stamp and the notch. It names the brain, and a press anywhere on it
opens the brain menu, titled "Computer player in the missions", without
Use for every computer seat. The campaign remembers that choice. With no
brain installed, the button is not there, and the mission's computer
players are the built-in player.

## Network games

The player who adds a computer seat chooses its brain, and only that
machine runs it. In the battle room a computer row keeps 3.1c's name,
"AI:{owner}". Its empty Resolution cell shows the OA stamp and the seat's
brain, or the built-in player, and its Mem cell the brain's level. On the
machine that added the seat, the name has a notch; the notch, the
Resolution cell and a right-click on the name open the brain menu, which
has no Get more brains... there, since leaving would leave the game. A
click on the Mem cell steps the level, and for the built-in player steps
its difficulty as 3.1c's own Mem cell does. The other players see the
brain and its level in the same cells, need nothing installed, and do not
run the script. Full awareness is flagged on the seat. The `ai.*` hacks
still apply to the match.

With nothing to show, the battle room's cells are 3.1c's own.

## When a brain stops

The built-in computer player plays on. The notice is one of these:

- "{brain} stopped ({reason}); the engine plays this seat on"
- "{brain} could not start ({reason}); the engine plays this seat"
- "{brain} does not fit this game ({reason}); the engine plays this seat"

A brain that stops mid-game hands the seat over at the next order. A
brain that never starts leaves the built-in player in the seat from the
first tick. The log of that seat is under the account's data folder,
`logs/brains/seat-<n>.log`. What the lines mean for someone writing a
brain is [When a brain fails](brains/authoring.md#12-when-a-brain-fails).

## Saves and recordings

A save keeps each computer seat's brain: the id, the version, the level
and the options. The note beside the save, and beside a recording, names
each one after the mutators: a `brain` line of the player and the id,
then `brain-version`, `brain-level` (the level's name) and `brain-name`.
A recording stores the same seats and does not run the brain when it is
played back: it plays the units' recorded moves. A replay is watched the
same whether the brain is installed here, changed since, of another
version or gone. A match of ten players, a Brain Lab match of ten seats
included, is watched too.

Loading a save whose brain is not installed asks **Load with the built-in
player?** The body reads "This game was saved with {name} {version}
playing seat {n}, which is not installed here." and "The built-in player
takes those seats from the units as they stand. GET the brain in the
Library to load the game as it was saved." **LOAD WITH THE BUILT-IN
PLAYER** loads on that answer. The built-in player takes those seats
from the units as they stand.

## Brain Lab

Brain Lab is a match where every seat is a computer player and you
watch. **Open in Brain Lab**, on the built-in computer player or on an
installed brain in the Library's **Brains** tab, opens its setup with
that player in the first seat. The skirmish menus stay as Total
Annihilation has them.

The setup's header reads **Brain Lab** and "Every seat is a computer
player". The map is at the right: its preview, its name, the most
players it takes and its size. **Choose map…**, a press on the preview,
Cmd+F on macOS and Ctrl+F elsewhere, or the controller's Y opens the
[map browser](maps/README.md#the-map-browser) over the setup, on the
setup's map, its header reading "Brain Lab · No Mod" or "Brain Lab ·
playing" and the mod: choose a map by its picture, with the browser's
filters and search, and **Select** brings it back to the setup. A map a
registry offers and you do not have is **Download and select**: its pack
downloads as the Library's **Get** does, and the map comes back to the
setup once it is installed. **Cancel** leaves the map as it was.

The preview marks every start position of the map faintly. With fixed
start positions (the skirmish's **Location** set to fixed), seat 1
starts at the map's first start position, seat 2 at its second and so
on, and each position a seat plays is marked in that seat's colour.
Pointing at a seat's row, or moving the keyboard or controller focus to
it, marks its own start position larger in its colour, with a light ring,
and the line under the map's name says "Seat 2 starts at position 2."
With random start positions the line says so ("Random start positions:
each seat starts at one of these 10."), and a pointed seat rings every
position in its colour, since the match deals them out as it starts. A
seat the map cannot take, past the most players the map is for or with
no start position on it, has its number in amber; pointing at it says
why, and **Start** stays off.

**-** and **+** set from 2 to 10
seats. Each seat's row has its player, its side and its team. The
player opens the [brain picker](#a-computer-seats-brain), where the
built-in player takes Easy, Medium or Hard and a brain its own levels
and options; "Use for every computer seat" puts that choice on every
seat. The side steps through the game's sides, and the team through
**No team** and **Team 1** to **Team 5**: a seat with no team plays for
itself. **Start** is off, and the line above it says why, while the map
has too few start positions or every seat is on one team. Otherwise that
line reads "In the match, Tab and Shift+Tab show each seat's view, and Q
the whole map." **Cancel** and the close mark leave the setup as it is:
until the game quits, it opens on that setup again, with the player it
was opened from in the first seat.

**Start** closes the setup and the Library and starts the match. You
watch it as a watcher of a ten-player replay does: the whole map is
shown and every unit is a radar contact. A click on a seat's row in the
seat bar shows that seat's view, with its sight and resources, and
**Whole map** at the top of the bar shows the whole map again. When none
of the seat's units is in the part of the picture the panels leave open,
its view moves the camera onto its commander, in the middle of that
part, or onto its start position when it has no commander. A view is
only what you are shown: the match keeps the watcher's viewpoint and
radar whichever view shows, so what you watch never changes how the
match plays.
**Tab** steps to the next seat's view, then back to the whole map;
**Shift+Tab** steps back, and **Q** shows the whole map. A click on a
unit shows it in the [unit inspector](#the-unit-inspector), and a
double-click also keeps it in the middle. Nothing you click or press
selects a seat's unit or gives it an order. The game speed works
as in a skirmish, and **Restart** in the game menu plays the same setup
again from tick 0, with each brain's code as its folder holds it now. A
Brain Lab match is not saved.

### The panels

Three panels lie over the battlefield, a fourth, the
[unit inspector](#the-unit-inspector), while a unit is inspected, and a
fifth, the [editor](#the-editor), while it is open. **F10** hides them
and shows them again.

Each panel is a small window drawn as Open Annihilation's own windows are,
in the same fonts and colours as Settings and the Library: the window's
face with the battlefield showing a little through, a title band with its
title in capitals, and a **−** button at the band's right that collapses
the panel to the band alone; the band's **+** shows it again. In the
classic look (Settings › User Interface › Look) the panels draw their
text in the game's own fonts, as Open Annihilation's screens do. The seat
bar's heading row is its title band, the clock is the dock's strip (its
**−** leaves the clock alone at the bottom), and the console and the
timeline collapse to short strips at the dock's top, the other taking the
width. Where the dock is narrow, the clock's buttons and the console's
filters go on in a band under the first, and the dock grows to keep three
console lines under them. Pause a pointer on a handle or a shortened text
for a tip: what the handle does, or the whole text.

The panels can be resized and moved:

- The dots at the clock's left are the dock's handle: drag them up or down
  to make the dock taller or shorter, up to three quarters of what the
  seat bar leaves.
- The gap between the console and the timeline is their split: drag it
  to give one more of the dock's width.
- Drag the inspector's title band, or the dots before its title, to move
  it anywhere over the battlefield, and its bottom right corner to resize
  it. A moved inspector floats over the battlefield and the dock keeps its
  whole width. Drop it back by the right edge under the seat bar, or
  double-click its title band, to put it back in its column.

How you left the panels (what is collapsed, the dock's height and split,
where the inspector floats and its size, and which of its parts are
collapsed) is kept in your preferences, as
`open-annihilation.brain-lab.panels`, and the next Brain Lab match opens
them so. The game's own messages, such as "Game Speed +1", start under
the seat bar and stop above the dock.

The seat bar runs across the top, one row a seat in the seat's colour:
the seat's number and player, then **Metal** and **Energy** stored,
**Units** (nanoframes included), **Army** (what the seat's finished units
that move cost in metal), **Orders** given this tick, **Refused** orders
since the start, **Instructions** the brain used against the 2,000,000 a
tick allows, **Bank** (the instructions the brain's bank
holds, in percent of the most it may hold) and **Lua memory**. The
instructions are the most that one tick of the last 30 used, so a brain
that works in bursts shows its bursts, not the idle tick after one; the
ticks of its opening (`fits` and `start`, at its start and after a
reload) are left out. The
built-in player has no instructions, bank or memory, and a brain that
has stopped none either: those cells read `-`. A stopped brain's name
turns red and a red mark ends its row.

The dock along the bottom holds the clock, the console and the timeline.

The clock: **Pause** pauses the match and **Resume** lets it run on.
**Step** pauses it and plays one tick. Type a tick into **Run to tick**
and press **Go** or Enter: the match pauses and plays on to that tick
as fast as it can, then stays paused there. A tick the match has already
passed is reached by [playing the match again](#replay-to-here) from
its start. **Ignore pauses**, the switch beside Pause and Step, runs the
match past every [pause a brain asks for](#pauses). **Editor** opens and
closes the [editor](#the-editor), and **Reload brain**, lit in the
accent while a brain's files have changed, [reloads it](#reload); while
the match is paused, **Resume** is lit the same way. The line beside them reads the tick,
whether the match is paused, running or replaying to a tick, the game's
speed ("Normal speed", or its step from normal such as "Speed +2", and
the step asked for in brackets while the game has not reached it), and,
once a reload has changed the match, "Changed by a reload at tick" and
the tick of the first. A click in **Run to tick** selects the tick it
holds, so the first digit you type replaces it, as **G** does.

The console shows every seat's lines, newest at the bottom, each with
its tick and its seat: what a brain printed (**Prints**), the hooks it
was called on (**Calls**), the orders each seat gave (**Orders**), the
orders the engine refused and why (**Refused**), `brain.section` labels
(**Sections**), the random draws (**Random draws**), a brain's stop with its
traceback under it (**Stops**), and the shapes a brain drew and the
pauses it asked for (**Debug**, [below](#drawing)). The lines other than prints and stops
are the [brain log](command-line.md#--brain-trace-and---brain-record); a
built-in seat writes its orders, sections and draws there too. An order
line reads as words: each unit by its number and its type's unit name,
each type by its unit name and each place as x, z in map pixels, such
as `build #1 ARMCOM: ARMSOLAR @ 2080, 2144` for the log's
`build 1 68 136314880 0 140509184`, `move #12 ARMPW -> 1024, 768 queued`
or `attack #7 ARMFLASH -> #251 CORAK`: the orders' and their arguments'
own names, as a brain writes them (`attack_point`, `queued`, `true`), and
a refusal's reasons as `me:orders()` names them (`not_seen 2`). A hook
called again tick after tick, as `onTick` is, folds into one line that
counts its calls and moves down with the newest: `call onTick x38
(4613-4650)`. A line too
long for the console wraps onto the rows under it, a stop's message
whole. A traceback line names the function it was in where Lua knows
the name it was called by (`in field 'think'`, `in local 'raid'`), and
otherwise the line its definition starts on (`in function
<brain.lua:250>`), as a hook the engine called shows. The
kind buttons show and hide each kind; Calls, Random draws and Debug start
hidden. The
numbered buttons show and hide each seat, and **All seats** shows every
seat. The wheel scrolls back; scrolled to the bottom, the console
follows the newest line. Each seat keeps its newest 1,024 lines of each
kind. A click on a line that names a place in a brain's files, as a
stop and its traceback lines do (`lua/build.lua:42:`), opens the editor
on that seat's brain at that line. A reload is a line among the
sections.

The timeline graphs each seat's metal, energy, units and instructions
a tick, from the match's start to now, in the seat's colour; the
number at a graph's right is its top. The instructions graph's top
leaves a brain's opening out, so the turns after it do not lie flat on
the floor: the opening's spike is drawn up to the top. The strip above
the graphs marks a brain's stop in red, a tick with refused orders in amber, a
`brain.section` a seat entered that its turn before did not have in
blue, and a reload in green, for the seats the console shows. A stop's
tick and a reload's also run down every graph. A press on the timeline
runs the match to that tick: the tick of a mark within a few points of
the press on the marks' strip, and elsewhere the tick under the press,
played again from the start when the match has passed it.

What the console and the timeline read leaves the match as it is: the
lines are the brain log `--brain-trace` writes, which changes no result,
and the rest is read from the match after each tick. The panels step
aside while the game menu is open and in photo mode.

### The unit inspector

Click any seat's unit to show it in the unit inspector; a click on
another unit shows that one, and its **×** closes it. The inspected unit
has the box a selected unit has. The inspector is a column at the right
under the seat bar: in a big enough window it runs down to the bottom
and the dock narrows beside it, and in a small one it stops above the
dock; [moved](#the-panels), it floats where you put it. The wheel
scrolls it, a thin bar at its right shows where, and the number at its
bottom left counts the rows below. A value too long for its row ends
with an ellipsis; pause the pointer on it for the whole value.

Its title is the unit's number (its slot, the number the brain log and
the brain API give it), its name and its type. Under the title its
owner, health, place, stance and flags, then each of its other parts
under a header with its count: a click on a header collapses the part
to the header alone, and another shows it again.

- **Owner**, **Health** (its hit points and the most its type has),
  **Built** while it is a nanoframe, **Position** (x, height and z in
  map pixels, and its heading in degrees), **Stance** (its standing move
  and fire orders, in `unit:stance`'s words) and **Flags**: live, dying,
  structure, armed, air base, not selectable, radar contact (on radar or
  in sight), jammed, cloak on, cloak locked, active, cloaked, its
  script's build stance, busy, yard open and clearing its yard, and
  carried.
- **Order queue**: the orders it carries out, the one it is on first:
  the mission, what it builds and how many, its target unit (such as
  `#251`) and its point. **Secondary queue** when it has orders there.
- **Path**: the route its navigator holds, a point a row in world x and
  z, or "Searching for a route" while it waits for one.
- **Weapons**: each weapon slot's weapon, its **Reload** (the ticks left
  of the ticks a reload takes) and its **Target**: a unit, or a point on
  the ground.
- **Orders given**: the last 32 order lines its seat gave it, newest
  first, each with its tick. These are the console's order lines that
  name the unit, a built-in seat's included, and a shadow seat's refused
  ones in amber, in the console's words without the unit itself:
  `build: ARMSOLAR @ 2080, 2144`.
- **Script threads**: its unit script's running threads, each with the
  script it is in and what it does: running, sleeping until a tick, or
  waiting for a piece to turn or move or for a script it called.
- **Pieces**: each of its script's pieces, how far it is moved along x,
  y and z and turned about them in degrees, and whether it is hidden.

The inspector reads the unit when you click it and again at the end of
every tick, so it moves on with the clock: paused, it holds; a step or a
run to a tick moves it on with the match. A unit that dies stays in the
inspector as it was last read, with the tick it was gone by. Reading the
unit leaves the match as it is: no script runs, no order is given and
nothing in the match changes, and a match played with a unit inspected
ends on the same digest as one played without.

### Drawing

A brain draws over the battlefield with
[`brain.debug`](brains/oabrain-standard.md#57-debug-drawing): lines,
circles, text, and a ring round a unit with a label above it, each in
the seat's colour or one the brain chose. Lines and circles follow the
ground. A mark follows its unit, and goes when the unit does.

What shows is each seat's last turn: a turn's shapes replace the turn
before's, so the drawing moves on with the clock, holds while the match
is paused, and is cleared by a turn that draws nothing. A brain that
stops keeps the drawing of the turn it stopped in. A turn draws its
first 256 shapes; the console's Debug lines end such a turn with
`debug dropped` and how many it left out.

The drawing lies over the fog and under the panels, for the seats the
console shows: the console's numbered buttons hide and show a seat's
drawing with its lines. **D** hides all of it and shows it again. Photo
mode leaves it out.

The drawing is read from the brain log after each turn, so it leaves the
match as it is: a brain's calls cost the same and answer the same
whether anything is drawn, and a match played with the drawing shown
ends on the same digest as one played with it hidden.

### Pauses

A brain can stop the match where it is with
[`brain.debug.pause(message)`](brains/oabrain-standard.md#58-pausing-in-brain-lab).
At the end of that tick the match pauses, a run to a tick stops there,
and the [editor](#the-editor) opens at the line that called it, with the
message on the line under the lines: "Paused at tick 120 by
brain.debug.pause: low metal". Every call of that tick, from every seat,
is listed over the editor's lines, each with its seat, its file and line
and its message; a click on one opens its line, and the gutter marks the
lines of the calls in the file shown. The keys stay with the match:
**Resume** or **K** plays on, **Step** or `.` plays one tick, and the
list goes once the match moves on. Each call also writes a Debug line in
the console, such as `debug pause brain.lua:12 low metal`, and a line on
standard error, `brain lab: pause of seat 1 at tick 120: brain.lua:12 low
metal`.

**Ignore pauses**, the switch on the clock strip beside Pause and Step,
runs the match past every call; each still writes its console line, and
standard error says `brain lab: ran past a pause of seat 1 …`. Brain Lab
keeps the switch in your preferences. When the debugger arrives the same
switch will run past its breakpoints too. A [replay](#replay-to-here) runs past
the calls it meets again on its way to its tick.

A pause is the clock's own pause, so the match plays the same whether
its pauses stop it or not, and a replay reaches the same state either
way. Outside Brain Lab the call does nothing.

### The editor

**Editor** on the clock strip, or **E**, opens the editor on a seat's
brain: the seat whose view shows, or else the first seat a brain plays.
It lies between the seat bar and the dock, left of the unit inspector.
The brain's files are listed on its left, each folder's part of a path
quieter than the name; a click on one shows it, and the file shown is
marked as Settings marks its open section, with the accent's bar at its
left. The lines show with their numbers and in Lua's colours:
keywords, the names a brain is given (`brain`, `me`, `game` and the
libraries), strings, numbers and comments, in the colours the key editor
gives its categories. The kit has no monospaced font, so each space of a
line's indentation is as wide as a figure and the indentation lines up.
The caret's line is banded,
the words Find found are marked, and a scroll bar at the right shows
where the lines shown lie in the file. The gutter left of the numbers
holds a strip kept for the debugger's breakpoints, where the lines of the
[pauses](#pauses) that stopped the match are marked, and the fold marks.

The editor opens with the keys left to the match, so **E** closes it
again and **R** [reloads](#reload). A click in the lines puts the caret
there and gives them the keys: typing, Enter (which keeps the line's
indent), Tab, the arrows, Page Up and Page Down, Home and End, Ctrl+Home
and Ctrl+End, Backspace and Delete, and Ctrl+V to paste (Cmd on a Mac).
Brain Lab's own keys type while they have them. A frame round the lines
and a clear caret show it, and the line under the lines says Escape
gives the keys back; Escape does, and so does a click on the battlefield
or elsewhere on the panels. A changed file's name has a `*` after it.
Ctrl+F, or a click in **Find**, puts the keys there: Enter or **Next**
finds the words after the caret, Shift+Enter or **Previous** those
before, and F3 finds again; case is not minded. The words found are
marked, scrolled into view and taken out of a folded block, while the
keys stay in Find. **Save**, or Ctrl+S, writes the file
and checks a Lua file's syntax as a seat would load it: a mistake's line
is marked red, and the line under the lines names the file, the line and
what is wrong. A file opened with a mistake is marked as it opens.
Its **×**, or **E**, closes the editor; its files stay open, with their
changes, for when it opens on the same brain again. Its **−** collapses
it to its title band, so the battlefield shows under it while it stays
open, and **+** shows its lines again.

Lua's blocks fold: a function, an `if` (and each `elseif` or `else` on
its own), a `for` or `while` loop, a `do` block, a `repeat`, a table of
more than one line, and a long comment or string. A fold mark in the
gutter, pointing down, stands by each block's first line; a press on it
folds the block, and the block shows as its first line with a `…` marker
and the words it ends with, such as `function hooks.start(game, me,
saved) … end`, its mark pointing right. A press on that mark unfolds it.
Ctrl+Shift+[ (Cmd+Shift+[ on a Mac) folds the innermost block the caret
is in, and again the block round it; Ctrl+Shift+] unfolds the folded
block on the caret's line; Ctrl+Shift+\ unfolds every block. The arrows,
the page keys and the wheel pass over a folded block as one line, and an
edit that would reach into one, or Find landing in one, unfolds it. A
fold stays with its block through saves, lines added or taken away above
it, and changes made in another editor, for as long as the block is
there.

A brain played from a folder is edited in that folder. An installed
brain is never edited where it is installed: the editor copies it to
`Brains/Workbench/<id>` in your own folder first, unless a copy is
there already, and edits the copy. From then on the setup's seats of
that brain play the copy, which keeps the brain's id; the installed
brain, its Library entry and Classic's fingerprint stay as they were.
In Brain Lab, a Workbench copy of Classic keeps Classic's own calls
(`brain.shared_random`, `brain.setup_random` and `unit:stance`'s direct
write) after you change it, so an edited Classic plays on. The first time
a changed copy uses one, the console says it is Classic's alone: outside
Brain Lab a brain draws `brain.random` instead, and leaves `direct` out
of a stance. Delete the copy's folder to start again from the installed
brain. The Library does not list the Workbench.

The running match goes on with the code it started with until you
reload.

### Reload

Brain Lab looks at the folder each seat's brain plays from twice a
second. When its files differ from those the seat's code was last loaded
from, at the match's start or its last reload, after a save in the
editor or in another editor, **Reload brain** lights up. A replay seats
older code but compares the files with the same, so it lights nothing
unless they changed. It, or **R**, reloads each such seat before the next tick: the
running code's `save()` is called, the folder's code is loaded as a new
seat, and its `start(game, me, saved)` receives what `save` returned.
The match then plays on with the new code. What a reload keeps and starts
again is the same as for a [saved game](#saves-and-recordings): the
saved value, not the timers or the brain's own random stream; the seat's
orders and refusals over the match count on. A brain that had stopped
starts again with nil. New code that does not load, or whose `fits` or
`start` fails, leaves the seat to the built-in player, and its mistake
is a stop in the console, whose line opens the editor there. A file
changed in another editor is read into the editor too, unless you have
changed it there yourself, and then the editor says so and keeps your
changes.

A reload changes the match: from the first reload on, it no longer
repeats from its setup. The clock strip says "Changed by a reload at
tick" and the first reload's tick, the timeline marks each reload, and
the report on standard error has a line for each
(`brain lab: reload seat 1 at tick 900: …`) and, before the end line,
`brain lab: changed by a reload at tick 900; reloads 1@900`.

### Replay to here

Brains repeat themselves on one machine, so Brain Lab can play a match
again from tick 0 to any tick, as fast as the machine plays, and stop
there, just before the moment you want to study. A run to a tick the
match has passed, from **Run to tick** or a press on the timeline, does
that; the clock reads "Replaying to tick" while it plays. The camera, the
seat whose view shows and the console's filters stay as you left them.

A replay plays the match you watched, not the setup as it is now: the
seed it played, the code each seat started with, as it was read when the
match was built, and each reload made again at its tick with the code it
loaded then. So a replay reaches the state the match had at that tick,
reloads included, even after you have edited the files since. A reload
you make in a replay, before the tick of a later one, replaces the
reloads the replay had still to make: the match goes on from there
another way. **Restart** is the other way back: it plays the setup from
tick 0 with each brain's code as its folder holds it now, with no reload,
a match that repeats from its setup again.

### Brain Lab's keys

These answer only in a Brain Lab match.

| Command | Default keys | Action |
| --- | --- | --- |
| Pause or run on | `K` | `watch.lab-pause` |
| Step one tick | `.` | `watch.lab-step` |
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

The game's own **Pause** key pauses a Brain Lab match too. Holding `.`
keeps stepping.

The match ends when one team, or one seat with no team, has units left,
or when the game's own victory rule ends it, and the end-of-game screen
follows. The game prints a line such as
`brain lab: end tick 18342 winner 1,3 reason last-standing` on standard
error. Your own
skirmish setup is as you left it.

## From the command line

Seating a brain, playing two brains against each other, starting a
Brain Lab match from a setup file, and writing a trace or a record are
[the command line](command-line.md).
`--computer-player` takes an installed brain's id.
`--brain-match` also accepts a folder.
`--open` accepts a `.oabrain` file, beside the other packages. It asks
before it installs ([Getting one](#getting-one)), so a run nobody
watches, such as one on SDL's `dummy` video driver, refuses the file
with status 1 and names it.
