# Controls

The keys a match answers, beyond the buttons on the order panel, and the
keyboard on the original menus. Every key named here can be moved in the
[key editor](keys.md#the-key-editor). The chapter is
[Keys](keys.md).

## Photo mode

[Photo mode](photo-mode.md) shows the battlefield alone, from the place you
were looking, and puts that place back when you leave. F9 opens it. F9 and
Escape each leave it. Every photo command can be moved, and the key editor
lists them under Photo mode. The game menu leaves it first, then opens.
Primary+/ (Ctrl+/, or Cmd+/ on a Mac) opens the keys panel while photo mode
is open, titled "Keys in photo mode". EDIT KEYS… leaves photo mode first.
Leaving puts the panel back as it was on entering.

## Keys in a match

Ctrl+/ (Cmd+/ on a Mac) opens a translucent panel beside the side column
listing the keys that work right now: "Keys in photo mode", "Keys while
playing", "Keys while watching", or "Keys while placing a building". The keys are grouped as the
key editor groups them, with the keys a mod's helpers add under "This mod".
A run of numbered keys is shown as a range, such as Ctrl+1…9. The panel
names the layout in use and how many of your own changes it carries, and
the latches and sticky modifiers that are on show as chips in its "On:"
line instead of on the battlefield. EDIT KEYS… opens the key editor, which
pauses a game you play alone. Escape, or Ctrl+/ again, closes the panel.
The match keeps running underneath, and a click or a key the panel does not
use goes to the match. With **Move overlays** on,
[Arrange overlays](#arrange-overlays) puts the panel elsewhere on the
battlefield.

With **Show keys on buttons** on (Settings › Controls; it is off by
default, so the game's own panel looks as it always has), each order button
wears its key in its top right corner and each build cell its key in its
bottom left. An order button's underlined letter, where its caption has
one, is the letter that presses it, so a key you move leaves no line under
the old letter. Turn **Show keys on buttons** off again to take the badges
away. The panel's own key is **Keys overlay**
(`ui.keys-overlay`), Primary+/ by default (Cmd+/ on a Mac), and it moves
in the editor.

Resting the pointer on an order button shows the order's name in the
bottom panel. The next line shows its description and key. A build button's
cost line ends with its cell's key when that cell has one. With the in-game
menu open, moving the pointer to the top or bottom bar keeps the last
unit's name, health and task in view. Moving it onto the menu clears
the readout. While you place
a building that can turn, the hint beside it is made from the rotate key and
the wheel you have bound, such as "Press /, or Alt+wheel, to rotate".

## The key editor

Edit keys… on the key layout card in Settings › Controls, EDIT KEYS… on
the keys panel and in the Library, and CHOOSE… beside Hold keys that latch
open the key editor. It shows every key and button the game answers, and
lets you change them. It has three tabs: **Commands**, **Keyboard** and
**Mouse**. Every command it lists moves here.
[Keys](keys.md#the-key-editor) is the full account.

**Commands** opens on Common commands, the two dozen commands players
change first (Attack, Move, Stop, Patrol, Guard, Repair, Reclaim and the
rest), each with its area beside it. The other areas follow, and All
actions, every one, comes last. The filters are All, Changed, Clashes,
Unbound and Latchable. Typing in the search finds commands by their names,
descriptions, areas and 3.1c's own order words; in Common commands it
searches every action, the common ones first. A row shows the command,
Changed while your edits name it, and its keys. The chosen command's
details sit beside the list, or, at Compact, on a page of their own that
‹ leaves: what it does and where it works, each key with **Change…** and
a mark that removes it, **+ Add a key**, More options (Latch and Hold to
confirm where the command allows them, and Find on keyboard), and at the
foot where its keys come from, with **Reset**.

**Find by key**, beside the search, listens for a key as the editor does
when you change one, then lists every command on that key, in every place
it works, each with Open ›, which shows that command in the list. It
changes nothing. Escape tapped closes it; Escape held for a second looks
Escape itself up.

### Changing a key

Change… or + Add a key opens "New key for {command}" and listens: press
the key, with its modifiers, or a mouse button or a wheel turn in the well.
Escape tapped cancels; held for a second it binds Escape. Once the key is
heard, a line under the well says what it would do:

- "Ctrl+Q is free while playing", and **Use Ctrl+Q for {command}**
  writes it;
- "Ctrl+B is in use while playing", with the commands that use it, and
  **Choose what happens…** opens the clash question;
- or why that key cannot be used.

A click in the well listens again. More options holds **Same place on
every keyboard**, which binds the key by where it sits rather than by its
letter, and how it acts: a press, a double press or a hold.

The clash question, "Ctrl+B is already in use", lists each way out with
what it leaves on both commands: **Move it to {command}**, and **Swap
them** when you are changing a key that is already bound. A press on a way
out only marks it; the button named after it writes it. **Choose another
key** listens again, and **Cancel** changes nothing. A clash already in
your edits, after a paste for example, shows on the command's details as
"{key} does two things", with **Settle…**, which opens the same question
with Keep it for this command and Keep it for the other. While a clash
stands, Save changes waits.

### The keyboard and the mouse

**Keyboard** draws your keyboard, ANSI, ISO or JIS, from the system or the
choice beside it, each key with its legend as your keyboard prints it and
tinted by its area; the legend under the picture names the tints. Holding
Shift, Ctrl, Alt or Cmd shows that layer. A click on a key, or Enter on
it, only shows what it does, in the inspector beside the picture (under it
at Compact): what the key does in each place, **Change {command}'s
key…**, and **Use {key} for {command}…** for the command chosen in the
list. Both open the change and wait for its button. **Show as list** lists
every key that does something in that layer, and Show keyboard brings the
picture back.

**Mouse** draws the buttons and the wheel with what each does in each
place, and whether clicks give orders with the right or the left button.
A click on a button, or on a role, opens the change for it.

In Total Annihilation's left-click interface, **Select** and **Command**
share the left button by default. If you give **Command** its own button,
use that button for the order under the pointer. **Select** still picks
units, draws a selection box and confirms an order you have already chosen.
Hold Ctrl and click with **Select** to force an attack.

### Your edits

Every change is an edit: the footer counts them ("2 unsaved edits") beside
**Undo**, which takes the last one back, as Ctrl+Z does (Cmd+Z on a Mac)
while the search is not being typed in. **More** holds two groups under
their headings: Layouts (Import New Layout…, Clone as New Layout…, Rename
and Describe… on a layout other than OA default, and Restore Defaults)
and Sharing (Share My Custom Keys… and Paste Someone's Layout…). At
Compact the layouts come first. **Save changes**
keeps the edits. **Cancel**, the close mark or Escape with edits not saved
asks "Save your edit before closing?" with **Save**, **Discard** and
**Keep editing**; while a clash holds Save back it offers Discard and Keep
editing only. Nothing you press in the keyboard, the inspector, Find by key
or the clash question changes a key until its own button writes it.

## Arrange overlays

OA's overlays stand where the game puts them unless you turn on **Move
overlays** in Settings › Accessibility (it is off by default). The
overlays are the keys panel (Ctrl+/, **Keys overlay**, `ui.keys-overlay`,
which moves in the editor), the chat line that stands over the
battlefield while the touch controls are on or while the line you type is
taller than the TALK field, and the chips that show latches and sticky
modifiers. With Move overlays on, they stand where you put them; turned
off, they go back where the game puts them, and your places are kept for
when you turn it on again.

**Arrange…**, on **Overlay places** under Move overlays, can be pressed
while Move overlays is on, on the main menu or in a match (the in-game
menu's **OA Settings** opens Settings). It opens a picture of the match,
drawn plainly: the side panel, the top bar, the bottom bar and the
battlefield, as they stand at your window's size. On it the keys panel
shows a few keys, the chat line a line being typed, and the chips a
latched QUEUE, each with a handle and its name, and a card with
**Reset**, **Cancel** and **Done**.

Drag a handle to move its overlay. It lands on an 8-point grid, measured
from the nearest edge of the battlefield or from its middle, and an
overlay always stays whole on the battlefield, never over the side
panel. Tab moves between the handles, Reset, Cancel and Done; an arrow key
moves the focused handle 8 points, 32 with Shift. A double-click on a
handle puts that overlay back where it stands by itself. **Reset** puts
every overlay back. **Done** keeps the places and goes back to Settings;
**Cancel**, or Escape, puts them back as they were when the picture
opened. The chat line moves only up and down: it keeps the battlefield's
width.

Each place is kept for the layout in use, Compact, Regular or Large
([Interface size](settings.md#user-interface)), so a 1280x720 and a
1920x1080 window share their places and a 640x480 window keeps its own.
The places are kept in your preferences as
`open-annihilation.overlay.<overlay>.<layout>`, where the overlay is
`keys-overlay`, `chat-line` or `latch-chips` and the layout `compact`,
`regular` or `large`, with values such as `l16,b8` (16 points from the
left, 8 from the bottom). Reset window positions, in Settings, leaves
them alone.

## Pause and the game menu

**Pause** (`game.pause`) toggles the simulation pause. Its keys are Pause
and Ctrl+Pause, and they move in the editor. On a Mac, Cmd+P does the same
during a match, without needing a Pause key.

In Total Annihilation, loading a saved game resumes play immediately,
even if you saved while paused. Restart starts the battle running too.

**Game menu** (`game.menu`) is F2 and Ctrl+F2, and it moves in the editor.
F2 opens the game menu; Mac keyboards may require Fn+F2. In a local match,
Resume or another press of F2 closes the menu and resumes the simulation,
including a pause set with Pause or Cmd+P. In a shared match, closing the
menu leaves the synchronized pause unchanged; use Pause or Cmd+P to toggle
it.

In a game you play alone, Tab (`select.next-primary`) makes the next
selected unit primary. Shift+Tab goes back one. In a shared game Tab
opens the allies menu (`game.team-menu`). An alliance counts only once
both players have allied each other: until the other player allies back,
each side's units stay enemies to the other's, to attack and to fire back
at. H opens Share. Escape or a controller's B closes Share without giving
anything away. The battle keeps running.

A white frame marks one button of the game menu, Resume as it opens. The
arrow keys move the frame at once, and Space presses the button it is on.
A press moves the frame to the button pressed, and when the window that
button opened closes, the frame is still there. Return presses the menu's
own default, Resume, wherever the frame is.

Each button answers the letter it underlines, and no other. On the pages of
Options the letters differ: Cancel is A on Sound and Visuals and C on
Interface, where OK is K. The right mouse button presses a button as the
left one does. The wheel moves the slider or list under the pointer, and the
battle behind the menu keeps its view.

Tab and Shift+Tab move through the game menu and the options it opens, and
show the focus ring. The first item is already focused, with no ring, and
the first Tab moves on to the next. The arrow keys then move the ring, and
Left and Right step a slider. While the ring shows, Return presses the
focused control and hides the ring. Escape resumes.

In the lists of Load Game and Save Game a press picks a game, with either
mouse button, and Up and Down go on from there. A double press loads that
game or saves over it, as OK does. In Load Game, Space loads it too.

**Focus the panel's buttons** (`ui.hud-focus`) is unbound. During a match
F6 is Go to bookmark 2, and there is no free chord, so bind this in the
editor if you want it. While it is on, Tab and Shift+Tab move a ring over
the order buttons and the build page. The arrows move that ring once it is
showing. Return presses the focused button and hides the ring. Escape, or
the action again, returns to the battlefield. Until the ring shows, every
other key does what it does today. The build cells stay unbound. In a
Kingdoms battle the same keys move through the order buttons and the build
buttons on screen. A layout that moves
Tab, the arrows, Return or Escape does not move that focus: those keys do,
while it is on.
[Accessibility](accessibility.md#the-keyboard) is the same account for
every screen.

**Back** (`game.back`) is Escape and Ctrl+Escape, and it moves in the
editor. Escape still closes the chat line and Open Annihilation's own
screens, which that binding cannot take away
([Escape's one fixed job](keys.md#escapes-one-fixed-job)). Escape first
cancels an armed command, then clears the selection. With
**Escape opens the game menu** on under Settings › User Interface, as it is by
default, another press opens the game menu when there is nothing left to
cancel. Kingdoms takes Escape in the same order. Escape
closes the open game menu as Resume does. Canceling a surrender dialog or
closing a team panel does not clear an explicit simulation pause.

Closing the window during a match, with its close button, Alt+F4 or the
system's quit (Cmd+Q on a Mac), asks whether to surrender and exit. Enter
(**Accept**, `ui.menu-accept`), or a controller's A, answers Yes there, and
Escape answers No; asked over the game menu, Yes shows the focus. The same
question asked from the game menu's Exit focuses No, and Enter and Escape
both answer No, as in 3.1c. With **Hold to confirm** on, in
[Settings › Accessibility](settings.md#accessibility), Yes waits for the
long press, from Enter as from Y.

## Unit information

**Unit info** (`game.unit-info`) is F1 and Ctrl+F1, and **Pin unit**
(`game.pin-unit`) is Shift+F1 and Ctrl+Shift+F1. Both move in the editor.
F1 opens the unit information panel for the build button or the unit under
the pointer: its picture, costs and statistics. OK closes it, with either
mouse button, and so do Enter, Escape and O. As in 3.1c, what drops the
selection closes it too: a box dragged over open ground that selects
nothing, a right click on the battlefield in the left-click interface, and
a left click on open ground in the right-click interface, where a right
click on the battlefield gives the selection its order and the panel stays
open.

While the panel is open it takes the pointer from the side column, as in
3.1c: the side column's buttons and their keys do nothing until it closes.
A click or a drag that starts on the panel is the panel's, so it never
starts a selection box. The battlefield beside the panel, the minimap and
the game's other keys work as usual. The same holds with touch controls and
a gamepad.

## The 3D camera

**Orbit camera** (`pointer.camera-orbit`) is Alt with the left button, and
Alt with the middle button. **Pan camera** (`pointer.camera-pan`) is
Alt+Shift and the left button. **Classic view** (`camera.classic-view`) is
Alt and the place of the R key, and **Unlocked camera** (`camera.unlocked`)
is Alt and the place of the U key. Each moves in the editor.

With **Allow Full 3D Mode** on under Settings > Graphics and Full hardware
acceleration, Alt and a left drag on the battlefield turns the camera
about the point under the pointer (Option on a Mac), and Alt, Shift and a
left drag pans it. Alt and a middle drag turns it too, and in the rotated
view a middle drag pans while **Middle-click pans** is on. Alt+R puts the
classic view back and keeps the middle of the view where it is, and Alt+U
turns **Unlocked Camera** on or off. While an order or a building is armed,
Alt and a click places it unsnapped instead. The rotated view needs a graphics card SDL can draw on through
Metal or Vulkan ([Graphics](settings.md#graphics)); with Hardware
acceleration Off or Basic, or where neither can be used, Alt and its drags
and keys keep their classic use.

**Invert 3D camera pan** and **Invert 3D camera rotation**, in
[Settings › Controls](settings.md#controls), turn those drags round: a pan
drag then moves the view the way the pointer goes instead of pulling the
ground along, and an orbit drag turns and tilts the camera the other way.
**Invert mouse zoom** turns the wheel's zoom round, in the rotated view and
the classic one. All three are off by default, and the keys, the window's
edges, touch and a controller keep their way.

## Groups

Storing a group is `group.assign-1` through `group.assign-9`: Ctrl and
that digit's place, and the keypad. Selecting one is `group.select-1`
through `group.select-9`, Alt and the digit. Adding one is `group.add-1`
through `group.add-9`. **Follow** (`camera.follow`) is T, and **Centre**
(`camera.centre`) is Home. Each moves in the editor. Ctrl and a digit
from 1 to 9 stores the selection in that group. Alt and
the digit selects the group. **Number keys select groups**, in the key
editor, is 3.1c's SwitchAlt (`+switchalt`): with it on, the digit alone
selects the group and Alt and the digit picks a build button.

A press selects the group, or adds it when Shift is held, and leaves the
view where it is. Two presses of the same group's key back to back, within
the double-press time (Settings › Accessibility › Double press) and with no
other key between, also centre the view on the group. **Group keys centre
the view**, in Settings › Controls, changes that: On a double press is the
default, Never leaves the view, and On every press centres it when the
group is already exactly the selection, however long after the last press,
which is what 0.8.6 did. 3.1c leaves the view where it is on a first press
and on a second. The view goes to the average of the places the units are
drawn, and the camera does not start following a unit. T follows the
selection. Home centres on the selected unit and does not follow it.

Ctrl+C, T, N, F3 and Home each show the unit they go to in the middle of the
battlefield, on high ground as on low. In Total Annihilation 3.1c, F3 alone
leaves a unit on high ground a little above the middle.

The view can be moved while the game is paused: the arrow keys, the screen's
edges, Ctrl+C and T all move it, so you can look round before you go on. In
3.1c only the minimap moves it then.

A gamepad's group buttons centre on the group when it is already exactly
the selection. With the groups grip held, a tap selects the group and a
second tap centres on it. See [controllers.md](controllers.md).

## Queueing with Shift

**Queue** (`order.queue-modifier`) is Shift by default, and it moves in
the editor. An order given with Shift held joins the end of the selected units'
queues. An order armed from its button, or a building being placed, stays
armed for the next click while Shift is held. Letting Shift go returns to
the default order, as in 3.1c: the next click gives the default order, and
with the left-click interface one right click drops the selection. An
order armed with none given yet stays armed when Shift is let go.

While Shift is held, the selected builders' queues show on the battlefield:
the paths, the targets and a box for each queued building, closing in on its
site over its first moments. The box is two bands of colour on each side. At
zoom 1 each is a pixel wide, as in 3.1c. Zoomed in each is as many pixels wide
as the zoom, as the outline of a building being placed is, so the box stays
solid; in the 3D view on a window taller than 480 pixels each is at least as
many pixels wide as the window is tall over 480.

A layout can list that hold so a tap of Shift latches it. The next orders
join the queue without Shift held down, and a chip at the top of the
battlefield, or with Move overlays on where [Arrange overlays](#arrange-overlays) put the chips,
reads QUEUE · latched until Shift is tapped again. The same row
shows each other latched hold, and, with Sticky modifiers on, a tapped
Shift, Ctrl or Alt. The pointer over a chip shows the arrow, and a click
on a chip does nothing: the ground and units under it take no order or
selection from it. Losing the window clears every latch and sticky
modifier, including a QUEUE latched from the touch controls.

## Helping a factory

**Guard** (`order.guard`) is G by default, and it moves in the editor. To
keep a builder helping a factory, select the builder, press G (or DEFEND
on the order panel) and click the factory. A guarding builder, whether a
construction vehicle, a construction aircraft or a commander, helps build
each unit the factory starts, one after another, repairs the factory when
it is damaged, and stays with it until you give it another order.

A click on the unit the factory is building helps build that one unit, as
in 3.1c: when it is finished the builder stops, and it does not go on to
the next unit in the factory's queue. Over the middle of a working
factory the pointer is on the unit being built, since in the classic view
the smaller of two units under the pointer is the one it picks: the
left-click interface shows the repair cursor there. In the right-click
interface a right click there also helps build that unit only, and a right
click on the factory itself, away from the unit, gives Guard while the
factory is undamaged; a damaged factory is repaired instead, and the
builder stops once it is whole.

## The window's edge

**Edge scrolling**, in [Settings › Accessibility](settings.md#accessibility),
is on by default. Turned off, the view does not scroll while the pointer
rests at the window's edge. The arrow keys, and the touch controls' edge
band while a drag is held, keep moving the view.
[Keys](keys.md#accessibility) lists it with the other helpers.

**Window edge**, under Settings > Controls, decides what a window does with
the pointer while a match's battlefield shows. It has three ways: Capture,
Sticky and Free. Full screen keeps the pointer on the screen whichever is
chosen.

**Capture**, the default, keeps the pointer in the window while you play.
No push and no flick takes it out, so it rests on the last pixel of every
edge and the view edge-scrolls there, as it does in full screen. The game
asks the system to confine it: the window server keeps it in the window on
macOS, the cursor clip on Windows, a pointer grab on X11 and the pointer
constraint on Wayland. The pointer is free again:

- in the game menu, Settings and the other panels it opens, and on the
  pause screen;
- after you press Escape, until you click the battlefield again;
- in Open Annihilation's own menus and setup, and outside a match;
- when the window loses the focus, with Alt+Tab, Command+Tab or a dialog
  of the system's.

A click on the battlefield captures it again. After the window lost the
focus, that first click only brings the window back: it selects nothing and
gives no order, and its release does nothing either. After Escape the click
captures the pointer and acts as any click does. Closing the game menu with
Resume, or the game going on after a pause, captures the pointer again
while it is over the window.

While the window is away, a campaign mission or a skirmish against
computer players also pauses, with the game's paused title: **When the
window loses focus**, under Settings > Controls, is Pause single player by
default. The game goes on by itself half a second after the window has the
focus again, so the click that brings it back finds the game still paused;
a pause you chose yourself, with the Pause key or the game menu, stays.
Choose Keep playing to let the game play on while you are away. A
multiplayer game never pauses. See [the setting](settings.md#controls).

**Sticky** keeps the pointer on the window's edges, as firmly as **Edge
stickiness**, the slider under Window edge, says. It rests on the last
pixel and the view scrolls. A firm push outward, or arriving at the edge
quickly, lets it leave. After that it is held again only once it has come
back in and moved about 24 points away from the edges. Motion along an edge
does not let it go. Menus, the pause screen and a window without the focus
leave the pointer free, as they do with Capture.

**Free** leaves a window's edge as the game always did.

### Edge stickiness

Edge stickiness runs from 0.0 to 5.0 in steps of 0.1, 1.0 by default. It is
used only by Sticky: with Capture or Free the slider is greyed and says
Needs Sticky, and keeps its value for when Sticky is chosen again. At 1.0 a
push of about 300 points past an edge within half a second lets the pointer
go, and so does arriving at the edge at about 6250 points a second, 625
points in the last tenth of a second. An ordinary fast move toward the
edge during play stays held; a deliberate shove leaves. Both distances
grow with the level: 2.0 needs twice as much, 5.0 five times as much, and
at 0.0 the edge never holds, as with Free.

On macOS, Windows and X11 a sticky edge leaves the pointer free to move.
When it crosses an edge the game puts it back on that edge's last pixel and
reads how far past the edge the desktop pointer had gone. That distance adds
up while the push continues, and once it reaches the push the game stops
putting the pointer back until it has come in from the edge. Resting on the
edge adds nothing, so the view keeps scrolling.

On Wayland a program cannot place the pointer, so the game confines it to
the window while a sticky edge should hold. The flick is the approach: the
movement toward an edge over the last tenth of a second, including the
movement before the pointer reached the edge. A slow arrival stays held and
the view scrolls.

## Panning

**Pan** (`pointer.pan`) is the middle button by default, and it moves in
the editor. Clear the binding to stop the middle button from panning.
With the default binding, a middle click on the battlefield starts a pan.
A mark stays where you clicked. The view scrolls towards the pointer. Close
to the mark the view stays still. Further away it speeds up, up to the
game's Scroll speed, and the pointer shows the way. Another mouse button, a
turn of the wheel, any key or leaving the window stops the pan, and that
press or key does nothing else. A middle press that moves before you
release it pans while you hold it and stops when you let go.

It does not start while the allied whiteboard is in use, in the menus, or
on the panels. Settings > Controls, **Middle-click pans**, turns it off.

## The minimap

As in 3.1c, the button that gives orders gives them on the minimap too,
at the point you click, and the view stays where it is: with the
right-click interface a right click there sends the selected units to
that point. The other button moves the view: a press there takes the view
to that point, and held, it scrolls the view with the pointer until you
let go. With an order armed, the minimap takes clicks as orders.

**Minimap scroll** (`pointer.minimap-scroll`) and **Minimap jump**
(`pointer.minimap-jump`) are those view buttons, the left one by default,
or the right one with the left-click interface, and both move in the
editor's Mouse tab: a jump only moves the view, without the scroll. Bound
to another button, that button moves the view instead.
[Keys](keys.md#pointer) has the details.

## The original menus

These are the menus the game has always had: the main menu, Single player,
a new campaign, Any mission, Load game, the skirmish setup, map selection,
Options and its Sound, Visuals, Speeds and Music pages, the briefing, and
the campaign's end. Nothing new is drawn. The lit outline a control already
had stays that outline, and it still moves with the focus.

A screen opens on the control it has always opened on, and no focus ring is
drawn. Tab moves to the next control in the order below, and Shift+Tab to
the previous one, and the ring appears on the control they land on. The
first Tab leaves the control the screen opened on. The Sound, Visuals,
Interface and Music pages open on OK. The main menu reports Single player
as focused and draws nothing new; the first Tab leaves it for the next
control and the ring appears there. Tab and Shift+Tab wrap at the ends of
the order.

A button you press, with the mouse or by its letter, takes the focus and
keeps the lit outline after you let go, as in 3.1c. Select Map, Load Game
and the Options open over the screen you were on, and when they close the
outline is where you left it. The main menu lights no outline this way.

Before you press Tab, Enter presses the screen's default button. On the
main menu it opens Single player. On New Campaign it opens the briefing,
and on Skirmish it starts the battle. On a page of Options it closes that
page and leaves Options open. Escape on Options or any of its pages saves
the changes and closes Options with the same click as OK. Cancel discards
the changes. On other menus Escape goes back with the sound of Previous
Menu. While the picture of a won mission shows, or the score bars count up,
Escape goes straight to the results. Escape on a mission's results returns
to the main menu. It does nothing on the main menu itself or on skirmish
and multiplayer scores. After a campaign's last mission the ending still
plays. In Kingdoms, Escape under **Victory** or **Defeat** opens the
results at once, and the next Escape chooses **Main Menu**. On the results
of a campaign's last chapter it plays the ending first.

After Tab, Enter presses the focused button and hides the ring. If you stay
on that screen, another Enter presses the same button. Moving the pointer
gives Enter back to the screen. On a control without a button action, Enter
uses the screen's default. Space presses the focused button without hiding
the ring, and before Tab the button that holds the lit outline: Single
player on the main menu, Select on Select Connection, Next on Create New
Game. On a list of campaigns, missions, maps or saved unit lists it does
what Enter does there. The arrows move between controls by position. An underlined letter
presses its button unless you're typing in a text box.
[Accessibility](accessibility.md#the-focus-ring) says how the ring works
on these screens and the others.

On the main menu, Tab walks Single player, Multiplayer, Intro and Exit, then
the Library and Settings. While the update pill shows, it comes after
Settings. While the menu's strip is drawn, its buttons stand in for those
four and Enter sits between the columns, with Credits after Enter: Single
player, Multiplayer, Enter, Credits, Intro and Exit, then the Library,
Settings and the pill. In button mode the plate's Enter comes after Exit,
and the menu's own Credits comes after that Enter, ringed where that
control is drawn. The letter under Enter still enters.
Tab and Shift+Tab reach that order before an extension's window. Once the
ring is showing, the arrows move by place and include those stops, and so
do Enter and Space: they press the stop the ring is on. With the ring
hidden, the strip keeps the keys it has always taken.

On the other screens Tab reads the screen:

- **Single player.** Down the column: New Campaign, Skirmish, Options, Load
  Game, Previous Menu. Any Mission, when it can take the keyboard, is a
  column of its own to the right and comes after that column.
- **A new campaign, and Any mission.** The side, then the campaign list and
  the mission list, then the difficulty, Mutators, the brain seat, Start and
  Previous Menu. Both buttons open the same screen. A double-click on a
  campaign only picks it; Start, or a double-click on a mission, opens the
  briefing of the mission picked.
- **Load game.** The list of saved games, the name, Load, Delete, Cancel.
  Enter on the list, the name or Load loads the game, or saves it under
  the name, as it always has. With the ring on Delete or Cancel, Enter
  presses that button.
- **Skirmish.** The rules down their column, then each player row as one
  group (name, side, colour, team, metal, energy, and a computer's brain),
  then Select Map, Mutators, Start and Previous Menu.
- **Map selection.** The map list, then More maps… while that button shows,
  then Load, then Previous Menu. Enter on the list chooses the highlighted
  map and closes Select Map, just like a double-click. This works from the
  moment the list opens, even with the ring hidden.
- **Options, Sound, Visuals, Speeds and Music.** The section buttons, then
  that page's settings. On Music the track buttons are one row.
- **Briefing.** Start, then Back, then No Narration. Page Up and Page Down
  turn the pages, whichever control is focused. Opened from the game menu
  during a mission, Enter and Escape press OK, which goes back to the menu.
- **The campaign's end.** Start, then Main Menu, then the rest of the screen.
  The screen opens on the mission list, so Up and Down pick a mission at
  once, and Left and Right leave the list for the buttons. Page Up and Page
  Down move through the list, whichever control is focused. A click picks a
  mission, a double-click starts it as Start does, and Escape returns to
  the main menu.

A slider changes from the keyboard the same way a drag changes it. Left and
Right move it one step. Page Up and Page Down move it a larger step, a
tenth of its travel and at least one step. Home and End take it to its
ends. On a colour, once the ring is showing, Right cycles it forward and
Left cycles it back, as a click does. On a list, Up and Down move the
selection. That includes the list of saved games, a new campaign's lists
and the map list. While you type a saved game's name, Left, Right, Home
and End stay with the name, as they always have, and every letter goes to
the name wherever the ring is.

The mouse wheel works in the menus of both games. 3.1c's do not answer it.
In Total Annihilation's menus, and on the panels over a paused battle:

- Over a list with a scroll bar, or over that bar, each notch scrolls the
  list three rows. The row you picked stays picked.
- Over a slider each notch moves it one step. Turning the wheel away from
  you raises a slider that lies across and moves an upright one up.
- Over a list whose rows all fit, a grayed slider or anything else, nothing
  scrolls. On Select Map and Any Mission such a turn picks the next map or
  mission instead, except over Any Mission's list of campaigns.

While a mouse button is held the wheel does nothing.

![The map list in both games after seven notches of the mouse wheel over it: Total Annihilation 3.1c on the left still shows the list as it opened, from Metal Heck; Open Annihilation on the right shows it 21 rows further on, from Sail Away, with the same map's picture beside it.](images/controls/menu-wheel.png)

*Seven notches of the wheel over the same list: 3.1c does not answer. In Open Annihilation the list has moved 21 rows, and Metal Heck is still the map selected.*

In both games, click or tap the screen to skip a film, including the
credits. You can also press Escape, Enter, Space, Tab, Backspace or any
key that types a character. Keypad digits and the decimal point work
with Num Lock on. Delete, the arrows and the function keys leave the
film playing.

In Total Annihilation, A, B and Start on a gamepad also skip the film.
In Kingdoms, Alt skips it and gamepad buttons leave it playing.

In the battle room's Unit Restrictions, the wheel scrolls the list of units.
3.1c has only the slider beside it.
