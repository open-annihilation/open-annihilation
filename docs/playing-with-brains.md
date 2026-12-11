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
player". **<** and **>** step through the skirmish maps; the map's line
says how many players it has room for. **-** and **+** set from 2 to 10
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
seat bar shows that seat's view, with its sight, radar and resources,
and **Whole map** at the top of the bar shows the whole map again.
**Tab** steps to the next seat's view, then back to the whole map;
**Shift+Tab** steps back, and **Q** shows the whole map. A click on a
unit shows it in the [unit inspector](#the-unit-inspector), and a
double-click also keeps it in the middle. Nothing you click or press
selects a seat's unit or gives it an order. The game speed works
as in a skirmish, and **Restart** in the game menu plays the same setup
again. A Brain Lab match is not saved.

### The panels

Three panels lie over the battlefield, and a fourth, the
[unit inspector](#the-unit-inspector), while a unit is inspected.
**F10** hides them and shows them again.

The seat bar runs across the top, one row a seat in the seat's colour:
the seat's number and player, then **Metal** and **Energy** stored,
**Units** (nanoframes included), **Army** (what the seat's finished units
that move cost in metal), **Orders** given this tick, **Refused** orders
since the start, **Instructions** the brain used this tick against the
2,000,000 a tick allows, **Bank** (the instructions the brain's bank
holds, in percent of the most it may hold) and **Lua memory**. The
built-in player has no instructions, bank or memory, and a brain that
has stopped none either: those cells read `-`. A stopped brain's name
turns red and a red mark ends its row.

The dock along the bottom holds the clock, the console and the timeline.

The clock: **Pause** pauses the match and **Resume** lets it run on.
**Step** pauses it and plays one tick. Type a tick into **Run to tick**
and press **Run** or Enter: the match pauses and plays on to that tick
as fast as it can, then stays paused there. A tick the match has
already passed is refused; going back waits for a later Brain Lab. The
line beside them reads the tick, and whether the match is paused or
running to a tick.

The console shows every seat's lines, newest at the bottom, each with
its tick and its seat: what a brain printed (**Prints**), the hooks it
was called on (**Calls**), the orders each seat gave (**Orders**), the
orders the engine refused and why (**Refused**), `brain.section` labels
(**Sections**), the random draws (**Draws**), a brain's stop with its
traceback under it (**Stops**), and the shapes a brain drew
(**Debug**, [below](#drawing)). The lines other than prints and stops
are the [brain log](command-line.md#--brain-trace-and---brain-record); a
built-in seat writes its orders, sections and draws there too. The
kind buttons show and hide each kind; Calls, Draws and Debug start
hidden. The
numbered buttons show and hide each seat, and **All seats** shows every
seat. The wheel scrolls back; scrolled to the bottom, the console
follows the newest line. Each seat keeps its newest 1,024 lines of each
kind.

The timeline graphs each seat's metal, energy, units and instructions
a tick, from the match's start to now, in the seat's colour; the
number at a graph's right is its top. The strip above the graphs marks
a brain's stop in red, a tick with refused orders in amber, and a
`brain.section` a seat entered that its turn before did not have in
blue, for the seats the console shows. A stop's tick also runs down
every graph. Running the match back to a mark waits for a later Brain
Lab.

What the console and the timeline read leaves the match as it is: the
lines are the brain log `--brain-trace` writes, which changes no result,
and the rest is read from the match after each tick. The panels step
aside while the game menu is open and in photo mode.

### The unit inspector

Click any seat's unit to show it in the unit inspector; a click on
another unit shows that one, and **Close** closes it. The inspected unit
has the box a selected unit has. The inspector is a column at the right
under the seat bar: in a big enough window it runs down to the bottom
and the dock narrows beside it, and in a small one it stops above the
dock. The wheel scrolls it, and the number at its bottom right counts
the rows below.

Its title is the unit's number (its slot, the number the brain log and
the brain API give it), its name and its type. Under the title:

- **Owner**, **Health** (its hit points and the most its type has),
  **Built** while it is a nanoframe, **Position** (x, height and z in
  map pixels, and its heading in degrees), **Stance** (its standing move
  and fire orders, in `unit:stance`'s words) and **Flags**: `live`,
  `death-pending`, `structure`, `has-weapons`, `air-base`,
  `not-selectable`, `contact` (on radar or in sight), `jammed`,
  `cloak-running`, `cloak-locked`, `active`, `cloaked`, its script's
  `build-stance`, `busy`, `yard-open` and `bugger-off`, and `carried`.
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
  ones in amber.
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
`--open` accepts a `.oabrain` file, beside the other packages.
