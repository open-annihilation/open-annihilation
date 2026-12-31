# Resource Panel

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.resource-panel` |
| Games | Total Annihilation |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 3 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Adds a floating panel that lists allied players' stored resources, storage bars and incomes (every player's, for a watcher), and the wind, the tidal strength and the game time in the top bar, or on a window 1024 pixels wide or narrower at the battlefield's top left. A watcher can also switch to a player's view from the panel and follow that player's camera. 3.1c shows only the player's own resources.

![Top of the battlefield: a panel with two allies, each with a colour square, stored metal and energy, storage bars and income figures.](images/ui.resource-panel-allies.png)

*The floating resource panel lists each ally's stored metal and energy, storage bars and incomes.*

![The same saved game in both games: Total Annihilation 3.1c on the left shows only the top bar with the player's own metal and energy; Open Annihilation on the right also shows the enhanced panel over the battlefield, with the allied computer's name, stored metal and energy, bars and incomes.](images/ui.resource-panel-enhanced.png)

*One saved game with an allied computer player: 3.1c shows the player's own stores alone; the panel, here with `style: enhanced` and `allied-computers: true`, lists the ally's too.*

## Configuration example

```yaml
hacks:
  ui.resource-panel: true
```

## Details

#### The panel

The panel floats over the battlefield, first placed against the right edge
below the top panel; dragging it moves it. It lists player slots 1 to 9, in
slot order:

- a watcher sees every slot in use that has a name, their own included;
- anyone else sees the players whose machines report sharing their map
  position with this machine.

A replay shows the panel whether this hack is on or not, at the
battlefield's top right, where it stays, over ground darkened as under
the kills board so that it reads on any map, and lists the recording's playing
players instead, every one, as the playback bar's **View** control lists
them and in its order: the first slot included, and the seat the replay is
watched from left out ([replays](../../replays.md#playing-one)). F4 there
hides or shows it.

Each row shows the player's colour square, in the colour the minimap and
the replay's **View** control draw that player in, the name, stored metal
and energy, a storage bar for each and both incomes:

- a stored amount is whole below 10000, thousands to one decimal with a K
  below 100000, and whole thousands with a K from there;
- a bar fills its share of 100 pixels, truncated, and shows at most 99;
- metal income has one decimal and energy income is whole, both with a
  plus sign.

In a replay the incomes are worked out from the recording's economy
records. A replay shows no top bar under every player or the whole map,
and the clock line in the top bar goes with it; a window 1024 pixels wide
or narrower keeps its lines on the battlefield. A player whose economy the recording has not given, as a
computer's often is not, and a player who has left, show their name and
square alone.

The panel's background is the player's choice, set in the
[options dialog](ui.options-dialog.md) as Resource bar background: None
draws no background and gives the bars black edges, Text (the default)
draws no background and no edges, and Solid draws a black panel.

F4 shares the key with the game's statistics board: with the panel out and
the board away, F4 puts the panel away; with the panel away and the board
out, F4 brings the panel back; otherwise the key goes to the board.

#### More on each row

With `style: enhanced` each row also shows the storage behind each stored
amount, as `250/1000`, and beside the income, in green, what the player
asked for, in red. The name is white with a line in the player's colour
under it. A request can be larger than what is spent while a player is
short. `classic` is the panel described above.

With `allied-computers`, computer players in a mutual alliance with the
player are listed too, whichever machine runs them. An enemy never is.

#### Totals in a replay

With `replay-totals` a replay shows three rankings beside the panel: the
metal and the energy each player has produced since the start, and the
units each has now. Every recorded player is ranked, those who have left
included, each with a bar as long as its share of the largest. F4 then goes
round the panel and the rankings, the panel alone, the rankings alone, and
neither. A game being played never shows them. Where the window has no room
for them beside the panel and above the playback bar they stay away.

```yaml
hacks:
  ui.resource-panel:
    style: enhanced
    allied-computers: true
    replay-totals: true
```

![A replay of a four-player game at the same moment: on the left, Open Annihilation with the hack off, which plays 3.1c's rule, the panel alone with each player's stores; on the right the three rankings, total metal produced, total energy produced and total current units, stand beside the panel.](images/ui.resource-panel-replay-totals.png)

*The same recording with `replay-totals` off, as 3.1c's rule has it, and on. 3.1c itself plays no recordings.*

#### The clock line

Three readings show:

- `Wind : +<now> (<least>-<most>)`, the energy a wind generator makes at
  the current strength and at the map's least and most, each rounded to
  nearest and at most the generator's output; a watcher sees only the
  range. The output is the base game's wind generator's, or 30 when the
  unit types name none;
- `Tidal : +<strength>`, truncated;
- `Game Time : hh:mm:ss`, at 30 ticks a second.

On a window wider than 1024 pixels the readings go in the top bar, in the
bar's font. There the bar runs on past its metal and energy readouts, its
art repeating in bevelled sections. Where it reaches far enough for two
sections, as at 1920x1080, the first holds the wind over the tidal
strength, their labels ending together, and the second holds the game
time. Labels, the wind's range and the time are light grey, and the signed
amounts the green of the produced rates, each sign against its figures.

![The top bar's right end: the energy readouts, then a section with "Wind : +23 (6-30)" over "Tidal : +25", then a section with "Game Time : 00:00:10".](images/ui.resource-panel-clock.png)

Where the bar reaches far enough for one section, as at 1280x720 and
1366x768, the wind and the tidal strength keep their place and "Game Time"
goes over the time beside them.

On a window wider than 1024 pixels whose bar ends short of the two
sections, the side column, the minimap and both bars are drawn smaller,
just enough for the bar to reach 16 columns past the game time in the
second section, while that keeps them at least one and a half times the
size of the original 640x480 interface, as on a 1280x720 window. Where it
would not, they keep their size if the bar holds the game time beside the
wind and the tidal strength, and are otherwise drawn just small enough for
the bar to reach 16 columns past it. With the original game's fonts, a
window about 1450 pixels wide or wider gets the two sections, as 1600x900
and 1600x1200 do, and a narrower one the single section, as 4:3 and 5:4
windows from 1152x864 to 1400x1050 and 16:10 windows at 1280x800 and
1440x900 do. Clicks, the build menu and the minimap follow the smaller
interface, as on a smaller window. Without the hack, the interface keeps
its size. With HUD scaling Off in the settings the interface keeps the
original game's size, and its bar holds the two sections on every window
wider than 1024 pixels.

While the console's clock (`+clock`) shows the game time, the readings
leave it out: the top bar's first section holds the wind over the tidal
strength, and the interface is drawn smaller only as far as they need.
On a window 1024 pixels wide or narrower they go there too wherever the
bar already reaches past them, as at 1024x600, and at 800x600 and
1024x768 with HUD scaling Off; the interface keeps its size. Turned off
again, the game time comes back.

On a window 1024 pixels wide or narrower, and with the touch controls, the
readings are three plain lines under the top panel at the battlefield's
top left, the game time first. With the console's clock on, the wind and
the tidal strength take the first two where the top bar has no room for
them, as at 640x480 and on 4:3 windows with HUD scaling On.

#### Watcher view switching

In a game being watched or replayed, the watcher's double-click on the
panel switches views:

- on a row: the first double-click shows that player's view; a second one
  on the same row also locks the watcher's camera to that player's camera;
  a third one releases the camera;
- on the last row: back to the watcher's own view, which shows the whole
  map.

A row's number from 1 stands for the player slot of the same number,
whatever player the row shows. A slot that is not playing leaves the view
as it was but shows the whole map. Switching drops the selection and
redraws the panels and the sight. For a player, double-clicks on the panel
do nothing; view switching is for watchers and replays only. In a replay a
double-click on a row shows the view of the player the row lists, as the
**View** control does, and the panel has no row of the watcher's own: the
control's **All players** returns to it.

3.1c shows only the player's own resources and has no clock line or view
switching.

### In Kingdoms

Kingdoms does not offer this hack yet. The rest of this part describes the unfinished work.

The panel stands at the battlefield's top right, below the clock and the
leader board, and has no key: it is there while there is somebody to list.
Each player has one resource there, mana. A row shows the player's colour and
name over their stored mana, its bar and what they make a second, written as
above. A player sees everybody who has allied with them, computer players
included; someone who watches sees every player. The game tells other
machines nothing of a player's mana, so each machine with the hack on tells
it once a second to the allies of its players and to those who watch, and a
player whose machine has the hack off is not listed. A recording shows no
panel, and there is no clock line and no view switching.

### In a network game

This is a view rule: it changes only what this machine shows and how its own input works, never what another machine is told. It is not part of the match hash, so players in one game may have it on, off or set differently without breaking the game.

What the panel shows of other machines' players and cameras comes from what
those machines report; a game played alone reports nothing.

### Related hacks

- [ui.camera-sharing](ui.camera-sharing.md) carries the cameras the watcher's
  camera lock follows.
- [ui.allied-unit-display](ui.allied-unit-display.md) shows allied units on
  the minimap.
- [economy.deterministic-wind](economy.deterministic-wind.md) decides the
  wind the clock line reports.

### Implementation notes

- The engine reads `UiRules::resource_panel` (field `enabled`).
- `src/totala/ui/hud/include/oa/ui/hud/resource_panel.hpp` and
  `src/totala/ui/hud/src/resource_panel.cpp` hold the rows, number formats, bars,
  drawing, hits, F4 cycle, view switch decision and clock line formats.
- `src/totala/app/runtime_view_panels.cpp` draws the panel and the clock line,
  takes the pointer and F4, follows a locked camera and switches the
  watcher's view.
- `src/ui/resource-figures` writes the amounts and incomes and measures the bars
  for both games. In Kingdoms `mana_rows` in
  `src/kingdoms/app/src/runtime_shared_views.cpp` lists the players and
  `draw_mana_panel` in `src/kingdoms/app/src/runtime_hud.cpp` draws them.
- Tests: `ui-resource-figures`, the `resources` scene of
  `src/kingdoms/app/tests/check_native_view_hacks.py`, and `ui-hud-resource-panel` (`src/totala/ui/hud/tests/resource_panel_test.cpp`:
  rows, formats, drawing, hits and switches, the F4 cycle, the clock line).
  `native-match-bars-resource-panel` starts the game and checks the clock
  line's place and the three backgrounds.
- A seated player's panel lists the players sharing their map position
  with this machine (`SharedPlayerViews::shares_position`, read by
  `resource_panel_rows`): the allies whose machines send their camera, as
  [ui.camera-sharing](ui.camera-sharing.md) describes. A watcher's panel
  lists every player in use.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.resource-panel`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.resource-panel: true` | On, every parameter at its default. |
| `ui.resource-panel: {style: classic}` | On, the parameters named set and the rest at their defaults. |
| `ui.resource-panel: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `ui.resource-panel: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `style` | `enum` | - | `classic`, `enhanced` | - | `classic` | `classic` | `install` | `view` | - |
| `allied-computers` | `bool` | - | `true`, `false` | - | `false` | `false` | `fixed` | `view` | - |
| `replay-totals` | `bool` | - | `true`, `false` | - | `false` | `false` | `install` | `view` | - |

Adjustable: `fixed`: only the profile sets it; `install`: the player's settings may set it when the profile binds it under `settings`.

- `style` was added after the entry was released. A profile that leaves it at `classic` keeps the hashes it had.
- `allied-computers` was added after the entry was released. A profile that leaves it at `false` keeps the hashes it had.
- `replay-totals` was added after the entry was released. A profile that leaves it at `false` keeps the hashes it had.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{style: classic, allied-computers: false, replay-totals: false}` |

`baseline` sets every parameter to its 3.1c value: the hack is on and plays as 3.1c.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### Every parameter at its default

```yaml
hacks:
  ui.resource-panel:
    style: classic
    allied-computers: false
    replay-totals: false
```
<!-- END GENERATED: schema -->

## Keys

<!-- BEGIN GENERATED: keys -->
| Action | Default chords | What it does |
| --- | --- | --- |
| `game.resource-panel` | `F4, Ctrl+F4` | The resource panel on or off |
| `watch.player-view` | `MouseLeft:double` | Takes the view of the player whose row is clicked |
| `watch.lock-view` | `MouseLeft:double` | Locks onto that player's camera |
<!-- END GENERATED: keys -->

These keys move in the [key editor](../../keys.md#the-key-editor), in **Game** and **Watching**, while this hack is on.
