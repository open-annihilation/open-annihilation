# Settings

Open Annihilation adds settings of its own to the game: a few controls, the
unit limit, the language and fonts of the game's text, graphics and the
size of Open Annihilation's own screens, the input helpers, touch and
gamepad controls, downloads, whether Open Annihilation looks for a new
release, whether it keeps a recording of your games and for how long, where
the game keeps your files and which of its file types it opens, and
Developer Mode. The registries packages come from are a tab
of the Library. They live in one dialog, apart from the game's own
options, which stay in 3.1c's Options menu. This page shows each section
of the dialog and says what every setting does, its default, when it takes
effect and when you might change it.

The mod you play is not a setting here: you choose it in
[the Library](library.md#choosing-a-mod), where **Play now** plays a mod
and **Switch off** goes back to the game as 3.1c plays it.

The pictures show each section at its defaults on a Mac, the dialog alone,
unlocked, at Compact drawn at 2× (960 by 648), in the modern look, with
Touch, Controller and Game files listed. They are drawn by
`oa-ui-engine-settings-pictures` with `--modern`
([how to draw them](../src/ui/engine-settings/README.md#the-manuals-pictures)).
A section taller
than the dialog shows its top; Controls, Downloads, System and
Accessibility have a second picture of their end.

## Contents

- [Opening the settings](#opening-the-settings)
- [OK, Cancel and Restore defaults](#ok-cancel-and-restore-defaults)
- [Controls](#controls)
- [Engine Limits](#engine-limits)
- [Language & Text](#language)
- [Graphics](#graphics)
- [What the enhancements cost](#what-the-enhancements-cost)
- [User Interface](#user-interface)
- [Accessibility](#accessibility)
- [Touch](#touch)
- [Controller](#controller)
- [Game files](#game-files)
- [Downloads](#downloads)
- [Updates](#updates)
- [Game Content](#game-content)
- [Replays](#replays)
- [System](#system)
- [Developer](#developer)
- [For one run: the command line](#for-one-run-the-command-line)
- [Where the settings are kept](#where-the-settings-are-kept)

## Opening the settings

The settings open from:

- the **Settings** button, the gears at the bottom right of the main menu,
  right of the **OA** button, which opens [the Library](library.md);
- **SETTINGS…** at the foot of the Library;
- the button under **Resume** in the in-game menu (F2), which shows the
  gears too;
- **Cmd+,** on macOS, or **Settings…** in the application menu;
- **Ctrl+,** on Windows and Linux.

The dialog's header badge is those gears, on the main menu and in a
match. Notices, prompts and the other OA headers keep the app icon, the
plates alone.

On a phone the settings fill the screen, and everything you touch is large
enough for a finger.

A game played alone stays paused while the settings are open. A
multiplayer game keeps running, and the dialog's header says so in amber:
"Shared game - still running".

The column on the left lists the sections in four groups, a thin line
between two, each section with a small picture beside its name:

- what you play with: Controls and Accessibility, then Touch while the
  game has touch controls, and Controller once a gamepad has been used;
- how the game looks: Graphics, User Interface, and Language & Text, with
  Sound after Graphics in Kingdoms;
- what the game holds and fetches: Game files in the main menu on an
  iPhone or an iPad, then Downloads, Updates, Game Content and Replays;
- the computer and the engine: Engine Limits, System and Developer.

At Regular and Large every section fits, except in the Classic look or
where a dialog lists Touch, Controller and Game files all together, where
the list scrolls a little. At Compact, the smallest layout ([Interface size](#user-interface)),
the list scrolls, a thin bar at its right shows where it is, and the open
section's entry stays in view; Developer, at the foot, shows as the list
scrolls to it. Where a section's name in
the language you play in needs the room, the Compact list leaves the
pictures out. While an update downloads, Updates shows its share at its
right, as "41%", and "ready" once it is ready
([Updates](#updates)). A section taller than the dialog, such as Graphics,
scrolls with the mouse wheel, its scroll bar, Page Up, Page Down, Home and
End.

The dialog moves: drag it by its title. It snaps to where it opened, to
the middle of the window and to the window's edges, keeps at least 64
points on screen and its title inside the window, and opens where you left
it the next time, for each layout apart. A double-click on the title puts
it back in the middle, and Alt with an arrow key moves the dialog 8
points, 32 with Shift. On a touch screen, hold the title for a moment,
then drag. The key editor, the Library, the map browser and the mutator
and brain pickers move the same way; notices and questions stay in the
middle. **Reset window positions**, in
[User Interface](#user-interface), puts every window back.

A mod's own options are not here: where a mod's profile turns them on,
Ctrl+F2 in a match opens them in a dialog of their own
([ui.options-dialog](mods/standard-hacks/ui.options-dialog.md)).

To switch games, locate a full game or install a demo, open
[Games in the Library](library.md#games) with the **OA button** on either
game's main menu. The gears beside it open Settings. Each game remembers its own folder. Both read
the same settings, the [unit limit](#engine-limits) among them. Each keeps
its own mod, its own pathfinding and enhanced mode under Engine Limits, its own
[Developer](#developer) settings, and its own sound levels. Kingdoms keeps its files in the **Kingdoms**
subfolder of **Open Annihilation**, except key layouts: both games read the
same **Keys** folder.

### Settings in Kingdoms

Choose the gold **gear** beside the books at the top right of the map.
The Options wheel opens the game’s own Options panel. Escape returns to the menu.
Tab or D-pad Right moves through the controls. The help line shows
**Open Annihilation settings** when the gear has focus. Ctrl+comma or
Command+comma opens the same dialog. In skirmish setup, choose **Options**
to open these settings.
During a battle, press **F1** and choose **Options** on the left.
Solo play stays paused until you resume. Multiplayer keeps running while
you change settings.

The dialog is the one Total Annihilation shows, with the same sections
below, and it is the same from the main menu and from a battle, but that
the rows which lead to the Library show on the main menu alone. The
**Library** button on Kingdoms' own **Games** page is the exception: it
shows in a battle too. Two sections under **Kingdoms** end its list:

- **Games** names each game, its version and its folder, with **Open
  folder** beside it. It says whether the Iron Plague is installed, names
  the language of the voices, and opens the **Atlas of Darien**
  ([the Atlas](kingdoms/atlas.md)), your Recordings folder, the Library and, when it is installed,
  Total Annihilation. **Change…** picks another folder, and **Locate…**
  finds Total Annihilation if its folder is missing. Cancelling the picker
  leaves both games as they were. Choosing a usable folder updates the
  Library immediately. Changing the running Kingdoms installation restarts
  its menu. A match or a game chosen with `--game` locks the folder and
  switch actions, and the page says which. **Kingdoms key bindings**
  opens the key editor at the commands of Kingdoms' own key table
  ([Kingdoms' own keys](keys.md#kingdoms-own-keys)). Your saves,
  screenshots and mods are under [System](#system), as in Total
  Annihilation.
- **Mods** chooses the rules Kingdoms plays by, says what the chosen mod
  is, and opens its Mods folder.

What plays today is [Kingdoms](kingdoms/README.md).

**OK** keeps edits in your profile, where Total Annihilation finds them too.
**Cancel**, Escape or B discards them. A change of
[language](#language--text) shows at once in the menus and in the battle
being played. The renderer applies from the next battle, and native pixel
density when the next window opens. Until you choose a
[screen size](#graphics), Kingdoms opens in a window of its menu's own size.

Settings an earlier version kept for Kingdoms alone are moved the first time
this one starts. A choice Total Annihilation already has is left as it is.

Kingdoms has a **Sound** section, after Graphics: **Sound effects** and
**Music volume**, each from 0 to 100%, **Play music** and **Unit speech**.
You hear a volume as you move it; **Cancel** puts it back.

Under **Controls**, **Left-click orders** says which button gives orders.
Turn it off to give orders with the right mouse button. Left-click still
selects a unit. **OK** applies the choice to the current battle and saves
it for the next one. **Edit keys…** opens the [key editor](keys.md), whose
layouts apply in both games.

The descriptions below say what each setting does in Total Annihilation.
Kingdoms leaves out the rows that do nothing in it: Unicode chat, and a few
of the effects under Graphics. It offers HUD scaling, view past the map's
edge, the window edge and its stickiness, what a lost focus does, show keys
on buttons and double-click selects. Each of those starts as Kingdoms plays:
HUD scaling off, the view stops at the map, the pointer can leave the window,
a lost focus keeps playing, and the buttons do not show their keys.
Double-click selects is On screen. A double-click on one of your units
selects every unit of that type on the screen. A single click still selects
that one unit. Interface size scales the menus and the settings. HUD scaling,
when you turn it on, lays the battle's panels out for a smaller window, draws
them larger in sharp pixels, and the battlefield ends where those panels
begin. A click lands on the panel where it is drawn. It also offers group
keys centre the view (Never; Total Annihilation's default is On a double
press), keep replays (Forever;
Total Annihilation's default is 30 days), haptics (On), touch latches
(Stay on), control size (Standard) and open replay files, which includes
`.tkd` beside `.oademo` and `.tad`. The Touch page appears once a finger
touches the screen, or on a phone.
Text size, the modern fonts, their outline, shadow and background apply in
Kingdoms' menus and in a battle. Kingdoms keeps each of those for itself,
as it keeps the water rows. A player who has not chosen starts with Use
modern fonts Off, Text size 100, and outline, shadow and background Off,
which is how a language pack that forces the modern letters is drawn.
Turning the switch On draws the modern letters; Off draws the installed
ones. A pack that needs the modern letters locks the row and says so.
Cursor size is the same choice in both games. It starts at 100%, the size
the menus were already drawn at.
Under Graphics it offers **Graphics card**, which applies from the next
start, as below. With one graphics card the row is locked and names that
card. It offers **Smooth motion**, Off by default. On, a Full 3D picture
between two ticks shows units, shots and the camera part of the way from
the tick before to the latest tick. Units, shots and spinning parts move
smoothly between the game's ticks. Debris and sparks do too. It takes
effect at once and does not change the game. The choice is Kingdoms' own
(`open-annihilation.kingdoms.smooth-motion`), so Total Annihilation's
switch stays as it was. It offers **New unit shadows**, kept for Kingdoms
alone and off until you turn it on: off, an aircraft's shadow is the
silhouette the game draws; on, that shadow has a soft edge and lies on the
water under the aircraft.
It offers **Explosion flash**, kept for Kingdoms alone. Full, the default,
is the white mix the game already draws over an explosion. Reduced mixes
less white into the ground. Off draws no flash.
It offers **Coloured weapon lighting**, kept for Kingdoms alone and at 0%
until you raise it. The light takes the colour of the effect picture the
game draws for that shot. 0%, the default, adds none.
It offers **Fog of war**, kept for Kingdoms alone. Classic, the default,
leaves the hard edge between sight cells. Smooth softens that edge across
about a cell, in the usual view and when the view is turned.
It offers **Heat distortion**, kept for Kingdoms alone and at 0% until you
raise it. The shimmer sits on the effect picture the game draws for that
shot and moves as the battle goes on. 0%, the default, adds none.
Explosion flash, weapon lighting, heat distortion, Zoomed out units and
Lighter far units need Full 3D in Kingdoms: Software and Hardware 2D show
the game's own picture, and their rows are locked there. Choosing Full 3D
does not raise weapon lighting or heat distortion, and leaving Full 3D
does not lower a percent already chosen. They stay until you move them.
It offers **Zoomed out units**, kept for Kingdoms alone. Rendered, the
default, draws each unit as its model. Dots, once the view is farther out
than After zoom, draws each unit as a small square of its owner's colour,
framed while selected, with no health bars. A click on a unit's dot, or
where it would be, picks the unit. Icons is shown and cannot be chosen.
It offers **After zoom**, kept for Kingdoms alone. Unit size, the default,
begins the dots at one sixth of normal size. The row stays locked while
units are Rendered.
It offers **Lighter far units**, kept for Kingdoms alone and off until you
turn it on. On, a far unit is drawn with a simpler body.
It offers the four water rows, as under [Water](#water): a player who has
not chosen starts them at 0%, and each game keeps its own choice.
It still leaves out wreck glow and nanolathe lighting, which has no Kingdoms
weapon. The keyboard helpers under Accessibility do apply, in a battle and
in the menus: sticky modifiers, hold to confirm, slow keys, bounce keys, the
order wheel, pointer keys, the repeat delay and rate, double press, the drag
threshold and the long press. A choice you made for a row Kingdoms leaves
out stays as it was, also after **Restore defaults**.
**Updates** is the same page in both games, and does the same in both
([in Kingdoms](updates.md#in-kingdoms)).
**Interface size** offers 150% in Kingdoms whatever you chose for the modern
fonts. **Enable developer mode** is Kingdoms' own switch: while it is on, the
Library reads [a registry you are building](downloads.md#a-registry-you-are-building).
Kingdoms lists only the hacks it has. **Game Content** lists Kingdoms' own files, and
**Look** set to Classic writes in Kingdoms' own fonts. Under **Replays**, **Record my games** also decides whether Kingdoms keeps
[a recording](kingdoms/recordings.md) of your network games.

## OK, Cancel and Restore defaults

Every change shows at once, so you can see what a setting does before you
keep it. A row's hint says when a setting takes effect later instead:
"Applies from the next game" or "Applies from the next start".

- **OK** (Enter) closes the dialog and keeps the changes.
- **Cancel** (Escape) closes it and puts back every setting as it was when
  the dialog opened. The close mark at the top right of the title bar does
  the same, and **Cancel** stays in the footer.
- **Restore defaults** sets every setting back to its default. It leaves
  alone the mod you play, which changes only in the Library, the changes
  Developer Mode keeps for the standard hacks, and
  any setting that is locked. It also has the graphics card tried afresh (see
  [Renderer](#renderer)), turns every install ID in Downloads
  back on and sets Check for content updates to Automatically; the
  registries stay as they are. Cancel still puts everything back.

The footer says how many settings you have changed since the dialog
opened, "1 setting changed" or "4 settings changed", beside Cancel, and
nothing while you have changed none. A setting you change and then put
back is not counted.

The keyboard works the whole dialog. Settings opens on the open section,
with no ring. The section list is one stop. Tab walks that stop, then
the open section's rows, then Restore defaults, Cancel and OK, then the
close mark. The first Tab shows the ring on the section's first row. The
first Shift+Tab shows it on the close mark. Until the ring shows, Up
moves to the close mark, and Down, Left, Right and Space move to the
section's first row. Once the ring is on the section list, the arrows
change section. Enter is OK while the ring is hidden. While the ring
shows, Enter presses the focused control and hides the ring.

| Key | Does |
|---|---|
| Enter | OK while the ring is hidden; the focused control, and the ring hides, while it shows |
| Escape | Cancel |
| Tab | the next stop, in the order above |
| Shift+Tab | the previous stop |
| Left, Right | once the ring shows, turns a switch Off or On, or moves a slider, a row of choices or a drop-down one step |
| Space | once the ring shows, flips a switch, presses a button, opens a section or a drop-down's list |
| Page Up, Page Down | scrolls the section |
| Home, End | scrolls to the section's top or end |

A click anywhere on a switch, its knob included, flips it. On a touch
screen a finger takes the nearest control within reach, so a small switch
is easy to hit.

A setting that cannot change now is faded, with a padlock and the reason:

- **Locked during a game**: it can change only between games.
- **Set by the host**: a multiplayer game or a replay plays the host's
  value.
- **Set on the command line**: an option the game was started with decides
  it for this run ([below](#for-one-run-the-command-line)).
- **Not available here**: this computer or its graphics cannot offer it.
- **Needs modern fonts**: Text size, while the modern fonts are off.
- **Always on here**: Native pixel density on an iPhone or an iPad.

## Controls

![The top of the Controls section: the key layout card, its keyboard tile, Key layout, OA default, "Applies to every game. Ctrl+/ in a match shows the keys.", Change layout… and Edit keys…, then Show keys on buttons Off and Mouse wheel zoom On.](images/settings/controls-1.png)

Each of these takes effect at once.

- **Key layout** is a card at the top of the section. [Keys](keys.md)
  is the chapter: the editor, the layouts, sharing and the default chords.
  The card shows the layout in use,
  its whole name, a badge counting your own changes to it ("4 changes of
  your own", none while you have changed none), where it applies
  ("Applies to every game.", or "Applies with {mod} only." while the mod
  you play chooses its own), and the key that shows the keys in a match
  ("Ctrl+/ in a match shows the keys.", Cmd+/ on a Mac). **Edit keys…**
  opens the key editor over Settings, in the menus and in a match, and
  saving there updates the card. **Change layout…**, on the main menu
  only, opens the Library on Keys, where USE chooses a layout. The buttons
  stand beside the words where they fit, and under them where they do
  not. The layout itself is chosen in the editor, or with USE in the
  Library.
- **Key layout with <mod>** is shown only while a mod is played. Same as
  the game uses Key layout. The other choices are the layouts you have
  installed, those made for that mod first and marked made for it (for
  Ridge, "Ridge keys · made for Ridge"). The choice is kept at once under
  that mod, and Cancel puts the previous choice back.
- **Show keys on buttons**, Off by default. Order buttons and build cells
  show their key in a corner. Kingdoms does not offer this row: its order
  and build buttons are the battle's own panels.
- **Mouse wheel zoom**, On by default. The mouse wheel, or a trackpad's
  scroll, zooms the battlefield in and out smoothly about the pointer: the
  ground under the pointer stays under it on every frame of the zoom, as
  the pointer moves too, so a zoom out and back in comes back to where it
  began. A zoom keeps a camera's follow of a unit (**T**, or Ctrl+C for
  the commander): it zooms about the unit at the battlefield's centre, and
  the view goes on following it; a scroll ends the follow. The view goes
  past the map's edges, by a scroll, the minimap and a zoom, as far as
  View past the map's edge lets
  it; the battlefield is black past the map, and your aircraft stay in
  view where their flight takes them past its edges. In Kingdoms that
  row is Off until you choose otherwise. Turned off, the view eases
  back to the game's own scale. Turn it off if the wheel zooms when
  you do not mean it to, or to open a mod's megamap with the wheel, which
  it does only while this is off; Tab opens and closes the megamap either
  way ([ui.megamap](mods/standard-hacks/ui.megamap.md)). The wheel itself
  can zoom out to the whole map (Maximum zoom out).
- **Maximum zoom out**, Automatic, Whole map, 1/32, 1/16, 1/8, 1/4 or 1/2,
  Automatic by default. How far out the wheel, a pinch, the touch zoom
  buttons and a controller zoom the battlefield. Automatic goes as far as
  the units are drawn whole, as the view always has: half the game's scale,
  or a sixth while Full 3D draws the battlefield. Whole
  map zooms out until the whole map fits the battlefield, filling it one
  way and fitting within it the other; each fraction zooms out to that
  share of the game's scale, or
  to the whole map if it fits first. Farther out than Automatic, the
  processor draws the battlefield in every tier, its terrain reduced so
  that it takes no longer than at half scale, and the units as Zoomed out
  units, in Graphics, says: as models, or as dots past After zoom. The fog
  grows with the map: on the largest maps, with the Software renderer,
  it can make a frame of the whole map up to about twice as long as one at
  half scale. Clicks, drags and orders work as ever: a click on a unit's
  dot picks the unit, and a press on the black past the map, at any zoom,
  gives its order at the nearest point of the map. Choose Whole map
  to see and command the whole battle at once.
- **Maximum zoom in**, None, 2x, 3x or 4x, 4x by default. How close the
  same zooms go: None keeps the game's own scale as the closest, the others
  that many times it. A view past a new limit eases within it about the
  battlefield's centre.
- **View past the map's edge**, Off, 25% or 50%, 50% by default, as far
  as the view has always gone. How much of the battlefield the view may
  show past the map's edges, from the first view of a match and by a
  scroll, the minimap, a finger's drag, a zoom and a jump to a point, at
  any zoom. 50% lets the map's edge reach the middle of the
  battlefield, or, with more than the whole map in view, the map's centre
  reach the view's edge; a zoom keeps the ground under the pointer under
  it wherever that takes the view. In Full 3D Mode's turned view, a zoom in
  stays within the closer view's limits instead, and the ground under the
  pointer slides where the view meets them. Turning the view from a place
  the classic view left past those limits pulls the turned view in, so the
  frame is drawn, and turning back before the turned view moves shows the
  classic place again. 25% lets a quarter of the battlefield show past an
  edge, or, with more than the whole map in view, the map's centre a
  quarter of the battlefield from its middle. Off keeps the view on the
  map, as 3.1c does, and centres the map in a view wider than it.
  At 25% and Off a zoom keeps to the limit too: where the view meets it,
  the ground under the pointer slides instead. A unit the camera follows
  toward an edge takes the view as far as the limit, where it stops; the
  follow goes on, and the view follows the unit again as it comes back.
  Choose Off or 25% to keep the black past the map out of a view zoomed
  far out. What stands past the map shows there too: some maps hold
  features, geothermal vents among them, in the rows past their bottom
  edge, which 3.1c's view never reaches. At every setting the build cursor
  is red over a site that reaches past the map's edge, a geothermal plant
  over such a vent among them, and a click there places nothing.
- **Middle-click pans**, On by default. A middle click on the battlefield
  leaves a small mark where you clicked and scrolls the view from that mark
  towards the pointer. The view stays still until the pointer is a short way
  from the mark, then moves faster the further the pointer goes, up to the
  Scroll speed. The pointer shows the direction. Another click, a turn of
  the wheel, a key or leaving the window stops the pan, and that press or
  key does nothing else. Holding the middle button and dragging does the
  same until you let go. It does not start while the allied whiteboard is
  in use, in the menus, or on a panel. Turn it off to keep the middle
  button as it was.
- **Invert 3D camera pan**, Off by default. In the turned 3D view
  ([The 3D camera](controls.md#the-3d-camera)), a drag that pans the camera
  pulls the ground under the pointer along with it. Turned on, the drag
  pans the other way: the view moves the way the pointer goes, as the
  classic view's middle-click pan does. It turns round both drags that pan
  the 3D camera, **Pan camera** (Alt, Shift and a left drag) and the middle
  drag while Middle-click pans is on, whichever buttons the key editor
  gives them, and a trackpad's click and drag with them. The keys that pan
  the view keep the way their names say, and edge scrolling, the minimap,
  mouse look, the classic view's middle-click pan, a finger's drag and a
  controller stay as they are. It applies at once.
- **Invert 3D camera rotation**, Off by default. In the turned 3D view, a
  drag that orbits the camera (**Orbit camera**: Alt and a left or a
  middle drag) turns it with the pointer's motion across and tilts it with
  the motion up and down. Turned on, it turns and tilts the other way.
  Classic view (Alt+R) and Unlocked camera (Alt+U) stay as they are. It
  applies at once.
- **Invert mouse zoom**, Off by default. The mouse wheel, or a trackpad's
  two-finger scroll, zooms the battlefield the other way, in the classic
  view and in the turned 3D view: a turn that zoomed in zooms out, and the
  ground under the pointer still stays under it. It turns round **Zoom in**
  and **Zoom out** as the key editor binds them to the wheel. A pinch, the
  touch controls' zoom buttons, the zoom keys and a controller's zoom keep
  their way, and with Mouse wheel zoom off the wheel does not zoom at all.
  It applies at once.
- **Double-click selects**, On screen or On the map, On screen by default.
  Where a double-click on one of your units selects the units of its type:
  **Select type** in the key editor, which a controller's Y, the touch
  radial's Type and a double tap give too. On screen selects your units of
  that type that the battlefield shows; On the map selects every one on
  the map, as 3.1c's double-click does. With the
  [selection-shortcuts hack](mods/standard-hacks/ui.selection-shortcuts.md)
  on, On screen is the hack's own double-click, which takes the types of
  every selected unit, and On the map is 3.1c's. **Select same type**
  (Ctrl+Z) still selects the selected types on the whole map. It applies
  at once.
- **Number keys select groups** is the key editor's switch, not a row
  here. It is 3.1c's own SwitchAlt option, so the console's `+switchalt`
  changes it too: on, a number key selects its group on its own.
- **Window edge**, Capture, Sticky or Free, Capture by default. What a
  window does with the pointer while a match's battlefield shows and the
  window has the focus. Capture keeps the pointer in the window: no push or
  flick takes it out, it rests on the last pixel of each edge and the view
  edge-scrolls, as it does in full screen. The game menu, the pause screen,
  Settings, Escape and a window without the focus let it go, and a click on
  the battlefield captures it again; the click that only brings the window
  back gives no order. Sticky holds the pointer on the window's edges until
  a firm push past the edge, or arriving there fast, lets it leave, as
  firmly as Edge stickiness says. It is held again once it has come back
  into the window and moved in from the edges. Free leaves a window's edge
  as the game did before. Full screen holds the pointer whichever is
  chosen. See [the window's edge](controls.md#the-windows-edge).
- **Edge stickiness**, 0.0 to 5.0 in steps of 0.1, 1.0 by default, under
  Window edge. How firmly Sticky holds: at 1.0 a push of about 300 points
  past the edge within half a second, or arriving at about 6250 points a
  second, lets the pointer go, and the push and the flick grow with the
  level, so 5.0 holds five times as firmly. At 0.0 the edge never holds.
  Only Sticky uses it: with Capture or Free it is greyed, says Needs
  Sticky, and keeps its value.
- **When the window loses focus**, Pause single player or Keep playing,
  Pause single player by default. What a campaign mission or a skirmish
  against computer players does while you are away from the window: when
  you switch to another program (Alt+Tab, Command+Tab, a click on another
  window), a dialog of the system's comes up, you minimise the window, or
  on an iPhone, an iPad or a Steam Deck the game goes to the background.
  Pause single player pauses the game, with the game's own paused title,
  and it goes on by itself half a second after the window is back, so the
  click that brings it back lands on a paused game. A game you paused
  yourself, with the Pause key, the game menu or a dialog, stays as you
  left it, and Pause pressed in that half second keeps it paused. Keep
  playing lets the game play on while you are away; on an iPhone or an
  iPad, which stop a game in the background, it waits behind the game menu
  instead. A multiplayer game is never paused, nor is one you host with
  only computer players, and nor is a replay. It applies at once.
- **Group keys centre the view**, On a double press, Never or On every
  press, On a double press by default. A group's key always selects the
  group. On a double press, a second press of the same group's key within
  the double-press time (Accessibility's Double press), with no other key
  between, also moves the view to the group's centre, and one press leaves
  the view where it is. Never leaves the view. On every press moves it when
  the group is already exactly the selection, however long after the last
  press, which is what 0.8.6 did. 3.1c leaves the view where it is on a
  first press and on a second. It applies at once.

![The end of the Controls section: Edge stickiness greyed at 1.0, When the window loses focus at Pause single player, and Group keys centre the view at On a double press.](images/settings/controls-2.png)

## Engine Limits

![The Engine Limits section: Unit limit at 250 per player, Pathfinding cycles at 1x, Skirmish players at 10, and the top of Enhanced Mode.](images/settings/engine-limits.png)

- **Unit limit**, 50 to 1500 units per player in steps of 50 (a mod may
  allow more). By default it is the unit limit your Total Annihilation
  installation sets, or 250 where it sets none; a mod may give a default
  of its own. It applies from the next game: a saved game keeps the limit
  it was saved with, and a multiplayer game plays the host's. Raise it for
  bigger battles; lower it if a slow computer struggles late in a game.
  In Kingdoms it is the highest number the battle rooms' Units slider
  offers, 1500 until you choose one. The slider goes down to 20. While a
  player in a network room runs the original game, the host's slider ends
  at that game's own 500.
- **Pathfinding cycles**, 1x to 8x, 1x by default, the game's own amount.
  It multiplies how much route-finding work the game does each tick, shared
  by every player. More cycles find routes faster, so units of a large
  army start moving sooner after an order, but use more of the processor.
  It applies from the next game, and a multiplayer game or a replay always
  plays at 1x. Raise it on a fast computer if large groups hesitate before
  they move.
- **Skirmish players**, 2 to 10, 10 when you have not chosen a count. The
  skirmish setup shows that many player rows. It is the same count the
  setup's key codes store, so a code changes the slider and the slider
  changes what a code would set. A count you already stored stays, including
  one outside 2 to 10, until you move the slider.
- **Enhanced Mode**, Off or On, Off by default. On plays Enhanced Mode,
  Revision 2, in skirmishes, campaigns and the battle rooms you host. The
  skirmish setup's Enhanced Mode switch is the same setting: turning
  either turns the other. It applies from the next game and is locked
  during a match, and while `--enhanced-mode` or `--no-enhanced-mode`
  decides it for the run ("Set on the command line"). A saved game
  and a recording keep the revision and the features they were played with.
  With it on, a player may field 10,000 units, and the match holds at most
  32,767 units and 32,767 shots. Graphics settings stay separate. Lighter
  far units, under Graphics, is off unless you turn it on. See
  [Enhanced Mode](enhanced-mode.md).
- **Weapon types at most**, set by the game or the mod. It counts how many weapon types the
  mod allows. The base game allows 256. In a match it shows how many of
  that limit the match loaded, as "312 of 4096". Every player in a game
  has the same count. The row never takes input.
- **Sides at most**, set by the game or the mod. It counts how many sides the mod allows. The
  base game has 5. In a match it shows how many of that limit the match
  loaded, as "7 of 10". Every player in a game has the same count. The
  row never takes input.

The three sliders and Enhanced Mode are locked during a game. In a
multiplayer game or a replay they show "Set by the host". Weapon types at most
and Sides at most never take a focus, a key or a click. The heading over them
says who sets them: "Set by the game", or "Set by the mod" while you play a mod.

![The end of the Engine Limits section: Enhanced Mode Off, the heading Set by the game, Weapon types at most 256, and Sides at most 5.](images/settings/engine-limits-2.png)

<a id="language"></a>

## Language & Text

![The top of the Language & Text section: Language set to System default (English), the row More languages under it, Use modern fonts for game text On, and the Text size row.](images/settings/language-1.png)

The Language & Text section says which language the game's text is shown in and
how that text is drawn. None of these changes the game itself, so no game
locks them, and players in different languages play together.

- **Language**: System default, English, Deutsch, Español, Français or
  Italiano, each named in itself, and any installed language pack's language, named in itself. System default, the default, follows your
  operating system's preferred languages, and the list says which it chose,
  as "System default (English)". The game's own text and unit names show
  in that language wherever the game data has them; whatever it leaves
  untranslated stays in English. A change shows at once in what is drawn
  every frame and on the menu under the settings, and in other screens and
  panels as they open. Choose a language to play in one other than your
  system's. 3.1c's own command line, such as `open-annihilation german`,
  decides it for the run.
  A registry's list can offer further languages. They are listed under
  AVAILABLE TO DOWNLOAD, after the installed ones, each with its size:
  whole KB under 1,000,000 bytes, one decimal of MB under 100 MB, and whole
  MB from there on. A pack the OA team published shows that size and a
  download mark. A
  community pack shows "community", the share of the game it translates
  when the catalogue gives one, and its size. A pack from a registry that
  was added shows "not reviewed" where a community pack shows
  "community". A registry whose downloads are off shows "downloads off",
  and its language stays greyed. Choosing one from the open list starts
  its download at once, with no question, and the field shows how far it
  has got (" · waiting", " · 40%", " · installing", or " · failed", which
  choosing it again retries); the hint says "Downloads, then switches to
  it." The language applies when the pack arrives, with no restart. OK
  keeps the choice. Cancel restores the language the dialog opened with. A
  download already started still installs, and the game keeps the language
  it had. The arrow keys move among System default and the installed
  languages only.
  [Languages](languages.md) says what the game data and the language packs
  translate.
- **More languages**, under Language on the main menu: **Open the
  Library…** opens the Library on its Languages tab, over the settings, for
  every language pack the registries offer ([the Library](library.md)).
- **Use modern fonts for game text**, On by default in Total Annihilation
  and Off in Kingdoms until you choose it. The game's text is
  drawn in modern fonts, which hold the letters of many languages and stay
  sharp at any size, in place of the game's own 8-bit fonts. Turn it off
  for the game's original look. Simplified Chinese is drawn only in them
  once its pack is installed: choosing it turns the switch On, and it stays
  On, locked, "Set by the language", while Simplified Chinese is chosen.
- **Text size**, 50% to 300% of the game fonts' sizes in steps of 10%, 80%
  by default in Total Annihilation and 100% in Kingdoms. It sizes the modern fonts, so it is locked while they are
  off: the game's own fonts have fixed sizes. Raise it on a large or dense
  screen, or whenever the text is hard to read.
- **Font outline**, On by default in Total Annihilation and Off in Kingdoms:
  a dark edge round each letter of the modern text.
- **Font shadow**, On by default in Total Annihilation and Off in Kingdoms:
  a dark shadow under the modern text.
- **Game text background**, Off by default: a shaded box behind each line
  of game text. Kingdoms keeps outline, shadow, background, text size and
  the modern-font switch under its own keys
  (`open-annihilation.kingdoms.modern-fonts`, `text-outline`, `text-shadow`,
  `text-background` and `text-size`), so neither game changes the other's.
- **Enable Unicode Multiplayer Chat**, Off by default. Chat lines in a
  shared game are written in UTF-8, so that players can chat in any
  language: the machines of players who have it on read them as written,
  and the others get each letter their code page lacks as `?`. Lines that
  start with `+` or `.` stay commands, as in 3.1c. A language written
  outside the code page, as Simplified Chinese is, or whose pack asks for
  it, turns it On, locked, "Set by the language", while that language is
  chosen, and so does a mod profile
  that sets [ui.text-rendering](mods/standard-hacks/ui.text-rendering.md)
  `unicode`. It changes no game, so players with it on and off play
  together.

The last three keep text readable over a busy battlefield. Turn on Game
text background where the text still gets lost; turn the outline and
shadow off for plainer text. Each takes effect at once.
[ui.text-rendering](mods/standard-hacks/ui.text-rendering.md) shows where
the game draws its text and how the modern fonts draw it.

## Graphics

![The top of the Graphics section: Renderer at Full 3D with its status, Graphics card Automatic and the top of Enhanced anti-aliasing.](images/settings/graphics-1.png)

The section starts with what draws the game. Five parts follow, each under
its heading: Display, Camera, Units, Effects and Water. Another, Graphics
packs, follows them while a graphics pack is installed for the game you are
playing.

### Renderer

What draws the game, on which graphics card, and how smooth unit edges are.

- **Renderer**, Software, Hardware 2D or Full 3D, Full 3D by
  default with your own preferences file and Software with
  `--preferences-file`. It says what draws the game:
  - **Software**: the processor draws and scales every frame, as the game
    always did.
  - **Hardware 2D**: the graphics card scales and composes the frames, so
    the picture fills the window evenly; the processor still draws them.
  - **Full 3D**: the card also draws the battlefield, smoothed at every
    zoom, and Maximum zoom out's Automatic reaches a sixth of the game's
    scale, three times as far as the processor's drawing allows. The turned
    3D view is placed on the graphics card, which keeps it fast with many
    units on screen.

  Full 3D does not yet draw the small lens that a shot of a weapon with
  render type 2 makes of the ground under it; Hardware 2D and Software do.
  Rows a renderer cannot use stay in their place, locked with the renderer
  that can ("Needs Full 3D").

  Earlier versions offered a fourth renderer, Legacy 3D, which drew what
  Full 3D draws with the processor placing the turned view's models. Full
  3D draws everything it drew. If you had chosen it, the game now starts
  with Full 3D and the main menu says so once; `--renderer=legacy-3d` and
  `--legacy-3d` still start the game, as Full 3D, with a line on the
  terminal that says so, and a later release refuses them.

  The card is used only where it can do the work and the computer has at
  least 2 GB of memory. A renderer that cannot start, or that fails, hands
  over to the next: Full 3D to Hardware 2D, and Hardware 2D to Software.
  Full 3D stays in use when only its turned view is in trouble. Before the
  first match's first frame it has the card place a few known models and
  compares the result with the processor's; where they differ, the
  processor places the models whenever the view is turned ("Full 3D in
  use: the processor places models."), which is slower with many units on
  screen and draws the same picture. Where the graphics card cannot be
  used for a turned view at all, the view stays as the game always showed
  it ("Full 3D in use: the view cannot turn here."), and a drag that would
  turn it is answered with "Turning the view needs graphics support this
  machine does not have." The default view is the same in all three cases.
  The row's two status lines say which renderer is in use and, if not the
  one chosen, why; the main menu says so once. At each
  start the game first has the card draw a few known patterns and reads
  them back, and it does not use a card that draws them wrongly. A graphics
  driver that stopped the game or failed twice in a row is passed over at
  later starts (once is enough on Linux and on Windows XP, where such a
  stop can halt the whole computer), and the main menu says so once.
  Choosing Software and back, or Restore defaults, tries the card again.
  Each change takes effect at once, except during a multiplayer game or a
  replay: there Software applies at once, and the others from the next
  game. Leave it at Full 3D for the smoothest picture and zoom; choose
  Hardware 2D or Software if the graphics card or its driver misbehaves. A file from an earlier version
  keeps what it had: Hardware acceleration Off is Software, Basic is
  Hardware 2D, and Full is Full 3D.
- **Graphics card**, Automatic, Power saving or High performance,
  Automatic by default; it applies from the next start. On a computer with
  two graphics cards, such as a laptop with a built-in and a separate one,
  it says which the game asks the system for: Power saving the built-in
  card, which uses less power and keeps the computer cooler, High
  performance the separate one, which draws faster, and Automatic the
  system's own choice. Its hint names the cards the game found; with one
  card the row is locked and names it. On Linux the game asks for the card
  by setting the drivers' own environment variables as it starts, before
  its window opens: `DRI_PRIME` and `MESA_VK_DEVICE_SELECT` for the open
  graphics drivers, and NVIDIA's offload variables (`__NV_PRIME_RENDER_OFFLOAD`,
  `__GLX_VENDOR_LIBRARY_NAME` and `__VK_LAYER_NV_optimus`) for its own
  driver, where that is installed; the start's log lists what was set. A
  variable already in the environment the game starts in stays as it is
  and wins over the setting. The drivers can still draw the window on
  another card, for instance on a session whose display is on the
  separate one; the hint then names the card the window is drawn on, and
  the `+stats` overlay names it too.
- **Enhanced anti-aliasing**, Off, 2x, 4x, 8x or 16x, Off by default. It
  smooths the jagged edges of units. While the processor draws the
  battlefield (Software or Hardware 2D), units are drawn at that
  many times the resolution and scaled down; 8x and 16x need a fast
  processor. While the graphics card draws it (Full 3D), the card draws the
  whole battlefield with that many samples across each pixel, as far as
  the window's size and the card's memory allow, and the hint says when it
  draws fewer. In the turned 3D view the card takes four samples of each
  pixel by its own multisampling, which costs less than drawing the
  battlefield larger, and draws larger only for the rest. Raise it for
  smoother edges if the frame rate holds.

### Display

The window, its frames and how they reach the display.

- **Screen size**, Desktop or any size the display offers from 640x480
  up, such as 2560x1440 or 3840x2160 on a 4K monitor and 3440x1440 on an
  ultrawide, Desktop by default. It applies when you press OK, on the menus
  and during a game, which carries on as it was. The sizes are those of
  the display the game's window is on. In full screen they are the
  display's modes from 640x480 up, including on a desktop that scales the
  frame and cannot switch the output's mode. In a window they are the
  modes that fit the desktop, with 640x480, 800x600, 1024x768, 1280x1024
  and 1600x1200 where they fit it. Sizes are listed once each, whatever
  their refresh rates, the narrower first, up to 8192 on a side. On a
  high-density display, such as a Mac's Retina display, they are in the
  desktop's points, as the system lists them, so that each one fits the
  screen. On Linux under Wayland the desktop size is that logical size:
  a 1920x1080 panel at 125% reports 1536x864. The game cannot change that
  output mode. Where the compositor can scale a frame, the panel's own
  pixel size is one of the full-screen modes, and full screen lists it.
  Choosing it draws at that size and scales the picture. Alt+Enter leaves
  the game on the desktop's mode.
  - In a window, the window takes the size at once, moved back onto the
    display where the new size would take it off. Resize the window by its
    edges and it keeps the size you give it: the setting then shows that
    size, or **Custom** where the display offers no such size, and
    choosing a listed size snaps the window back to it. Desktop leaves a
    window as it is.
  - In full screen, Desktop shows the screen at the desktop's own size and
    mode. On Windows, and on Linux with an X server of its own, another
    size switches the screen to the display's mode of that size, at the
    desktop's refresh rate where the display has it, as the original game
    did; Windows puts the desktop back as the game leaves full screen, is
    switched away from or ends. On macOS, on Linux under Wayland (and X11
    programs within a Wayland session), in Steam's Game Mode, and wherever
    the display has no mode of the size, the screen keeps the desktop's
    mode: the game draws at the size and scales the picture to the screen,
    letterboxed or in whole steps as **Menu scaling** says. The pointer in
    the black bars around the picture rests on its edge, where it scrolls
    the battlefield. A size chosen in full screen is the window's size
    once you leave full screen.

  The next start opens as you left it. Full screen opens full screen on the
  same display when that display is still connected, and otherwise on the
  main display, at this Screen size. A window opens at the size and place
  it had, on that display when it is still connected and otherwise on the
  main one, kept wholly on the screen and made smaller when that display
  is smaller. Dragged small, the window stops at 480x324, the smallest that
  shows these settings whole. Alt+Enter, the window's own full-screen button, moving or
  resizing the window, and Screen size are remembered as they happen, and
  again when the game closes. A start with `-d`, or with `--resolution`,
  uses that choice for the one run and does not change what is remembered.
  The first start is unchanged: full screen on Windows, and a window on
  the other desktops.

  A size the display no longer offers, as when another monitor is
  connected, starts at Desktop; the setting keeps it for when the display
  offers it again. Under Options, Visuals lists the same sizes on the
  main menu and in battle. In battle, Screen Size sits below shadows.
  It shows Custom for a window sized by hand and applies the size chosen
  when the options close with OK.
  Their Restore Default sets it back to its default. The battle room's RES
  column shows the size you play at, as the other players see it. A press
  on it only clicks: the size is changed here or in the options.
  Desktop is a stop on this setting only. Choose a size for the period
  look, for an old monitor, or so that a slow computer has fewer pixels to
  draw.
- **Native pixel density**, Off by default; it applies from the next start.
  The window opens at the display's own pixel density, the Retina
  resolution on a Mac, in place of the window system's, so the picture can
  use every pixel of a high-density display. It needs at least 2 GB of
  memory, and a run started with `--renderer=software` keeps it off.
  Turn it on for a sharper picture on such a display, if the frame rate
  holds. It is always on on an iPhone and an iPad. The setup, this dialog
  and the menus around the game's picture already lay out in points and
  draw at the display's density, whether or not this switch is on. The
  switch is the match and the game's own picture.
- **Maximum frame rate**, 30 to 120 frames a second in steps of 5, 120 by
  default. It caps how many pictures the game draws a second; the game
  itself plays at the same speed whatever it is. Above 30, the game's 30
  ticks a second, the pictures between two ticks show units and shots on
  their way from one tick to the next, unless **Smooth motion** is Off.
  Lower it to save power, heat or battery, or to keep a slow computer's
  frame rate steady. It takes effect at once.
- **Vertical sync**, Off by default. Each frame waits for the display, so
  no frame tears, and the frame rate keeps just below the display's. Turn
  it on if you see tearing lines when the view scrolls. It takes effect at
  once, keeps its value for the length of a multiplayer game or a replay,
  and shows "Not available here" where the renderer cannot offer it.
- **Smooth motion**, Off or On, On by default. The game plays 30 ticks a
  second and draws up to Maximum frame rate pictures a second. On, the
  pictures between two ticks show units, the parts of them that move and
  spin, shots, debris and sparks part of the way from one tick to the next,
  so they move smoothly. Off draws every picture where the latest tick left
  them, as the game drew them, so they move 30 times a second however many
  pictures are drawn, and the pictures between two ticks repeat the tick's;
  the units of a player on another machine still move from tick to tick
  evenly between that machine's updates. A fast spin, such as a moho mine's
  arms, then seems to turn more slowly or to flicker, as it did in the
  original game; On shows its true speed. The frame rate, the camera's
  scrolling and zoom, the pointer and the interface are the same either way,
  and a camera following a unit keeps it still on the screen. It changes
  only what your screen shows, never the game, and takes effect at once, in
  a multiplayer game or a replay too. Turn it off if you prefer the original
  game's look.

### Camera

The turned 3D view, which Full 3D draws.

- **3D camera**, On by default, locked ("Needs Full 3D") with
  Software and Hardware 2D. With Full 3D,
  Alt+drag on the battlefield (Option+drag on a Mac) turns the camera
  about the point under the pointer, and Alt+Shift+drag pans it; Alt or
  Option with the middle button turns it too. Alt+R (Option+R) puts the
  classic view back. A match always starts in the classic top-down view,
  and Off keeps it there. While an order or a building is armed, Alt+click
  still places it unsnapped (the click snap's override key) and leaves the
  camera alone. With Software or Hardware 2D, Alt and its drags,
  Alt+R and Alt+U keep their classic uses. The rotated view is drawn by the graphics card
  through Metal on a Mac or Vulkan elsewhere: on Windows 7 to 11 and Linux
  where the card's driver offers Vulkan, but not on Windows XP or 95 to
  Me. Where neither can be used, the first turn fails once and the view
  stays classic, and Alt keeps its other uses for the rest of the run.
- **Unlocked Camera**, Off by default, locked ("Needs Full 3D")
  with Software and Hardware 2D, and ("Needs 3D camera") while 3D camera
  is Off. On lets the camera turn beyond the
  angles at which the game's flat art still looks right. Alt+U (Option+U)
  turns it On or Off during a match and keeps the choice.

### Units

How units, wrecks and their shadows are drawn.

- **Zoomed out units**, Rendered or Dots, Rendered by default; Icons is
  shown but cannot be chosen yet. It says how units are drawn when the
  view is zoomed out farther than After zoom. Rendered draws every unit,
  wreck and shot as at any zoom, however far out the view goes: on a large
  map zoomed out to the whole map that takes a fast processor, and memory
  for every map pixel in view, and where a computer cannot spare an eighth
  of its memory for that, its units are drawn as dots there. Dots draws
  each unit as a small square of its owner's colour, framed while
  selected, with no health bars; a frame of the whole map then costs no
  more than one at half scale. Clicks, drags and orders work either way,
  and a click on a unit's dot, or where it would be, picks the unit. It
  takes effect at once.
- **After zoom**, 1/2, 1/3, 1/4, 1/6, 1/8, 1/12 or 1/16, 1/6 by default,
  locked ("Needs Dots") while Zoomed out units is Rendered. Farther out
  than this share of the game's scale, units are drawn as dots; closer in,
  as models. 1/6 is about where units stop being told apart. With Maximum
  zoom out at Automatic the view never goes farther out than 1/2, or 1/6
  with Full 3D, so choose a farther Maximum zoom out to
  see the dots.
- **New unit shadows**, On by default. It says which shadows units, their
  wrecks and their shots cast where the graphics card draws the
  battlefield (Full 3D). On, Open Annihilation's: every
  unit's shadow is laid on the ground, and over the metal patches and
  other flat features lying on it, under everything that stands on it,
  so shadows that overlap darken it once and a shadow never falls across a
  tree or another unit, and an aircraft's shadow has a soft edge. Off, the
  original game's: each unit casts its shadow as the game drew it, with
  the unit, darkening the ground and whatever stands under it, the same
  kind of shadow as the trees and rocks cast, which comes with their own
  art. With Software or Hardware 2D the processor draws the
  original game's shadows whatever it says. It changes only what your
  screen shows, never the game, and takes effect at once, in a multiplayer
  game or a replay too.
- **Sun shadows**. Drawn for Full 3D, which keeps a depth
  buffer, and not on a light computer. A stored 0 turns them off. A stored
  1 draws them for that picture. A picture the processor draws
  (Software or Hardware 2D) does not draw them, whatever the stored value.
  The card draws the frame's units, buildings and scenery once from the
  sun, into one picture 2048 by 2048. The ground and the scenery compare
  that picture with a small bias. A painted picture casts with its
  transparent parts left out, so the shadow has that picture's outline.
  A whole unit takes one brightness, judged low on the unit, and does not
  shadow itself. Edges are softened over three by three texels, and a
  second shadow on the same place does not darken it again. A fully
  shadowed surface keeps 128/255 of its brightness. While they are drawn,
  a unit does not also draw its original shadow. With the setting off, or
  no sun stored for the map, the picture is unchanged. The preferences key
  is `open-annihilation.sun-shadows`, 1 or 0. The Graphics page does not
  list it yet. The sun comes from a graphics pack, which may hold nothing
  else. It changes only what your screen shows, never the game, and takes
  effect at once.

### Effects

The light, glow and fog drawn over the battlefield.

- **Explosion flash**, Off, Reduced or Full, Full by default. Every
  explosion lights up the ground around it for under a second, brightest at
  its centre and nearly white where flashes overlap, as the game always
  drew it; when a unit is destroyed each piece that bursts flashes, so a
  big battle can light the battlefield white. Reduced lights it at half
  strength; Off draws no flash at all. A mod can design its explosions to
  flash less ([ui.explosion-flash](mods/standard-hacks/ui.explosion-flash.md)),
  and the lower of the two is drawn, so a mod can never make them flash
  more than you chose. It changes only what your screen shows, never the
  game, and takes effect at once, in a multiplayer game or a replay too.
  Choose Reduced or Off if flashing light is uncomfortable for you.
- **Fog of War**, Classic or Smooth, Smooth by default. It says how the
  graphics card draws the edges of the fog of war (Full 3D): the black over ground never seen, and the greyed ground seen
  before but out of sight now.
  - **Classic**: hard edges that step from sight cell to sight cell, drawn
    through the game's own fog tiles, as the original game drew them. The
    greyed band along an edge reaches a few pixels past the black, and
    under the game's dithered fog (`+dither`) that band, like all ground
    out of sight, has every other pixel blacked out: the thin chequered
    fringe the original game shows. Zoomed in or out the dither stays one
    screen pixel fine, as the original game's is at its own scale.
  - **Smooth**: soft edges that fade across each sight cell.

  Under Smooth the dithered fog darkens ground out of sight evenly, by the
  tone the original game's dither averages to.

  While the processor draws the battlefield (Software or Hardware 2D) the
  fog is always Classic, as the original game drew it. It
  changes only what your screen shows, never what any player can see, and
  takes effect at once, in a multiplayer game or a replay too.

  The processor's dither is one screen pixel fine at every zoom too; where
  the graphics card enlarges the processor's picture (Basic, zoomed in) it
  is drawn as the even darkening it averages to.
- **Coloured weapon lighting**, **Nanolathe glow**, **Wreck glow** and
  **Heat distortion**, each from 0% to 200% in steps of 10%. By default
  with Full 3D, Coloured weapon lighting and Nanolathe
  glow are 20%, Wreck glow 30% and Heat distortion 40%; below Full all four
  are 0%, so Off and Basic keep the game's own look. Setting Hardware
  acceleration from Full to Basic or Off turns all four to 0%, and back to
  Full turns each to its own default; below Full each can still be turned
  on. Kingdoms keeps coloured weapon lighting and heat distortion at the
  percent it already stores, as its own page says, and does not move them
  with the renderer. Zero leaves the effect out
  and 100% draws it at its standard strength. A weapon lights in the colour
  its shot is drawn in: a laser or a lightning bolt in its beam's colour,
  shells, plasma and missiles in a warm light. The lighting sliders change how bright a light is, never how
  far it reaches or how long it lasts; Heat distortion changes how far the
  shimmer moves the picture. They apply in the classic and the rotated
  view and take effect at once, in a match too. A saved Off or On from an
  earlier build reads as 0% or 100%.

### Water

The sea's own effects, which Full 3D draws.

- **Water ripples**, **Coastal waves**, **Underwater shimmer** and
  **Naval reflections**, each from 0% to 200% in steps of 10%: by default
  Water ripples 60%, Coastal waves 30%, and Underwater shimmer and Naval
  reflections 100%. They are locked ("Needs Full 3D") with
  Software and Hardware 2D. They apply in the classic and the
  rotated view, and zero leaves the effect out.
  - **Water ripples** move the map's own water art gently in one direction
    the map keeps, the same after a saved game is loaded: broad swells and
    fine ripples at different speeds, the finer ones shown only up close.
    What lies on the sea bed, such as an underwater metal patch, moves with
    the art and lies under the water's foam and rings, while the shore and
    land stay still. Only what the map's picture paints as water moves: a
    river's bank of rock or sand that the map sinks below the sea stays
    still, as the map paints it. The water's colours are those the picture
    shows over its deepest water, and the lighter shallows nearer them than
    the land's colours, so blue, green, acid and icy water all count; on a
    map that paints its shallows in the land's own colours, such as sand
    tinted green, those shallows stay still too. Visible naval shots and
    hits stir the water around them, and shells that strike the water
    splash. Torpedoes and their hits stay at their depth and make no
    splash.
  - **Coastal waves** run toward the shore, gentler on small, sheltered
    water. They follow the waterline the map's picture paints, which on a
    river with a sunken bank lies under the sea, and lie on the painted
    water alone, never on the bank. Their foam takes the colour of the
    map's picture under it, lighter than the ground there, so that it
    blends with sand, grass, rock, snow or dark water rather than drawing
    a white line round every shore.
  - **Underwater shimmer** tints and lights only the parts of units,
    wrecks and shots that are under the water, more the deeper they lie;
    what stands above the water keeps its colours. In the rotated view,
    where it lights the sea bed too, it lights only what the map's picture
    paints as water, so a sunken bank, and what lies on it, keeps its
    colours. In the classic and the
    rotated view, scenery the map draws in its own art, such as an
    underwater metal patch, keeps the colours the map gives it, as the
    water's art around it does, so that it blends into the water as the
    game draws it. Explosions keep their colours too, as the game draws
    them, even one that goes off on the sea bed, as a hovercraft's does
    when it dies over water. At 0% your own units under the
    water are darkened and tinted blue as the game draws them at every
    other renderer.
  - **Naval reflections** draw a faint, soft picture of each visible
    surface ship on the water, mirrored under its hull: each part of the
    ship shows as far below its waterline as it stands above it, fainter
    the higher it stands. They fade as the view turns flat.

  Kingdoms offers the same four rows. A player who has not chosen starts
  them at 0%, so the picture is the one Kingdoms draws with the rows left
  alone, and the view from above stays that picture. With any of the four
  above 0%, Kingdoms draws the view from above with the same Full 3D drawer
  as the turned view, so the rows act there too. Total Annihilation starts
  them at the defaults above. Each game
  keeps its choice under its own key: Kingdoms uses
  `open-annihilation.kingdoms.water-ripples.intensity` and the three keys
  beside it for coastal waves, underwater shimmer and naval reflections.
  Off Full 3D the rows are locked, "Needs Full 3D". A map with no sea shows
  no change, and the rows stay choosable. A lava world, and a sea that
  swallows shots, follow the same rules.

  They follow the map's sea. On a lava world (a map whose OTA sets
  `lavaworld=1`) the lava shows none of the four, as the game draws it:
  no ripples, waves, rings or splashes, no shimmer on what lies in it and
  no reflections, and shots that land in it show the game's own lava
  splash. Where the map's sea swallows shots without a splash
  (`nosealeveltrigger=1`), shots and naval guns leave no rings or
  splashes on it; its waves stay. A map whose water does damage
  (`waterdoesdamage=1`, such as an acid world) keeps all four.

  Fine detail fades as the view zooms out, and the reflections of distant
  fleets are kept few. These effects change only what your screen shows,
  never the water's depth, movement or what any player can see. With
  shadows on, Full 3D and **New unit shadows** On, an
  aircraft's shadow also has a soft edge, a little wider once it climbs to
  cruise height above the ground or water under it; it keeps the place and
  the darkness it has at every other renderer.

![The end of the Graphics section: the last sliders of the Water part at their defaults, Coastal waves at 30%, Underwater shimmer at 100% and Naval reflections at 100%, each with its hint.](images/settings/graphics-2.png)

### Graphics packs

One switch for each [graphics pack](graphics-packs/README.md) in your
`Graphics` folder that is for the game you are playing. The row shows the
pack's name, with its version under it.

- A pack's whole-picture effects (`effects` in its manifest: vignette, warm,
  cool, mono, sharpen) cover the battlefield in Full 3D, in the usual view
  and when that view is turned or tilted. With none bound, the turned view
  is not read back for them. Software and Hardware 2D do not draw them.
- Each pack is **On** until you turn it off. **Off** leaves the pack out:
  the game draws its own pictures and models again, or those of another
  pack that replaces the same ones. The change shows in the next frame, in
  a match too, with no restart: in Total Annihilation as soon as you move
  the switch, in Kingdoms when you press OK. Turning the pack On brings its
  pictures and models back.
- The switches work with every renderer, and none is locked during a game.
- With no pack installed for the game you are playing, the heading and the
  rows are not shown. A pack for the other game has its row there.
- A pack that a mod carries has no row: it comes and goes with the mod.
- The section lists the first 16 packs. A pack after those has no row and
  stays as it was last set, On if it never was.
- Restore defaults turns the listed packs On.
- Only your choice is stored, under
  `open-annihilation.graphics-pack.<id>` with the pack's id, as `0` or `1`.
  A pack you never switched has no key and is On. Uninstalling a pack may
  leave its key, which a pack of the same id installed later reads.
- All the packs together may use an eighth of the computer's memory, and
  512 MiB at most. The game draws its own art for what does not fit, and its
  log names each file left out
  ([what the enhancements cost](#what-the-enhancements-cost)).

A [shader package](mods/shader-packages.md) in your `Shaders` folder has no
row. `open-annihilation.shader-packages` turns all of them on (1, the
default) or off (0). The shaders inside a graphics pack go with the pack's
switch.

Some computers start with other defaults, which Restore defaults puts back
and which a value you choose always replaces:

- a **light computer**, one with a single processor, a processor without
  SSE2 (a Pentium III or an Athlon XP) or less than 512 MB of memory,
  starts at 800x600 (640x480 when its desktop is smaller), at 60 frames a
  second, with Enhanced anti-aliasing off;
- a **Raspberry Pi** starts at 60 frames a second;
- a **Steam Deck** starts at its screen's rate, 60 frames a second on the
  LCD model and 90 on the OLED, with the touch controls' Control size at
  Larger ([Steam Deck](installation/steam-deck.md)).

## What the enhancements cost

Both games draw these enhancements with the same code, so each has one
setting, one limit and one fallback. Except where the table names a game,
it holds for Total Annihilation and Kingdoms alike.

| Enhancement | Setting | Most it may use | Without it, or past the limit |
|---|---|---|---|
| Graphics packs | [A switch for each pack](#graphics-packs), `open-annihilation.graphics-pack.<id>`. On | An eighth of the computer's memory for all packs together, at most 512 MiB: 32 MiB of 256 MiB, 128 MiB of 1 GiB, 512 MiB from 4 GiB. A single picture or model is at most 256 MiB | The game's own picture or model. A pack that is off is not read. A file with no room left is not read either, and the log names it |
| Shader packages | `open-annihilation.shader-packages`, 1 or 0. On | 256 KiB of source for each shader, and one more draw for each unit it takes. Full 3D only | The unit's usual look. A shader the card refuses does the same. Kingdoms runs them while the camera is turned or zoomed in, and draws the usual look from straight above |
| Sun shadows | [Sun shadows](#units), `open-annihilation.sun-shadows`, 1 or 0. Full 3D only | The processor fits the sun's view. The card draws the casters once into a picture of 2048 by 2048 and reads three by three texels for each fragment of the ground and the scenery | The game's own shadows |
| Enhanced anti-aliasing, Full 3D | [Enhanced anti-aliasing](#renderer), `open-annihilation.anti-aliasing`. Off | 4 bytes for each sample: 127 MiB of the card's memory for a 1920 by 1080 battlefield at 4x, and a quarter more zoomed out. The card's largest texture and the computer's free memory set the limit. The turned view takes at most 4,096 by 4,096 samples, with a depth of 4 bytes for each besides: 2x for that battlefield | The next level down that fits, to Off. The setting's hint says when fewer samples are drawn |
| Unit supersampling, Software and Hardware 2D | The same setting. Off | 16,777,216 samples for one unit. The time grows with the samples: 4x draws 16 for each pixel | The highest level that fits the unit, to Off. Kingdoms draws its units without it in these renderers |
| Terrain of larger maps | None. The limit follows the computer | Kingdoms' ground: a sixty-fourth of the computer's memory, at most 192 MiB, which is 4 MiB of 256 MiB. A graphics pack's picture of a whole map: 192 MiB, in either game | Kingdoms drops ground that is out of view and loads it again when it is seen. A pack's picture is kept at a lower scale, or the map keeps its own ground |

With every setting in the table off, a battle takes the time and the memory
it takes with nothing installed, whatever is in your `Graphics` and
`Shaders` folders. The smallest computers, with 128 MB of memory for Total
Annihilation and 256 MB for Kingdoms, draw with Software, where only
graphics packs, unit supersampling and the ground of larger maps apply.

## User Interface

![The top of the User Interface section: Menu scaling Sharp, Window frame Hidden in play, and HUD scaling On.](images/settings/user-interface.png)

The User Interface section says how Open Annihilation's own screens, the
window and the side panel are drawn, where OA's windows stand, whether
Escape opens the game menu, the look of OA's own letters, and the size of
the cursor. Each setting takes effect at once, except Window size, which
applies when you press OK; Interface size and Look show at once and are
kept when you press OK.

- **Menu scaling**, Sharp, Whole steps or Unfiltered, Sharp by default. It
  says how the menus, drawn at 640x480, fill the window, and how a game in
  full screen drawn at a Screen size of its own fills the screen, and takes
  effect at once.
  - **Sharp**: as large as the window holds, every pixel as wide as the
    next, where the graphics card can.
  - **Whole steps**: the largest whole-number scale that fits; the menus
    are smaller, with a black border, but every pixel is square.
  - **Unfiltered**: they fill the window as the game always drew them.

  Choose Whole steps for the crispest pixels, or Unfiltered for the
  original look.
- **Window frame**, Hidden in play or Always shown, Hidden in play by
  default. In a window, Hidden in play hides the window's title bar and
  borders while you play a game, so that only the battlefield shows, and
  brings them back while the game menu, or a panel it opens, is up and on
  every other screen, where the window can be moved and closed. Always
  shown keeps them on every screen. The battlefield keeps its size either
  way, and full screen has no frame to hide. It takes effect at once.
- **HUD scaling**, Off or On, On by default. On, the side panel with its
  minimap and build menu, and the top and bottom bars of a game, grow with
  the window up to twice the original game's size, as on a 1280x960
  window, and the battlefield takes the rest. Off, they keep the original
  game's 640x480 size on every window, and the battlefield takes all the
  room they leave. Clicks and the minimap follow either way, and at
  640x480 the two look the same. The touch controls keep their own sizes.
  It changes the battle's panels alone: a window of settings over the
  battle keeps its size either way. It takes effect at once, in a game too.
- **Interface size**, Auto, 100%, 150%, 200%, 300% or 400%, Auto by
  default: how large Open Annihilation's own screens are drawn. These are
  the settings, their notices and questions, the Library, the key editor,
  the map browser, the mutator and brain pickers, the update centre and
  its prompts, GET MAP in the battle room, the Add registry window, the
  check that you are a person, the battle room's player cards and the UI
  kit gallery. The 3.1c screens keep Menu scaling, the game's text keeps
  Text size and the side panel and bars keep HUD scaling.
  - **Auto** draws them at the nearest size to the window's height in
    pixels divided by 720, and a tie takes the larger size. While Use
    modern fonts for game text is On and those fonts opened, Auto chooses
    among 1x, 150%, 2x, 3x, 4x and so on: 1x below 900 lines, 150% from
    900, 2x from 1260 and 3x from 1800. While the modern fonts are Off, or
    they did not open, Auto keeps whole steps: 1x below 1080 lines, 2x
    from 1080 and 3x from 1800. Where one step smaller gives the screens
    the Large layout, or the layout Window size chose, and that size does
    not, Auto takes the step. Either way it is never below the display's
    own pixel density, so a phone keeps the smallest layout, and never
    larger than lets the smallest layout fit the window.
  - **A size you choose** is used as far as the smallest layout still fits
    the window, so 400% on a 1920x1080 window draws at 3x, and it never
    steps down. 150% is offered only while Use modern fonts for game text
    is On, because the game's own fonts draw only at whole steps; turning
    the modern fonts off while it is chosen sets 100%. Kingdoms always
    offers it.

  At that size each screen takes the largest of three layouts whose
  settings dialog fits the window with 24 points round it: Compact, the
  480x324 dialog of earlier versions; Regular, 720x486, from 768x534
  points; and Large, 960x600, from 1008x648 points. So a 640x480 window
  draws exactly as earlier versions did, 800x600 draws Regular, and
  1024x768, 1280x720 and 1280x800 draw Large, all at 1x. At 1920x1080 Auto
  draws Large at 1x with the game's fonts, where 2x would leave room only
  for Regular, and Large at 150% with the modern fonts on. At 2560x1440
  it draws Large at 2x, and at 3840x2160 Large at 3x.

  In a match the settings measure the whole window, less the safe insets
  on a touch screen: they are centred in it, or centred in the room right
  of the side column where the middle would cover the column and that
  room holds them, at no more than the side column's scale. With HUD
  scaling On, 640x480 shows Compact at 1x where it always stood, 800x600
  Regular at 1x, 1280x720 and 1920x1080 Large at 1x, 1920x1080 Large at
  150% with the modern fonts on, and 2560x1440 and 3840x2160 Large at 2x.

  Interface size takes effect as you choose it, so the open dialog and
  every OA screen redraw at the new size at once, and is never locked.
  Cancel puts back the size the dialog opened with; OK keeps the size you
  chose. Choose a larger size if OA's screens are small to read on a large
  display, or a smaller one to see more of a list at once.
- **Window size**, Auto, Compact, Regular or Large, Auto by default: the
  layout Settings, the Library and OA's other windows take, in the menus
  and in a match. Auto takes the largest whose dialog fits the window with
  24 points round it, as above. A layout you choose is used wherever its
  dialog fits the window whole, and elsewhere the largest that does, and
  Auto's scale then steps down for it instead of for Large, so on a
  1920x1080 window Compact draws at 2x. It applies when you press OK.
  Choose a layout if you want the same one on every window.
- **Reset window positions**: **Reset** puts every window you moved back
  in the middle, at once, and the hint then says "Every window is back in
  the middle." Cancel does not move them again. The places you gave the
  overlays are kept ([Arrange overlays](controls.md#arrange-overlays)).
- **Escape opens the game menu**, On by default, in Total Annihilation and
  in Kingdoms. The first Escape cancels an order, the next clears the
  selection, as in 3.1c, and one with nothing left to take back opens the
  in-game menu. On Kingdoms' main menu it opens the in-game menu's
  preview. Off, Escape never opens it.
- **Look**, Modern or Classic, Modern by default: the letters of Open
  Annihilation's own screens and overlays. These are Settings and its
  notices and prompts, the Library, the key editor, the brain and mutator
  pickers, the welcome setup, the UI kit gallery, the cards that show
  over the rooms, and the overlays in a match (the keys panel, the latch
  chips and the notices). It applies as you choose it, the open dialog
  with the rest; Cancel puts back the look the dialog opened with, and
  Restore defaults puts Modern back.
  - **Modern**, "OA's screens in a clear modern type.": labels, values and buttons in Barlow SemiBold, hints and small
    text in Barlow Regular, and the tracked capitals of window titles and
    section headings in Barlow Condensed. A line in Greek or Cyrillic,
    which Barlow lacks, is drawn whole in DejaVu Sans, so a word never
    changes typeface part way; Chinese, Japanese and Korean come from the
    language's own face, and emoji from Noto Emoji. Barlow is drawn sharp
    at its own size at every Interface size, 150% among them, and the
    layout is the same at each.
  - **Classic**, "Open Annihilation's own screens in the game's own
    fonts.": the game's two bitmap fonts at their own sizes, as 0.8.6 drew
    every OA screen. The colours, shapes and spacing are the same in both
    looks; only the letters differ.

  The 3.1c game's own screens, its menus, rooms, side panel, briefings and
  game text, keep the game's fonts in both looks. Game text has its own
  switch, Use modern fonts for game text, in
  [Language & Text](#language). A preferences file written before this
  setting existed, by 0.8.6 or earlier, reads as Modern too, so a player
  who updates sees Modern until choosing Classic. A file named with
  `--preferences-file` starts in Classic. The setting is
  `open-annihilation.ui.look`, `modern` or `classic`; any other text
  reads as the default.
- **Show Play Any Game**, On by default: "Single Player shows Play Any
  Game, to start any mission of a campaign. Off, typing DRDEATH there
  shows it." Play Any Game lists every campaign and its missions, and
  starts the one you choose. New Campaign opens the same screen, as in
  3.1c, whatever this setting says. 3.1c shows the button for Play Any Game
  itself only once **DRDEATH** has been typed on the Single Player menu
  ([Other codes](cheats.md#other-codes)); with the setting Off, Open
  Annihilation does the same. Its button, the
  bone, keeps its place between Load Game and Previous Menu and is drawn
  without the square of the menu's background it was cut with, so no box
  shows round it, over a mod's own menu too; on a menu whose other buttons
  stand on that place it moves to the nearest place clear of them and of
  the frames painted round them, centred between two frames where it lies
  between them. The
  setting is `open-annihilation.play-any-game`, `1` or `0`.
- **Cursor size**, 100%, 150%, 200%, 300% or 400%, 100% by default: how
  large the game's cursor is drawn, in a game and on every screen, with
  its point where the pointer is. 100% is the original game's size, and
  the 3.1c screens and games look exactly as they did. Choose a larger
  size if the cursor is small on a large or high-resolution display; no
  resolution changes it by itself. In a game the cursor is that many
  times the size of its sprite, in your display's own pixels. On the menus
  it is drawn above the picture instead of in it, that many times the
  size Menu scaling makes it. Kingdoms draws it into the menu and the
  battle at that size, with its point on the pointer. It takes effect as you choose it, and Cancel
  puts back the size the dialog opened with. The setting is
  `open-annihilation.cursor-size`, `100`, `150`, `200`, `300` or `400`;
  any other text reads as `100`.
- **Hardware cursor**, Off or On, Off by default: your system draws the
  game's cursor as its own pointer, so it moves with the mouse even when
  the game's frames come slowly. It is the cursor's original size whatever
  Cursor size says. Off, the game draws the cursor into each frame, as
  the original game does. With touch controls the game always draws it.
  It takes effect as you switch it. The setting is
  `open-annihilation.hardware-cursor`, `1` or `0`. In Kingdoms it takes
  effect with OK, and it is the same choice as Hardware Cursor on the Visual
  page of that game's own Options, kept as
  `RendererOptions\UseHardwareCursor`; neither game changes the other's.
- <a id="build-cards"></a>**Build cards**, Off or On, Off by
  default: a card beside the build picture under the pointer, at once and
  without a click. It shows the unit's name, what the unit is for, its metal
  and energy cost, or its mana cost in Kingdoms, and how long the selected
  builder takes to build it by itself, in minutes and seconds, when nothing
  runs short. What the unit is for is the game's own description in Total
  Annihilation. In Kingdoms it is whether the unit builds or carries units
  or produces mana, and its weapons; a unit that does none of these, such as
  a wall, has no such line. The card stands right of the build pictures in
  Total Annihilation and above them in Kingdoms, never over the picture
  under the pointer, and is drawn in the game's own font at HUD scaling's
  size. The line in the bottom bar stays as it is. No card shows with touch
  controls. It takes effect as you switch it. The setting is
  `open-annihilation.build-cards`.

  ![The solar collector's build picture under the pointer, with Build cards Off on the left and On on the right, where a card gives its name, Produces Energy, Metal 145, Energy 760 and Build time 0:08.](images/settings/build-cards.png)

  ![Build cards in Kingdoms: over the watch tower's build picture a card gives its name, Weapons: Arrow, Mana 2751 and Build time 0:30.](images/settings/build-cards-kingdoms.png)

## Accessibility

![The top of the Accessibility section: Colour vision Off, Shape cues Off and the colour preview.](images/settings/accessibility-1.png)

![The end of the Accessibility section: Overlay places greyed, Needs Move overlays, then the practice pad: Try it here, "Press a key, alone or with Shift, Ctrl or Alt.", its well, "Keys pressed here never reach the game." and Turn every helper off, greyed while every helper is off.](images/settings/accessibility-2.png)

The Accessibility section gathers colour, speech, the focus ring and the
input helpers in one place.
[Accessibility](accessibility.md) is what a player meets: the colour-vision
modes, the shape cues, the focus ring, the keyboard and what is spoken.
[Keys](keys.md#accessibility) lists each helper, what it does in a match
and where it is kept. Each
setting takes effect at once, and Cancel puts back what the section held
when Settings opened. A locked row, Shape cues under Achromatopsia, is
skipped by Tab. Its reason is only written beside it.

- **Colour vision**, Off, Protanopia, Deuteranopia, Tritanopia or
  Achromatopsia, Off by default. It changes team colours, the minimap,
  bars, the war map and status colours on this machine only. The preview
  below Shape cues shows the ten player colours, then OK, caution,
  danger and information, in the mode you chose.
- **Shape cues**, Off or On, Off by default. On, player markers, side
  symbols, notched bars and a mark on every status are drawn. Choosing any
  mode other than Off turns Shape cues on. Choosing Off does not turn them
  off. In Achromatopsia the row stays on and is locked, and it says
  "Achromatopsia keeps shape cues on".
- **Screen reader**, Automatic, On or Off, Automatic by default. Automatic
  works with a screen reader, such as VoiceOver, Narrator, NVDA or JAWS,
  while the system says one is running. On also works with one the system
  does not report. Off never does. On Windows older than Windows 10,
  including 8, 7, Vista, XP and the Windows 95 package, the game speaks
  with the system's own voice instead: under Automatic while a screen
  reader is running, and under On always. The Windows 95 package leaves
  the screen-reader support out. When that package also has no voice, the
  row says "Nothing on this system can speak."
- **Speak chat**, Off, Pages only or All, All by default. All speaks chat
  lines, whispers, pages and someone joining or leaving a chat room. Pages
  only speaks pages, the short messages one player sends another. Off
  speaks none of them.
- **Speak lobby changes**, Off or On, On by default. On speaks a player
  joining or leaving the battle room, a change of ready, side, colour,
  team, map or option, the countdown, and the host leaving. Your own
  changes are not spoken. It covers the battle room only. In Kingdoms a
  change of side, colour or team is spoken by the name the room shows.
- **Speak the ticker**, Off or On, Off by default. On reads the news line
  that runs across the screen aloud, which says the same things again and
  again. Kingdoms leaves this row off its list: that news line is not one of
  its screens. Colour vision, Shape cues, the colour preview, Speak chat and
  Speak lobby changes are the same rows in both games.
- **Always show focus**, Off or On, Off by default. On, the focus ring is
  drawn on the first item when a screen opens.

Beside the rows, or under the last one at Compact, a practice pad lets you
try the helpers before a match. It says what to try with the helpers that
are on ("Tap Shift, then press A." while Sticky modifiers is on), shows
the keys held, latched or locked, says what the last key did (latched,
locked, let go, counted, too short for Slow keys, bounced, or held long
enough for Hold to confirm, whose bar fills while you hold Ctrl + D), and
says that keys pressed there never reach the game. The pad takes Shift,
Ctrl, Alt, the letters and the digits while Accessibility is open; Tab,
the arrows, Enter, Escape and the other keys work the dialog as anywhere
else. **Turn every helper off** turns Sticky modifiers, Hold to confirm, Slow keys, Bounce keys, the
Order wheel and Pointer keys off at once; it is greyed while they are all
off.

- **Hold keys that latch** shows how many latchable actions the layout in
  use has turned on, of how many the game offers, as "2 of 7", and
  **Choose…**. Choose… opens the key editor on Latchable, over the
  settings. Key layout's Edit keys… still opens the editor on All. A key
  that latches works as a switch: press once for on, again for off. A label
  in the battle shows which are on.
- **Sticky modifiers**, Off or On, Off by default. A tapped Shift, Ctrl or
  Alt holds for the next key or click. Tap twice to lock it.
- **Hold to confirm**, Off or On, Off by default. Self-destruct, surrender
  and quitting need a long press. A ring fills as you hold.
- **Long press**, 200 to 1000 ms in steps of 50, 500 ms by default: how
  long a hold is, for Hold to confirm and for keys bound to a hold.
- **Slow keys**, Off, then 50 to 1000 ms in steps of 50, Off by default. A
  key counts only after it is held this long, for a hand that brushes
  keys.
- **Bounce keys**, Off, then 50 to 1000 ms in steps of 50, Off by default.
  A second press of the same key this soon is ignored.
- **Order wheel**, Off, Hold right or Hold middle, Off by default. Holding
  that mouse button opens the order wheel at the pointer.
- **Pointer keys**, Off or On, Off by default. The numpad moves the
  pointer; 5 clicks, 0 right-clicks.
- **Double press**, System, then 200 to 1000 ms in steps of 50, System by
  default. System uses the system's double-click time. Two presses this
  close are a double press, and two clicks a double click.
- **Key repeat delay**, System, then 150 to 1000 ms in steps of 50, System
  by default: how long you hold a camera, speed or page key before it
  repeats. **Key repeat rate**, System, then 2 to 30 a second, System by
  default: how fast it then repeats.
  These settings also apply to build spacing and rotation, and to focus,
  list and page keys in menus, including Settings and the Library. With
  both at System, the system controls repeat. Choosing only a delay gives
  10 repeats a second. Choosing only a rate gives a 500 ms delay.
- **Drag threshold**, 32 to 96 px in steps of 8, 32 px by default: how far
  a press may move and still be a click.
- **Edge scrolling**, Off or On, On by default. Off stops the view
  scrolling while the pointer rests at the window's edge. Arrow keys, and
  the touch controls' edge band while a drag is held, keep moving the view.
- **Move overlays**, Off or On, Off by default. On, the keys panel, the
  chat line over the battlefield and the latch chips stand where you put
  them; off, where the game puts them, and your places are kept.
- **Overlay places**: whose places the overlays stand at, and
  **Arrange…**, which can be pressed while Move overlays is on, and says
  "Needs Move overlays" while it is off. It opens a
  picture of the match where you drag them on a grid; each window size
  keeps its own places ([Arrange overlays](controls.md#arrange-overlays)).

## Touch

![The top of the Touch section: One-finger drag Automatic, Hold delay 350 ms and QUEUE and ADD Stay on.](images/settings/touch.png)

The Touch section shows while the game has touch controls: always on an
iPhone and an iPad, on a touch screen once a finger touches it, and with
`--touch-controls`. In Kingdoms the page appears once a finger touches the
screen, or on a phone. Each setting takes effect at once. QUEUE and ADD,
Haptics and Control size use the same defaults in both games.

- **One-finger drag**, Automatic, Box or Scroll, Automatic by default:
  what a finger dragged across the battlefield does. Automatic draws a
  selection box on a tablet and scrolls the map on a phone. A hold then a
  drag always draws a box, and two fingers always scroll.
- **Hold delay**, 250 to 700 ms in steps of 50, 350 ms by default: how long
  a finger stays down before it counts as a hold, which opens the order
  menu or a control's help. Raise it if holds start when you mean to tap.
- **QUEUE and ADD**, Stay on or One action, Stay on by default: whether a
  tapped QUEUE, ADD or x5 stays on until it is tapped again, or turns off
  after the next order or selection.
- **Haptics**, On by default: a short vibration as a touch control acts.
- **Left-handed layout**, Off by default: the minimap and the thumb
  controls on the right, the orders on the left.
- **Control size**, Standard, Large or Larger, Standard by default: how
  large the touch controls are drawn; the game's own screens keep their
  size.

[Touch controls](touch-controls.md#touch-settings) describes them with the
gestures they change.

## Controller

![The top of the Controller section: Scheme Trackpads, Right trackpad Relative and Pointer speed 100%.](images/settings/controller.png)

The Controller section shows once a gamepad has been used in this run.
Each setting takes effect at once.

- **Scheme**, Trackpads or Sticks, Trackpads by default. With Trackpads
  the Steam Deck's right trackpad points and the left one moves the map;
  with Sticks the right stick points and the left one moves the map. A
  gamepad without trackpads plays Sticks.
- **Right trackpad**, Relative or Absolute, Relative by default: the
  pointer moves as the thumb slides, or each point of the pad is a point
  of the view.
- **Pointer speed**, 50% to 300%, 100% by default; **Pointer
  acceleration**, Off, Low or High, Low by default, so that a quick slide
  moves the pointer further; and **Trackpad glide**, Off by default, which
  keeps the pointer moving after a quick flick. Change them if the pointer
  feels too slow, too fast or hard to place.
- **Right stick**, Zoom, Pointer or Nothing, Zoom by default: Zoom zooms
  the view about the pointer and, while building, turns the build page
  with a flick.
- **Magnetism (stick pointer)**, On by default: the stick's pointer
  settles on a lone unit near it.
- **Gyro pointer**, Off by default, or on while the right pad is touched,
  while the right stick is touched, or always, and **Gyro speed**, 50% to
  400%, 100% by default: turning the controller fine-tunes the pointer.
- **Haptics**, Off, Light or Strong, Light by default: small ticks and
  bumps felt through the controller.
- **Button prompts**, Automatic by default, or Steam Deck, Xbox,
  PlayStation, Nintendo or Off: the style of the button pictures the
  controls and rings show. Choose one if Automatic picks the wrong style
  for your gamepad.
- **Left-handed**, Off by default: the two sides' roles swapped, so the
  left pad points.
- **Control size**, **Hold delay** and **QUEUE and ADD**, the same settings
  as in Touch.

While the gamepad reaches the game through Steam Input, the section starts
with a notice in amber: Steam then hands the game the trackpads and back
grips as a mouse and keys, so turn Steam Input off for Open Annihilation to
use them here. [Gamepad controls](controllers.md#controller-settings) gives
each setting's choices and default, and what every input does.

## Game files

![The Game files section: Installed reading 3.1c, Core Contingency, Battle Tactics and music, with Manage…, Include in device backups Off, and Where the files are.](images/settings/game-files.png)

On an iPhone or an iPad, the main menu's settings have a Game files
section for the Total Annihilation files copied onto the device:

- **Installed**: what is installed, its size and the free space, and
  **Manage…**, which opens the Game files screen to check, add, replace or
  remove the files.
- **Include in device backups**, Off by default: the game files go into
  the device's backups too. They are large, and can always be copied
  again.
- **Where the files are**: the folder that holds them.

[Game files](game-files.md#managing-the-game-files) describes managing
them.

## Downloads

![The top of the Downloads section: Check for content updates at Automatically, Install ID On with its hint, and under that hint the line "Made at your first download.".](images/settings/downloads-1.png)

![The end of the Downloads section: Install ID On with "Made at your first download.", Downloaded files reading "Nothing kept" with Empty greyed, and Registries with the button Open the Library….](images/settings/downloads-2.png)

Downloads says when Open Annihilation looks for new content, holds the
install ID a registry asks for, and keeps the files downloads leave behind.
The registries themselves are in the Library.
[Downloads and privacy](downloads.md) explains each of them, and what a
download sends and records.

- **Check for content updates**, Automatically, Only when I open the
  Library or Never, Automatically by default: when OA fetches the
  registries' lists, which say what can be downloaded and which updates
  wait. Automatically fetches a registry's list as the game starts when the
  list it has is more than 6 hours old, and when the Library opens; Only
  when I open the Library, only then; Never, only when you ask
  ([when OA checks](downloads.md#when-oa-checks-for-content)). Whichever
  you choose, OA installs nothing until you press a button. It takes
  effect when you press OK.
- **Install ID**, On by default: a random number that lets Core Prime stop
  automated downloads, made at your first download from its registry.
  Turned off, you can browse the Library, but downloads from that registry
  are off; installed content keeps working. Before an ID is made, the
  line under the hint says "Made at your first download.". Once one exists,
  a row labelled **Your install ID** shows it in part, as
  "7f3a90d2 · · · c91e", or "Off" while the switch is off, and **Reset**
  replaces it with a new random one at once. Each registry that asks for
  an install ID has its own,
  labelled "Install ID · *registry*" when there is more than one. The
  switch takes effect at OK; RESET acts at once, and Cancel does not undo
  it. Entering an expansion whose registry needs an install ID, while that
  ID is off, asks to turn it back on. When the game already has that
  registry's list, from this start or an earlier one, the question names
  the registry, and names both checks when either of them is off. A player
  with a check off and no list kept sees the checks question first, then
  the install-ID question. When the question comes as you press ENTER,
  Turn on goes on to the update check first. A question asked once the
  catalogue has answered goes straight to the fetch. Cancel stays on the
  main menu and leaves the ID off. A quiet start, or a start with -y,
  writes the question to the log and changes no setting. The download then
  stops with "Downloads are off for Core Prime." when that is the registry.
- **Downloaded files**: how much the download folder keeps for resuming and
  repairs, or "Nothing kept". **Empty** removes those files at once; it is
  greyed while nothing is kept, or while a download is using them.
- **Registries**, on the main menu only: **Open the Library…** opens the
  Library on its Registries tab, where every registry is listed, switched,
  removed or added. During a game the row is not listed. [The Registries tab](library.md#the-registries-tab)
  and [Registries](downloads.md#registries) explain adding one, mirrors and
  what "not reviewed" means.

During a game RESET and EMPTY are locked ("Locked during a game", as every
other locked row says). The check and the install-ID switch can still
change.

## Updates

![The top of the Updates section on a desktop, over the main menu: the card reading Installed 0.8.7 and Up to date with Check now, then Check for updates at Automatically.](images/settings/updates-1.png)

![The same card while a release is offered: 0.8.8 is out, You have 0.8.7. The update is 24.5 MB., Download update and Skip this version, and the note that saved games, settings and mods stay as they are.](images/settings/updates-2.png)

![The end of the Updates section: Check for updates at Automatically, Install updates at Ask each time, and Previous version · 0.8.6 with Roll back….](images/settings/updates-3.png)

Updates says where an update of Open Annihilation stands, and when the
game looks for one, downloads it and installs it. The three pictures come
from the game itself, Settings at Compact over the main menu of a 640 by
480 window, cut to the dialog and drawn at 2×, so they list no Touch,
Controller or Game files; the version running there is 0.8.7, and 0.8.6
is kept.

- **The card** at the top: "Installed" and the version you are running,
  the state ("Up to date", "0.8.8 is out", "Downloading 0.8.8", "0.8.8
  is ready", "Not checked yet", "OA never checks" and the others
  [Updates](updates.md#where-an-update-stands) lists), a line of detail
  (the size of the update, the bytes done and the time left, or what
  went wrong), a bar while a download moves, amber while it is paused,
  the state's actions as buttons, the first in the accent, and a note
  under them. The actions are those the state allows: **Check now**;
  **Download update** and **Skip this version**; **Pause** or **Resume**,
  with **Cancel download**; **Install when I quit**, or **Don't install
  when I quit** once it is scheduled, with the action that installs now,
  named for the way this copy installs (**Install and restart**, **Open
  the installer** or **Close the game**); **Try this version** for a
  release you skipped; **Try again** and **Show details** after a
  failure. They act at once, and the dialog stays open. While a check
  runs the card has no button. With Check for updates at Never the card
  says "OA never checks" and offers no Check now.
- **Download automatically**, Off unless you turn it on. Off, OA asks
  before it downloads a release, as the hint says. On, a release that can
  be installed here starts downloading at the settled main menu, and
  stops during a match. It takes effect when you press OK. The setting is
  `open-annihilation.update-download`, `0` or `1`. Absent reads as off,
  so a found update is not fetched until you press Download update.
- **Check for updates**, Automatically, Only when I ask, or Never,
  Automatically by default. Automatically looks at every start and every
  hour while the game runs. The first look waits until the main menu has
  settled. A later one runs at a menu, in a match or in a dialog, and a
  release found during a match waits for the next main menu. Only when I
  ask waits for Check now. Never makes no request, and Check now is not
  offered. It takes effect when you press OK. Cancel puts back the choice
  the dialog opened with. The hint says what the choice you have made
  does. While it is Never, Download automatically and Install updates are
  locked and say "Needs update checks": nothing finds a release for them.
- **Install updates**, Ask each time or When I quit, Ask each time by
  default. Ask each time asks with the ready prompt when a download is
  ready. When I quit schedules a ready release for the next time you quit,
  without asking. It takes effect when you press OK. The setting is
  `open-annihilation.update-install`, `ask` or `when-i-quit`.
- **Previous version · {version}**, shown only while a version is kept,
  with **Roll back…** and the hint "Roll back restores {version} and the
  settings you had before updating." Roll back… asks once, showing what
  comes back and what stays as it is
  ([Rolling back](updates.md#rolling-back)). OA restarts on the kept
  version with the settings it had, and the version you leave is not
  offered again until a newer release. The row is locked during a game,
  as RESET is.

While a download moves or is paused, the section list shows its share
beside Updates, as "41%", and "ready" once a release is ready or
scheduled. The header of every Settings page, and the Library's header,
show the same short words beside the version where they fit, such as
"0.8.8 · 41%" or "0.8.8 is ready".

[Updates](updates.md) says what the check reads, what it sends, and what
it keeps.

### What entering the Boneyards turns on

The Boneyards needs the online features: the check for updates, so the
game it plays is the latest Open Annihilation, the check for content
updates, so its expansion is the latest package, and the install ID of a
registry that requires one. When either check is Never, entering the
Boneyards asks "The Boneyards needs Open Annihilation's online features:
update checks and the content catalogue. Turn them on and continue?" That
sentence names both checks, as 0.9.0 did. When the game already has that
registry's list, from this start or an earlier one, and that registry's
install ID is also off, the one question names the checks and the install
ID: "The Boneyards needs Open Annihilation's online features: update
checks, the content catalogue and {registry}'s install ID. Turn them on
and continue?" When only the install ID is off, it asks "The Boneyards
needs {registry}'s install ID turned on. Turn it on and continue?" A
player with a check off and no list kept sees the checks question first,
then the install-ID question. `{registry}` is the registry's name. **Turn
on** sets each check that is Never to Automatically, and clears an install
ID the question named. When the question comes as you press ENTER, Turn
on goes on to the update check first. A question asked once the catalogue
has answered goes straight to the fetch. One check already on keeps the
choice you made, so Only when I ask, or Only when I open the Library,
stays as it was. **Cancel** changes nothing and stays on the main menu.
The two check settings are `open-annihilation.update-check` (Check for
updates:
`automatically`, `when-asked` or `never`) and
`open-annihilation.content-updates` (Check for content updates:
`automatically`, `library` or `never`). The install ID is
`open-annihilation.install-id.<registry>`, `off` while it is off. A run
with nobody to answer, such as `-y`, a headless run or a check, is not
asked and changes no setting; its log says what a player would have been
asked, and a needed install ID that stays off stops the download with
"Downloads are off for Core Prime." when that is the registry
([Entering the Boneyards](boneyards/entry.md#what-enter-does)).

## Game Content

![The top of Game Content: the copy in Documents, then Total Annihilation, Core Contingency and Battle Tactics, each "All files match", and the top of Total Annihilation Music.](images/settings/game-content.png)

Game Content lists each base game and expansion, its size, and what the
last check said. A bundle that is not in the copy says "Installed · not
checked" when the game plays it from the folder it was installed in, and
"Not added" when it is in neither. A bundle whose files differ is marked.

**Game folder**, the first row, names the folder the game you are playing
reads its files from. That is OA's own copy, in Documents › Open
Annihilation, and then the installation is not used or changed; or the
folder you chose, whose files OA plays where they are and does not change.
The buttons under the list act on OA's own copy:

- **Check the files**: **Check again** reads the copy on its own and the row shows "Checking…
  N%" until the result replaces it. The line under the button then says what
  the check found. A game that plays from its own folder has no copy to
  check, and the line says so. The dialog stays open and keeps drawing.
  The result is the one the presence record and the Boneyards entry read
  until the next start.
- Each stray archive the check found, a `.hpi`, `.ufo`, `.ccx` or `.gp3`
  file in a bundle's folder that the bundle does not list, has a row of its
  own, under the bundles: the file, its folder and its size, and
  **Remove…**. The game does not read such a file
  ([Game content](game-content.md#only-the-bundles-own-archives)).
  **Remove…** asks once, "Move rev31.gp3 to the trash?", with **Move to
  Trash** and **Cancel**. Move to Trash puts the file in the system's trash
  and checks the copy again. A phone or a tablet has no trash, so it asks
  "Delete rev31.gp3? This system has no trash." with **Delete**. A file
  that cannot be moved stays, and the page says why.
- **Copy the files**: **Copy again from…** asks for a folder or an installer and copies from
  it into the same folders. The bundle's row shows how far the copy has
  got, its bar, and Cancel. Cancel leaves the copy that was already there.
  Kingdoms' new files, and on Windows any file the game has open, go in when
  the game closes. The page then says "Restart the game to finish the repair."
  The dialog stays open and keeps drawing.
- **Show the files**: **Open folder** opens the Games folder in the system's file manager.

## Replays

![The Replays section: Record my games On, with its line, Keep replays for 30 days, with its line, and Open replay files with Open Annihilation On, with its line.](images/settings/replays.png)

Replays is where you choose whether the game keeps a recording of the
games you play, and for how long. [Replays](replays.md) says what a
recording is and where it goes.

- **Record my games**, On by default. On, the game records your games as
  replays, and [Recording a game](replays.md#recording-a-game) says which
  games it records. Off, the game starts no new recording; the replays you
  already have stay. It takes effect when you press OK, and applies from
  the next game: a game that is already running goes on as it started.
  Cancel puts back the choice the dialog opened with. The setting is
  `open-annihilation.replays.record`, `on` or `off`; only `off` turns it
  off.
- **Keep replays for**, 30 days, 90 days, A year or Forever, 30 days by
  default. It is how long the game keeps the replays it recorded. A replay
  you keep in the Library stays until you delete it, whatever this says.
  It takes effect when you press OK, and Cancel puts back the choice the
  dialog opened with. The setting is `open-annihilation.replays.keep`,
  `30-days`, `90-days`, `1-year` or `forever`; any other text reads as 30
  days. Kingdoms defaults to Forever, under
  `open-annihilation.kingdoms.replays.keep`, and deletes nothing while
  Forever is chosen.
- **Open replay files with Open Annihilation**, On by default, on Windows,
  Linux and macOS. On, a `.oademo` or a `.tad` file opens in this copy, and
  `.tkd` is registered on the same type. Kingdoms names `.tkd` in the hint
  as well, because keeping recordings forever is its default. On Windows
  and Linux the game registers them when you play, and
  again when you press OK after turning the switch on: `.oademo` and
  `.tkd` as this game's own replay type, and `.tad` offered beside it,
  never as the default. Turning it off withdraws that registration. On
  macOS and iOS the same replay type names both `.oademo` and `.tkd`. iOS
  and Android have no row. It takes effect when you press OK, and Cancel
  puts back the choice the dialog opened with. The setting is
  `open-annihilation.replays.open-files`, `on` or `off`; only `off` turns
  it off.

Settings reads the Replays settings from the preferences each time it opens,
so a change made elsewhere in the game shows here, and pressing OK with a
choice you left alone writes nothing.

**Restore defaults** turns Record my games On, sets Keep replays for to
30 days and turns Open replay files On, and OK then removes those keys from
the preferences file, so they follow their defaults. In Kingdoms, Restore
defaults sets group keys centre the view to Never and Keep replays for to
Forever, and OK removes `open-annihilation.kingdoms.group-keys-centre` and
`open-annihilation.kingdoms.replays.keep`, leaving the other game's shared
keys as they are.

## System

![The top of the System section: Your files with the folder path and Saves, Screenshots and Mods, Welcome setup with Show again, and File type registration.](images/settings/system-1.png)

System is where the game sits on your computer: your own folder, and which
of the game's file types this copy opens.

- **Your files** is not a setting: it shows where your saved games,
  screenshots, films, recordings and mods go, the Open Annihilation folder
  in your Documents folder unless you moved it. **Saves**, **Screenshots**
  and **Mods** open those folders in the system's file manager.
  **Screenshots** opens the photos as well as the screenshots. Films and
  the recordings of network games are in its `Films` and `Recordings`
  folders, which have no button. `Saves`, `Screenshots`, `Films` and
  `Recordings` each hold a folder for each mod, named after its id, and
  `default` for games without a mod. The installation guides say what each
  folder holds and how to move the folder
  ([macOS](installation/macos.md#where-it-keeps-its-files),
  [Windows](installation/windows.md#where-it-keeps-its-files),
  [Linux](installation/linux.md#where-it-keeps-its-files)).
- **Welcome setup** walks through the language, online features and the OA
  buttons again. **Show again**, then **OK**, clears
  `open-annihilation.first-run`, and the welcome shows at the next main
  menu. **Cancel** leaves it as it was. During a game the row is locked
  and says "Choose from the main menu." The welcome itself is
  [the first-run setup](first-run.md). In Kingdoms it is
  [the welcome over its main menu](first-run.md#in-kingdoms), which has a mark
  of its own.
- **File type registration**, on Windows, Linux and macOS. Eight switches,
  all On at first:
  - **Mod packages (.oamod)**
  - **Map packs (.oamap)**
  - **Language packs (.oalang)**
  - **Registry files (.oareg)**
  - **Mutator packages (.oamut)**
  - **Brain packages (.oabrain)**
  - **Key layout packages (.oakeys)**
  - **Launch files (.oalaunch)**: a launch file opened from the file
    manager starts the game in its battle room
    ([Opening a launch file](command-line.md#opening-a-launch-file))

  ![The end of the System section: the Mutator packages, Brain packages, Key layout packages and Launch files switches, each On.](images/settings/system-2.png)

  The hint says "Open these files with the game from your file manager."
  **OK** applies a switch you moved, at once. **Cancel** leaves every
  opener as it was when the dialog opened. A switch you do not move is
  left as it is, including a choice you made in the file manager. Starting
  the game does not put a type back.
  Each switch is kept as `on` or `off` under
  `open-annihilation.file-types.` and its extension (`.oamod`, `.oamap`,
  `.oalang`, `.oareg`, `.oamut`, `.oabrain`, `.oakeys`, `.oalaunch`). A missing key, or any text other than
  `off`, leaves the type on. Each switch acts on its own type alone: moving
  one never registers, withdraws or changes the opener of another.

  On Windows and Linux, a switch that is on makes this copy of the game
  the opener of that kind of file, and one that is off withdraws that
  registration. The file manager takes the change with no restart. On
  Windows the installer also associates launch files with the game for
  everyone who uses the computer. Launch files Off withdraws your own
  registration and hides that association from your Windows account alone:
  it sets the (Default) of `HKEY_CURRENT_USER\Software\Classes\.oalaunch`
  to an empty text, which names no program, so Windows asks which program
  to open a launch file with. The other accounts on the computer keep the
  association. On registers this copy for you again in place of the empty
  text. While the switch is off, a program you choose for launch files in
  Windows stays your choice.

  On a Mac, a switch that is on means Open Annihilation is the program
  Finder uses to open that type. The switch shows that choice as it is
  now, not only what was stored. Off hands the type back to the program
  that opens a zip archive (the six packages, usually Archive Utility)
  or plain text (a registry file or a launch file). The app keeps the type
  and its icon either way; only the program that opens it changes. If the
  system refuses, the log says so and the switch shows the choice the
  system kept. When macOS keeps Open Annihilation as the opener, the hint under
  File type registration names each type that stayed, in one sentence:
  "macOS kept Open Annihilation as the opener of .oamod. To choose another,
  select a .oamod file in Finder, then File › Get Info › Open with ›
  Change All." Several types are named together, and the sentence then
  says to select one of them. The line is there the next time Settings ›
  System opens in this run, and it goes away when every switch matches
  what you asked. [macOS](installation/macos.md) says the same for opening
  a file.
- **File types**, on iPhone and iPad, in place of the eight switches. The
  system takes the types from the app, and there is no way to choose a
  default opener, so there is no switch. The hint is one sentence.

## Developer

![The top of the Developer section: Enable developer mode Off, Show performance statistics Off, Performance graph at 2 s, UI kit gallery with its Show button, and the top of Update channel; the section list is scrolled to Developer, at its foot.](images/settings/developer.png)

The Developer section sits at the foot of the column, under the divider.

- **Enable developer mode**, Off by default. It lets you change the
  standard hacks of the mod being played, or of 3.1c without a mod, without
  editing the mod's `oamod.yaml`: turn a hack on or off and set its values,
  to try them before writing them into a profile. Off, the game plays the
  profile as it ships, and your changes are kept for when you turn it on
  again. On, they apply: a change to a view hack, which changes only what
  you see, at once, even in a running match, and a change to a sim hack,
  which changes the game itself, from the next match. A changed sim hack
  changes the profile's sim hash, as writing it into `oamod.yaml` would,
  so a game saved with it loads only with the same changes, and every
  player of a network game must have them. While it is on, a network
  game's battle room is told so.
- **Show performance statistics**, Off by default: the frame and tick
  times over the battlefield, the renderer in use and the graphics card it
  draws on, the card that draws Full 3D Mode's turned view once it has
  turned ([which card a laptop uses](troubleshooting.md#a-slow-frame-rate-on-a-laptop)),
  and a line saying
  whether the game shows in a window, full screen on the desktop's mode or
  full screen at a mode of its own (exclusive), the size it draws the
  battlefield at, and the display's size, refresh rate and scale (2x on a
  Retina display), as the `+stats` console command shows them. It works whether or not Developer Mode is
  on, and takes effect at once.
- **Performance graph**, 2 s, 5 s, 10 s or 30 s, 2 s by default: how many
  seconds of frames the graph under the statistics shows, so that a slow
  frame stays on it long enough to take a screenshot. The graph keeps its
  size: over a longer span each of its bars covers a longer slice of time
  and shows the slowest frame in it, so no slow frame is lost. While it is
  longer than 2 s the statistics' title names it, as "graph 10 s". It works
  whether or not Developer Mode is on, takes effect at once and starts the
  graph afresh. The setting is `open-annihilation.frame-graph-seconds`.
- **UI kit gallery** is not a setting: **Show** opens the gallery over the
  settings, every part of Open Annihilation's own screens in each of its
  states, at the size and layout the window gives them now (see Interface
  size, in [User Interface](#user-interface)). **Close** goes back to the
  settings.
  It is for checking how OA's screens look, and for people building
  them ([the UI kit](extensions/ui-kit.md)).
- **Update channel**, Stable or Testing, Stable by default: the feed the
  check for a new Open Annihilation reads. Testing releases come first and
  may be unfinished; Stable is the release every player gets
  ([the testing channel](updates.md#the-testing-channel)). It works whether
  or not Developer Mode is on, takes effect when you press OK, and looks at
  the channel at once. The setting is `open-annihilation.update-channel`,
  `stable` or `testing`.

Under them the section lists every standard hack, grouped by area, with a
switch for each and a control for each of its values. A retired hack, one
Open Annihilation no longer offers, is not listed, and a change to one kept
from an earlier build is left out. **Show active only**
shows only the hacks that are on, and **Restore profile values** clears
every change. Developer Mode keeps its changes for each mod apart. Restore
defaults turns it off but keeps the changes. The whole section scrolls as
one: the five rows, then the list, then Show active only and Restore
profile values, and the arrow keys walk from the rows into the list and on
to those two.

The hacks themselves are described in [Mod support](mods/README.md):
[Developer Mode](mods/README.md#developer-mode) in full,
[the table of every standard hack](mods/README.md#every-standard-hack), and
a page for each in [standard-hacks](mods/standard-hacks/).

## For one run: the command line

These options set a setting for one run without changing what is kept.
The row then shows "Set on the command line". The mod options choose the
mod for the run: the Library then says "The command line chose this run's
mod." and turns Play now and Switch off off.

| Option | Setting | For the run |
|---|---|---|
| `--max-fps N` | Maximum frame rate | N frames a second, 30 to 1000, or 0 for no limit |
| `--renderer=software`, `=hardware-2d` or `=full-3d` | Renderer | that renderer; `=legacy-3d`, which earlier versions took, runs as Full 3D and says so |
| `--hardware-acceleration=off`, `=basic` or `=full` | Renderer | Software, Hardware 2D or Full 3D, as the setting before the renderer named them; `--hardware-acceleration` alone is Full 3D |
| `--no-hardware-acceleration` | Renderer | Software |
| `--enhanced-mode[=on\|off]`, `--no-enhanced-mode` | Enhanced Mode | On or Off; no stored choice changes |
| `--enhanced-revision N`, `--enhanced-features LIST` | Enhanced Mode | On, playing that revision or that feature list; saved games keep their own |
| `--native-density` | Native pixel density | On |
| `--mod-dir PATH` | the mod (the Library) | plays the mod folder at `PATH` |
| `--base-game` | the mod (the Library) | plays 3.1c without the mod you chose |
| a language's name, as `german` | Language | that language, as 3.1c's command line names it |

Two more change what the settings show: `--touch-controls` turns the touch
controls on, and with them the Touch section, and `--user-folder PATH`
puts Your files' folder at `PATH`. `SDL_RENDER_DRIVER=software` in the
environment has the processor draw every frame, and Renderer then says
the graphics card is not in use.

## Where the settings are kept

The settings are kept in your preferences file, with the game's own
options. The installation guides say where it is
([macOS](installation/macos.md#where-it-keeps-its-files),
[Windows](installation/windows.md#where-it-keeps-its-files),
[Linux](installation/linux.md#where-it-keeps-its-files)), and
[user preferences](../src/platform/preferences/README.md) lists every key.
A setting you have never changed is not written, and follows its default.
The registries you add, and the built-in ones you turn off, are kept apart,
in `Registries.yaml` in your own Open Annihilation folder
([where it is all kept](downloads.md#where-it-is-all-kept)).
To have the processor draw for good without starting the game, for a
graphics driver that stops it, set `open-annihilation.renderer` to
`software` in that file; `hardware-2d` and `full-3d` name the
other renderers. A file that still holds `legacy-3d` reads as `full-3d`,
and the game writes `full-3d` in its place the next time it saves the file. `open-annihilation.graphics-card` takes `automatic`,
`power-saving` or `high-performance`.

`--preferences-file FILE` reads and writes the settings in `FILE` instead.
Its defaults are then the game's own behaviour on every computer, so that
a check plays alike everywhere: Escape opens the game menu and Use
modern fonts for game text are Off, the renderer starts at Software, the
language is English, the unit limit is 250 (or the mod's own default when
a mod is played), and no computer has defaults of its own.
[The settings' module](../src/ui/engine-settings/README.md) describes the
dialog and every setting for developers.
