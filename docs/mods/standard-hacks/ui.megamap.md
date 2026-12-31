# Megamap

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.megamap` |
| Games | Total Annihilation and Kingdoms |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 9 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Adds a full-screen strategic map: Tab or the mouse wheel replaces the battlefield with the whole map, drawn with its indestructible features, unit category icons and sensor rings, and the player can select units and give orders on it. It can also redraw the minimap at a finer quality. 3.1c has only the minimap. Tab opens and closes the megamap whatever the player's Mouse wheel zoom setting is. The wheel opens it only while that setting is off: with the setting on, as it is by default, the wheel zooms the battlefield instead.

![The same saved base on Dire Straits with 3.1c's own data, Tab pressed: off, the battlefield stays as it was, forest, buildings and the PAUSED picture; on, the whole map replaces it, the base drawn as small blue squares inside the commander's green radar ring and two enemy units as red squares to its east.](images/ui.megamap-off-on.png)

*Tab on a saved base with 3.1c's own data: off, the battlefield stays; on, the megamap replaces it. 3.1c's folder holds no icon set, so every unit is a square of its owner's colour.*

![Megamap open on Painted Desert, showing the whole map: blue Arm and red Core unit icons meeting on the central plateau, small dark pictures of the map's indestructible features scattered over the sand, and a faint green radar ring around the selected radar tower.](images/ui.megamap-battle.png)

*The megamap open in the middle of a battle on Painted Desert: Arm (blue) and Core (red) unit icons meeting on the central plateau, the selected radar tower's radar ring, and the map's indestructible features drawn as small pictures of themselves.*

![Close-up of the megamap: a yellow drag box around a cluster of blue Arm icons, each with a white selection frame; red Core icons below it have no frame.](images/ui.megamap-box-select.png)

*Box-selecting an army on the megamap: the drag box drawn over the Arm army's icons, each unit inside marked selected with its white frame, the Core army below left unselected.*

![Two enlarged copies of the same corner of the Fox Holes minimap side by side: on the left, crater shadows with stray reddish pixels; on the right, the same craters with clean dark shading on slightly lighter sand.](images/ui.megamap-minimap.png)

*Close-up of the minimap on Fox Holes, enlarged 3x: left, 3.1c halves the map file's minimap through its palette pair-mix table and leaves stray reddish pixels along the craters' dark edges; right, ui.megamap's enhanced minimap averages each 2x2 block in full colour before picking the nearest palette colour, so the crater shading stays clean and the sand keeps its lighter tone.*

3.1c has no megamap: in the original game the megamap comes from a mod's
patch. One saved game, made in the original game as patched by such a mod
and loaded in both games, shows the same megamap: the same terrain and
features pixel for pixel, the same fog, icons of the same shapes in the same
places, and the same sensor rings around the selected radar tower.

![One saved game on Dire Straits, megamap open in both games: the original game patched by a mod on the left and Open Annihilation on the right show the same terrain, the same grey fog outside sight, the base's icons at the top left in pure blue, the allied base at the top right in pink, the lake outpost in the middle and red radar contacts at the bottom right. Both keep the radar tower the game was saved with selected, and draw its large radar ring.](images/ui.megamap-original.png)

*The same saved game in the original game patched by a mod (left) and in Open Annihilation with the mod's `dot-colours` (right).*

![The pointer on the megamap in both games: over an enemy radar contact both show the attack cursor; over one of the player's own units both show the select cursor.](images/ui.megamap-pointer.png)

*The pointer shows the cursor for the icon or ground under it: attack over an enemy, select over the player's own unit. The attack cursor is animated, so the two captures show different frames of it.*

![Shift held after a move order and a queued attack, in both games: the move markers and the path dots from the base to them, the attack marker on the enemy, and the selected units' sensor rings.](images/ui.megamap-shift.png)

*While the order-queue modifier is held, the megamap draws the selected units' order targets and the path dots to them.*

![The base of that saved game box-selected, enlarged 3x, in both games: the same squares, circles and factory crosses with a white frame on each selected icon and the same green radar and sonar and red jammer rings.](images/ui.megamap-icons.png)

*The same box over the base in both games selects the same units and draws the same frames and rings.*

The megamap keeps the same rules whatever data the game plays. A mod with
many more unit types only lengthens the icon file's lines; units of a type no
line names take its `Unknow` icon. Without an icon set every unit is a square
of its owner's colour, and selection shows only by the rings:

![The same base box-selected under three sets of data: with 3.1c's data and with a mod that ships no icon set, every unit is a plain blue square and nothing marks the selection but the green and red rings; with a mod's icon set, each icon has its shape and a white frame.](images/ui.megamap-mods.png)

*The same box over the same base: 3.1c's data, a mod without an icon set, and a mod with one.*

![Kingdoms: the full map of Abnar's Terrace with the monarch selected and three moves queued, in both games. The original shows its coarse picture of the map; Open Annihilation shows smoother ground, the monarch's green and red range rings and the dotted path from one queued move to the next.](images/ui.megamap-kingdoms.png)

*Kingdoms: the same queued moves on the full map in Kingdoms 4.0BB (left) and in Open Annihilation with the hack on (right).*

![Kingdoms: a box drawn round five swordsmen's dots on the full map, then one round four more units with Shift held, in both games. Both games draw the same white box; back on the battlefield both groups stand in their selection rings.](images/ui.megamap-box-kingdoms.gif)

*Kingdoms: the same two boxes on the full map, the second with Shift held, in Kingdoms 4.0BB (left) and in Open Annihilation with the hack on (right), which also shows the reach of the selected units' weapons while Shift is held. The full map takes boxes with the hack off as well, as 4.0BB does.*

## Configuration example

```yaml
hacks:
  ui.megamap: true
```

```yaml
hacks:
  ui.megamap:
    enhanced-minimap: false          # keep the game's own minimap picture
    ring-minimums: [0, 0, 0, 0, 0]   # draw every sensor ring, however small
    dot-colours: [252, 249, 17, 250, 36, 218, 208, 67, 100, 210]
    under-attack-flash: true         # icons of units being hit blink
settings:
  ui.megamap.under-attack-flash: {ini: Preferences/UnderAttackFlash}
  ui.megamap.dot-colours:            # one key per colour, in order
    ini:
      - Preferences/Player1DotColors
      - Preferences/Player2DotColors
      - Preferences/Player3DotColors
      - Preferences/Player4DotColors
      - Preferences/Player5DotColors
      - Preferences/Player6DotColors
      - Preferences/Player7DotColors
      - Preferences/Player8DotColors
      - Preferences/Player9DotColors
      - Preferences/Player10DotColors
```

With that binding, a player whose settings file holds
`Player1DotColors=252` sees the first colour as palette index 252 whatever
the profile writes; a key the file leaves out keeps the profile's colour for
that entry.

## Details

#### Opening and closing

Tab opens and closes the megamap, playing the interface's open and close
sounds, whatever the Mouse wheel zoom setting is; so does any other chord
the key editor gives the toggle, a turn of the wheel among them. While a
replay plays, a chord that is also a view binding (the next or previous
player's view, every player, or the camera mode) does that view action
instead, and the megamap stays as it was. A megamap chord that is not one
of those still opens and closes it. Rolling the wheel toward the player
opens it while Mouse wheel zoom is off; rolling it away over the open
megamap closes it, with the setting on or off, and zooms the battlefield
in at the pointer: the map point under the
pointer on the megamap stays under it on the battlefield, unless the view's
limits at the map's edges hold the view back, as they hold any jump. Off
the map's picture the view stays where it was.

Where the game has the team menu on the bottom bar (`Options Menu`,
`Allies`: in a multiplayer game, or under
[teams.alliance-menu-all-game-types](teams.alliance-menu-all-game-types.md)),
opening the megamap shows that menu and closing it takes the menu away, unless
the player closed it first. The megamap goes on taking its clicks beside the
menu. Opening it from the in-game menu shows no team menu.

#### With Mouse wheel zoom on

The settings' Mouse wheel zoom (Controls, on by default) zooms the
battlefield with the wheel, out to the whole map with Maximum zoom out at
Whole map. While it is on, the wheel on the battlefield zooms and opens no
megamap, and the minimap keeps the game's own picture. Tab, and any other
chord the player gives the toggle, still opens and closes the megamap, and
Megamap jump still answers on it. A turn of the wheel given to the toggle
toggles the megamap and does not zoom. Over the open megamap the
setting makes no difference: rolling the wheel away closes it and zooms in
at the pointer, and rolling it toward the player does nothing, so the
battlefield hidden under the megamap keeps its zoom. Turning the setting on
or off during a match leaves an open megamap open, and swaps the minimap
between the game's own picture and the enhanced one.

#### What it shows

The megamap fills the battlefield's rectangle with the whole map, scaled to
fit with its proportions kept and dark grey bars on the long sides. Each
pixel of the picture takes the mean colour of the map pixels it covers, then
the colour that looks nearest among those the map's tiles use (the least
distance in the OKLab colour space) or, with `dither`, a checkerboard of the
two nearest. With `dither-diffusion`, whatever `dither` says, the difference
between the colour wanted and the colour drawn is passed on to the pixels
beside and below, so that a stretch of ground keeps its mean colour even
where no single colour of the map is near it. The picture is shaded by what the viewer has mapped and sees,
as the minimap is.

![Mounds of Mars after a press of Tab, three times: Total Annihilation 3.1c pauses and stays on the battlefield, brown rusty ground; the megamap without dither-diffusion paints the same ground a purplish pink; with dither-diffusion it is the brown of the battlefield.](images/ui.megamap-dither-diffusion.png)

*Mounds of Mars after Tab. 3.1c has no megamap: Tab pauses it with its menu open, and its battlefield shows the ground's true colour. No single colour of the map's tiles is near the ground's mean, so the plain picture turns pink; `dither-diffusion` spreads the error and keeps the brown.*

The picture is made as the match starts, so that the megamap shows at
once when it first opens. A window resized since makes it again the next
time the megamap opens.

With `feature-blobs`, the map's indestructible features that cannot be
reclaimed, such as rocks, vents and metal patches made of features, are
drawn on the picture as the map placed them. Each is the first frame of its
standing picture, shrunk in full colour to the map's scale and at least 2
pixels across; each of its pixels is mixed with the terrain under it in
proportion to how much of it is opaque, then given the nearest palette
colour. It stands on its
footprint's centre, raised by half the ground's height. A feature without a
picture, such as a 3DO one, takes a mark 3 pixels square: one colour for
features worth metal, a second for a feature described as a spire and a
third for the rest. Features that can be reclaimed or destroyed, such as
trees and wrecks, are not drawn.

Over the picture it draws, in this order:

- with `shots`, the shots in flight: those of the viewer and allies
  anywhere, others where the picture is in full colour (mapped and in
  sight), each a 2 by 2 dot in the minimap's marks colour, or for a cruise
  missile that can be shot down and an interceptor's missile, the icon
  file's `NukeIcon` in its owner's colour (the minimap's missile picture
  without an icon set); an ownerless shot that does no damage, of a weapon
  that raises no alert on the map (the `weapons.no-map-alert` data key), is
  left out;
- an icon for each unit the minimap shows, by category. With
  `under-attack-flash`, a unit hit lately blinks: its icon is drawn on
  every other phase of the radar's blink, the phase a dotted ring's first
  chord shows on;
- the sensor and anti-nuke rings of the selected units;
- while the order-queue modifier is held (Shift by default), the weapon
  ranges of the player's or an ally's unit under the pointer or shown in the
  order panel, and the orders (below);
- with a building armed and the pointer on the map's picture, the
  building's footprint where a press would place it, turned as it would
  stand, in the radar's colour 10 where it may be built there and colour 4
  where it may not; while the line or ring tool of
  [ui.build-tools](ui.build-tools.md) lays buildings, each of them so;
- a drag box while one is being drawn, in the radar's colour 15.

Icons, shots, orders and the point a click stands for are lifted by half
their height, as the battlefield draws them, so a unit on a hill shows on
the hill; an icon stands on its footprint's centre. Every ring, icon and
mark is cut to the map's picture: nothing is drawn over the bars. It draws
no rectangle for the main view; the minimap shows where the view is.

Over the megamap the pointer shows the cursor of the icon or ground under
it, the one a click there acts by (Attack over an enemy, Select over the
player's own unit, Move on open ground), and the arrow on the bars beside
the picture. With a building armed it keeps the cursor it brought, as over
the battlefield, and the footprint shows the site.

The unit panel on the bottom bar names the unit whose icon is under the
pointer and what it is doing (`Skeeter`, `Moving`), as it names the unit
under the pointer on the battlefield; on open ground and on the bars it
names none, and no feature is under the pointer on the megamap. While the
team menu is on the bottom bar, the menu shows there in place of the
panel's lines.

#### Orders while the order-queue modifier is held

While the order-queue modifier is held, whichever key the key editor gives
it, the megamap shows the local player's orders as the battlefield does:

- each selected unit's queued buildings, as their footprints with the
  building's turn, in the radar's colour 10, and its order targets as the
  order's own animated cursor, each target once;
- for the unit under the pointer, the unit the camera follows and the one
  shown in the order panel, the path from the unit through its orders as
  the moving path dots, about 28 pixels apart along the line, and while
  such a unit is cloaked, its decloak distance as a ring in colour 15;
- with a builder of the player's or an ally's under the pointer, followed or
  shown, the queued buildings of the player's other units too (in colour 1)
  and those of allies, each site once.

A target out of sight keeps the place it was last seen.

#### Icons

The icons come from the game folder's `Icon/iconcfg.ini`:

- `[Option]` holds `FillColor` (replaced by the owner's colour),
  `TransparentColor` (not drawn), `SelectedColor` (drawn only while the
  unit is selected), `HoverColor` (the selected colour's stand-in under the
  pointer), `UseCircleHover` (a ring marks the hovered unit instead) and
  `UseDefaultIcon` (use the built-in icon set rather than the file's lines).
- `[Icon]` holds one line per unit category word and its picture file,
  plus `Unknow`, `Nothing` and `NukeIcon`. Only the first `icon-categories`
  category lines are kept.

A unit out of the viewer's sight takes the `Nothing` icon. A seen unit takes
the first category line whose category holds its type, or the `Unknow` icon
when none does. Each side's commanders come before every line, under the
picture named after the side (`ARM.PCX`, `CORE.PCX`). An icon is at most 22
by 22 pixels; a missing picture draws a 5-pixel square of the owner's colour,
which shows no selection or hover. The pointer is on an icon within a pixel
of its drawn pixels; where icons overlap, the pointer takes the unit
listed first there, whose icon the later ones cover, and a click acts on
it, the weapon reach shows its weapons and the unit panel names it. Without
the file, the built-in set is
used: pictures of fixed names (`COMMANDER.PCX`, `AIRCRAFTCOMBAT.PCX`,
`AIRCONS.PCX`, `CONS.PCX`, `MOBILECOMBAT.PCX`, `FACTORY.PCX`,
`BUILDING.PCX`, `NONE.PCX`, `UNKNOWN.PCX`, `NUKEICON.PCX`) read from the same
folder. File names are matched without case. 3.1c's
own folder holds neither, so with its data every unit is a square.

The owner's colour is the entry of `dot-colours` for the colour the player
chose, 3.1c's own minimap table unless the profile gives its own, and the
player's own settings for each entry the profile binds to them. The same
colours draw the players on the minimap, the far view, camera rectangles and
whiteboard marks while the hack is on; a recording and what is sent to other
machines keep 3.1c's table. A colour vision mode keeps its own colours.

#### Rings

For each selected unit of the viewer's or an ally's the megamap draws, in
this order: its radar, sonar, radar jammer and sonar jammer rings, each when
its range is above 0 and reaches its minimum in `ring-minimums` (map pixels,
in the same order); then, for a type with anti-weapons, one ring for each
weapon that intercepts shots, at the weapon's coverage, or 512 map pixels
inside it for a weapon that stockpiles its missiles, when that is above the
fifth minimum. An interceptor's ring is dotted, its
chords moving with the radar's blink, while the weapon holds a stockpiled
missile, and solid while it holds none. Rings are drawn as the minimap draws
them, 32 chords round.

While the order-queue modifier is held, the unit under the pointer or shown
in the order panel, if it is the viewer's or an ally's, also shows its
weapons' reach: the third, second and first weapon, the first in the radar's
colour 6 and the others in palette colour 1, each its range, or for a
ballistic weapon the shorter of its range and the farthest its shell flies
on flat ground under the map's gravity.

#### Clicks

Clicks on the megamap act as clicks on the battlefield do in the player's
interface type (the Interface option: left-click or right-click), at the
map point they stand for and on the unit whose icon is under the pointer.
The orders they give are ordinary orders, queued while Shift is held:

- left-click interface: a left click gives the selection the order the
  battlefield's cursor would there, the armed command or the default order
  (a move on open ground, an attack on an enemy); one on a unit of the
  viewer's otherwise selects it in place of the selection, or with Shift
  flips it in or out of it. A right press drops the selection, with Ctrl
  held too, since the megamap has no view to look round, or the armed
  command;
- right-click interface: a left click on a unit of the viewer's selects
  it, or with Shift flips it, and elsewhere drops the selection, but gives
  an armed command. A right press gives the default order there (a move on
  open ground, an attack on an enemy, a guard on a unit of the viewer's),
  or drops the armed command.

In both interface types:

- with a command armed and units selected, the left press gives it, and a
  building armed is placed by the press; the release gives nothing more and
  no box is drawn. The second press of a double-click gives it again, but
  not with Shift held, where it would take back the order the first queued.
  With the line tool's key of [ui.build-tools](ui.build-tools.md) held, the
  press starts the tool's line or gives the buildings laid, as a click on
  the battlefield does; the line follows the pointer over the megamap, and
  with the key held over a unit's icon the tool lays its ring round that
  unit;
- left drag (more than 3 pixels) with no command armed: box-select the
  viewer's selectable units, added to the selection while Shift is held. The
  box is held within the map's picture, one a pixel thin is widened by a
  pixel, and it takes the units whose lifted points it holds. The W, B and Y
  filters of [ui.selection-shortcuts](ui.selection-shortcuts.md), held as
  the box is let go, keep only weapon units, builders or factories, as on
  the battlefield; a filter key let go at the same moment as the button
  still counts;
- left double-click on a unit of the viewer's: select every unit of its type.

A click that drops the selection closes the unit info panel too, as on the
battlefield, and so does a box that takes in none of the viewer's units.

With the touch controls, a finger on the megamap acts as the mouse there,
on the icon under the finger and at the map point under it, never on the
battlefield hidden under the megamap. A tap is a left click; in the
right-click interface it is the right press an order needs, except on a
unit of the viewer's or with a command armed. A double tap on a unit of the
viewer's selects every unit of its type. A drag draws a box. A hold opens
the order wheel for the icon and the ground under the finger, and the order
picked is given there. A tap or a hold with a building armed places it
where the finger is, and a double tap places it once.

A panel or dialog over the megamap takes its own clicks and taps, as it does
over the battlefield, among them the exit menu and its questions, the unit
info panel and the save page. While the in-game menu or another panel holds
the match, a left click on the megamap does nothing and a right press beside
the menu acts as on the battlefield; in the left-click interface it drops the
selection and closes the menu, which lets the match run again. A tap acts as
the click or right press it stands for, and a hold opens no order wheel.

#### Enhanced minimap

With `enhanced-minimap`, the minimap's picture is redrawn at the minimap's
own size, from the map file's minimap where it has one, else from the map's
terrain: each pixel the mean colour of the pixels it covers, then the
nearest colour of the whole palette by red, green and blue; `dither`
applies to it too. With `dither-diffusion` it is drawn as the megamap is,
from the colours the map file's minimap uses.

3.1c has no megamap and draws the minimap from the map file's picture as it
is. Turning the hack on with every parameter at its baseline gives a
megamap without icons, features or the redrawn minimap, and only
interceptor rings above 512 map pixels.

### In a network game

This is a view rule: it changes only what this machine shows and how its own input works, never what another machine is told. It is not part of the match hash, so players in one game may have it on, off or set differently without breaking the game.

Orders given on the megamap travel as any other order does. Each player's
own Mouse wheel zoom setting decides what their wheel does on the
battlefield and which minimap picture they see; the match hash and every
machine's simulation stay as they are.

### Related hacks

- [ui.camera-sharing](ui.camera-sharing.md) and
  [ui.allied-unit-display](ui.allied-unit-display.md) change what the
  minimap shows, and so which units the megamap draws.
- [ui.options-dialog](ui.options-dialog.md) keeps the megamap key with the
  player's settings; [console.key-remaps](console.key-remaps.md) moves keys
  that would clash with it.
- [ui.map-features-ignore-los](ui.map-features-ignore-los.md) decides
  whether map features are drawn out of sight on the battlefield.

### Kingdoms behaviour

Kingdoms has a full map of its own: Tab spreads the small map over the
battlefield, with a dot for each unit. With this hack on, that map is
drawn from the map's own ground, at the size it is shown, with the pictures
of the features that nothing can destroy. Over the units it shows

- the radar ring of each selected unit;
- with Shift held, the reach of each selected unit's weapons, its orders as
  moving dashed lines, and the footprint of each building it is to raise;
- each shot you may see, as a dot of two pixels (`shots`).

Selecting and giving orders work there as they do on Kingdoms' own full map,
with the hack on or off: a box selects your units in it, and with Shift held
adds them to the selection. With the right-click interface the left button
moves the view there instead, as in 4.0BB.
While Mouse wheel zoom is off, a turn of the wheel toward you opens the full
map and a turn away closes it, keeping the map point under the pointer in its
place; the small map then shows the same picture (`enhanced-minimap`). With
Mouse wheel zoom on, the wheel zooms the battlefield as before and the small
map keeps the game's own picture.

Units stay dots of their owner's colour: Kingdoms has no icon file.

### Implementation notes

- The engine reads `UiRules::megamap` (fields `enabled`,
  `enhanced_minimap`, `dither`, `dither_diffusion`, `feature_blobs`, `ring_minimums`,
  `icon_categories`, `dot_colours`, `under_attack_flash`, `shots`).
- `src/totala/app/runtime_megamap.cpp` opens, draws and clicks the megamap and
  redraws the enhanced minimap (`enhance_radar_picture`); its clicks go
  through the battlefield's cursor and order resolution
  (`megamap_click`, `megamap_right_press`, `pick_map_cursor`), and
  `Runtime::shown_match_cursor` (`src/totala/app/runtime_gaf.cpp`) takes the
  pointer's cursor from them while it is open; `draw_megamap_orders` draws
  the orders while the order-queue modifier is held;
  `draw_megamap_build_site` draws an armed building's footprint;
  `Runtime::pick_cursor_unit` (`src/totala/app/runtime_pointer.cpp`) takes the
  unit panel's unit from the icon under the pointer, and
  `Runtime::build_cursor_point` (`src/totala/app/runtime_world_draw.cpp`) the
  build tools' ground from the megamap, while it is open;
  `apply_megamap_dot_colors` hands `dot-colours` to
  `oa::ui::hud::set_player_dot_colors` (`shared_views.hpp`);
  `src/totala/app/include/oa/app/megamap_state.hpp` holds what a match keeps for it.
- `src/ui/megamap` (`oa/ui/megamap.hpp`), which both games use, and
  `src/totala/ui/hud/include/oa/ui/hud/megamap.hpp` with
  `src/totala/ui/hud/src/megamap.cpp` for what reads Total Annihilation's
  records, hold the layout and its two-way mapping, the terrain downscale and its
  choice of colours by how they look, the features drawn, their pictures
  shrunk, placed and laid over the terrain, the marks of those without a
  picture, the icon file reader, the icon choice and recolouring, the
  lifted points and the ground point under a pixel, the rings and their
  drawing, the weapon reach, the blink, the shots' marks, the path dots and
  the queued buildings' footprints.
- `Runtime::megamap_on` is the hack acting in a match, whatever the Mouse
  wheel zoom setting; `megamap_takes_wheel` gives the battlefield's wheel
  to the megamap and the minimap the enhanced picture only while the
  setting is off; `megamap_wheel_zoom_changed` swaps the minimap's picture
  when the setting changes in a match and leaves an open megamap open.
- Kingdoms: `src/kingdoms/app/src/runtime_megamap.cpp` draws the ground, lays
  the marks over the units and takes the wheel;
  `src/kingdoms/ui/hud/src/megamap.cpp` draws the rings, the lines and the
  footprints. Test `kingdoms-ui-hud-megamap` covers those, and
  `native-kingdoms-view-hacks-megamap` opens the full map by Tab and by the
  wheel, off and on, with the same battle played. `kingdoms-ui-hud-desktop`
  covers the press that starts a box on the full map and the one that acts at
  once on the small radar, and `native-kingdoms-full-map-box` boxes units on
  the full map, adds more with Shift and orders them, off and on.
- Tests: `ui-megamap` (`src/ui/megamap/tests/megamap_test.cpp`) and
  `ui-hud-megamap` (`src/totala/ui/hud/tests/megamap_test.cpp`) cover the
  layout, the terrain downscale by red, green and blue and among the map's
  own colours as they look, each pixel as the plain search of the colours
  finds it, on the drawing threads or not and read by rows or by pixels,
  the features drawn and the marks' colours, a
  picture shrunk, placed and laid over the terrain, the icon file, the
  icon choice, the ring minimums and the interceptor rings (one a weapon,
  512 inside the coverage for one that stockpiles, dotted while holding a
  missile), the lifted points
  and the ground point a pixel shows on a plateau, the weapon rings and the
  ballistic reach, rings cut to the picture and dotted with the blink, the
  blink of a unit hit lately, the box round an icon's drawn pixels, the
  shots' marks, the path dots' places and frames, and the footprints. Test
  `ui-hud-shared-views` covers `dot-colours` drawn while the recording's
  stock colour stays 3.1c's. Tests `data-mod-profile` and
  `app-mod-profile` cover `dot-colours` bound one key per entry: every key
  set, some missing, a value that is not a number, one past the bounds, and
  a binding naming the wrong number of keys.
- Test: `native-megamap-clicks` (`src/totala/app/runtime_megamap_check.cpp`)
  first checks what the open megamap draws on the 3.1c skirmish's map: the
  terrain keeps to the colours of the map's tiles; only the indestructible
  features that cannot be reclaimed change the picture, each by its picture
  rather than a flat mark, while the reclaimable and destructible ones leave
  it as it is; moving the main view leaves the megamap as it was, with no
  rectangle for the view; and the bars beside the map are the dark grey.
  It plays the megamap with Mouse wheel zoom on, as it is by default, under
  a mod folder whose profile binds `dot-colours` to the ten keys of its
  settings file, which hold colours other than 3.1c's, sets
  `under-attack-flash` and turns on ui.selection-shortcuts and
  ui.build-tools. It
  rolls the wheel away over a point of the megamap and checks that the
  battlefield then shows that map point under the pointer.
  Then it makes the same clicks on the battlefield and on the megamap in both
  interface types and checks that each leaves the same selection, armed
  command and orders: moves, an attack, a guard, selecting, deselecting,
  and an armed command given and dropped. With the game paused, it checks
  that a radar tower selected by a click on the battlefield and by a box on
  the megamap draws its ring on the minimap at once, and that a cleared
  selection takes it away, with no tick run. It checks the cursor over an
  enemy's icon, the player's unit and open ground, and on the bars; the
  colour from the settings file on the mover's square; the square blinking with the
  radar's phase while the mover was hit lately; a shot drawn as a dot of the
  marks colour; a box in colour 15, and with B held keeping only the
  builder, also when B's release is queued behind the button's in the same
  batch of events; the unit panel's unit, the friend over its icon and none
  on open ground; where a Peewee's and a Rocko's icons overlap, the pointer
  taking the unit listed first and Shift showing that unit's weapon reach,
  not the other's; an armed solar collector's footprint in colour 10 on
  open ground and colour 4 over the solar collector, with the cursor the
  pointer brought, and with the line tool's key held a press and a move
  laying a row of footprints and giving no order yet (under
  ui.build-tools, which the profile turns on too); MOVE given on the press
  and nothing more on the release; the
  ground under a lifted icon; the orders shown only while Shift is held; an
  anti-nuke's ring at its coverage (512 inside it, as it stockpiles), dotted
  while it holds a missile,
  with the bars left unpainted; and in a multiplayer game the team menu
  shown while the megamap is open and the megamap's clicks beside it. With
  `--snapshot` it writes each
  surface's frame just before and just after each of those clicks beside the
  snapshot. Over the open megamap it then presses the exit menu's CANCEL,
  EXITGAME and MAINMENU and their questions' CHOICE2, by mouse and by the
  touch controls' taps in both interface types, and checks that each acts;
  that the save page and the unit info panel take their own presses; that a
  left click beside the in-game menu does nothing; and that a right press
  beside it leaves what the battlefield's does. It checks that a right press
  and a left click on open ground that drop the selection, and an empty box,
  close the unit info panel. Last it turns the touch controls on and, with
  fingers through their dispatcher, checks taps on open ground, an enemy and
  an own unit in both interface types, a double tap, MOVE from the order
  wheel, a box, a building placed by a tap and by a double tap, a tap and a
  hold beside the in-game menu, and an empty box closing the unit info
  panel, each acting on the megamap as the mouse does there.
- Test: `native-render-tiers-visual-rules`
  (`src/totala/app/runtime_visual_rules_check.cpp`) checks that with Mouse wheel
  zoom on, the wheel opens no megamap and Tab opens and closes it; that
  with it off, Tab opens it; and that turning the setting on leaves it
  open; then that the open megamap is presented as the processor composes
  it.
- Test: `native-key-table-hacks` and `native-key-table-new-actions`
  (`src/totala/app/key-table`) play the keys through the bindings with Mouse wheel
  zoom on and off: Tab opens and closes the megamap with either; the wheel
  down on the battlefield zooms out with the setting on and opens the
  megamap with it off; over the open megamap the wheel up closes it and the
  wheel down does nothing; Megamap jump on a double-click; and the toggle
  on Ctrl and the wheel up, which opens and closes it with the setting on.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.megamap`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.megamap: true` | On, every parameter at its default. |
| `ui.megamap: {enhanced-minimap: true}` | On, the parameters named set and the rest at their defaults. |
| `ui.megamap: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `enhanced-minimap` | `bool` | - | `true`, `false` | - | `false` | `true` | `fixed` | `view` | - |
| `dither` | `bool` | - | `true`, `false` | - | `false` | `false` | `fixed` | `view` | - |
| `dither-diffusion` | `bool` | - | `true`, `false` | - | `false` | `false` | `fixed` | `view` | - |
| `feature-blobs` | `bool` | - | `true`, `false` | - | `false` | `true` | `fixed` | `view` | - |
| `ring-minimums` | `list<int>` | pixels | `0` to `65535` | 5 | `[0, 0, 0, 0, 512]` | `[128, 128, 64, 64, 512]` | `fixed` | `view` | - |
| `icon-categories` | `int` | categories | `0` to `128` | - | `0` | `9` | `fixed` | `view` | - |
| `dot-colours` | `list<int>` | palette index | `0` to `255` | 10 | `[227, 212, 80, 235, 108, 219, 208, 93, 130, 67]` | `[227, 212, 80, 235, 108, 219, 208, 93, 130, 67]` | `install` | `view` | - |
| `under-attack-flash` | `bool` | - | `true`, `false` | - | `false` | `false` | `install` | `view` | - |
| `shots` | `bool` | - | `true`, `false` | - | `false` | `true` | `fixed` | `view` | - |

Adjustable: `fixed`: only the profile sets it; `install`: the player's settings may set it when the profile binds it under `settings`.

- `dither-diffusion` was added after the entry was released. A profile that leaves it at `false` keeps the hashes it had.
- `dot-colours` reads one settings-file value per item, in order, when the profile binds it under `settings`: `Preferences/Player1DotColors`, `Preferences/Player2DotColors`, `Preferences/Player3DotColors`, `Preferences/Player4DotColors`, `Preferences/Player5DotColors`, `Preferences/Player6DotColors`, `Preferences/Player7DotColors`, `Preferences/Player8DotColors`, `Preferences/Player9DotColors`, `Preferences/Player10DotColors`.
- `under-attack-flash` reads the settings-file value `Preferences/UnderAttackFlash` when the profile binds it under `settings`.

### Presets

This hack has no presets.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### In Kingdoms

A profile whose base is `tak-30bb` has these parameters instead:

| Parameter | Type | Unit | Allowed | Length | Baseline (4.0BB) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `enhanced-minimap` | `bool` | - | `true`, `false` | - | `false` | `true` | `fixed` | `view` | - |
| `dither` | `bool` | - | `true`, `false` | - | `false` | `false` | `fixed` | `view` | - |
| `dither-diffusion` | `bool` | - | `true`, `false` | - | `false` | `false` | `fixed` | `view` | - |
| `feature-blobs` | `bool` | - | `true`, `false` | - | `false` | `true` | `fixed` | `view` | - |
| `shots` | `bool` | - | `true`, `false` | - | `false` | `true` | `fixed` | `view` | - |

### Every parameter at its default

```yaml
hacks:
  ui.megamap:
    enhanced-minimap: true
    dither: false
    dither-diffusion: false
    feature-blobs: true
    ring-minimums: [128, 128, 64, 64, 512]
    icon-categories: 9
    dot-colours: [227, 212, 80, 235, 108, 219, 208, 93, 130, 67]
    under-attack-flash: false
    shots: true
```
<!-- END GENERATED: schema -->

## Keys

<!-- BEGIN GENERATED: keys -->
| Action | Default chords | What it does |
| --- | --- | --- |
| `megamap.toggle` | `Tab` | The megamap on or off |
| `megamap.open-wheel` | `WheelDown` | Opens the megamap |
| `megamap.close-wheel` | `WheelUp` | Closes the megamap and zooms in at the pointer |
| `megamap.jump` | `—` | Jumps the view to a point of the megamap |
<!-- END GENERATED: keys -->

These keys move in the [key editor](../../keys.md#the-key-editor), in **Megamap**, while this hack is on.
