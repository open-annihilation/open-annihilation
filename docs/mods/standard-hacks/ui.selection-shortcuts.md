# Selection Shortcuts

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.selection-shortcuts` |
| Games | Total Annihilation and Kingdoms |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 2 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Adds selection shortcuts: a double-click selects every on-screen unit of the selected types (while Double-click selects, in Settings › Controls, is On screen), Ctrl+S, Ctrl+B and Ctrl+F select mobile combat units or cycle idle builders and factories, W, B and Y filter a drag box, and Ctrl with Shift steps a build queue by 100. 3.1c has none of these.

![A grid of Arm Stumpy tanks and Peewee kbots; every Stumpy has a green selection box, and none of the Peewees does.](images/ui.selection-shortcuts-double-click.png)

*A double-click on one Stumpy selects every Stumpy on screen, while the Peewees mixed in among them stay unselected.*

![Kingdoms: Ctrl+B pressed again and again, then Ctrl+F, in both games. The original selects both mages at once each time; Open Annihilation goes from one idle builder to the next. Ctrl+F selects the barracks in both.](images/ui.selection-shortcuts-kingdoms.gif)

*Kingdoms: the same keys in Kingdoms 4.0BB (left), whose own Ctrl+B takes both mages at once, and in Open Annihilation with the hack on (right).*

## Configuration example

```yaml
hacks:
  ui.selection-shortcuts: true
```

## Details

All shortcuts act on the local player's units in this machine's view.

#### Unit sets

The shortcuts pick from three sets of unit types:

- mobile combat units: the types in the `CTRL_W` category that do not fly;
- constructors: the types in `CTRL_B`, or, when no type is in it, the
  builders that move and are neither an air base nor a commander;
- factories: the types in `CTRL_F`, or, when no type is in it, the
  builders that do not move.

A commander is a type that both shows its player's name and hides its
damage.

#### Double-click

A double-click (left or right) on one of the local player's units gathers
the types of every selected unit, then replaces the selection with the
local player's finished, selectable units on screen of those types. It
drops the armed command. It does nothing while the game is paused, while
the megamap is open, or while the line-build key is held. With
[ui.build-tools](ui.build-tools.md) on, a left double-click on one of the
player's own mobile units with the snap override key held drags that unit
instead.

That is the double-click while **Double-click selects**, in
[Settings › Controls](../../settings.md#controls), is On screen, the
default. With On the map the hack leaves the double-click to the game: a
left double-click selects the clicked unit's type on the whole map, as
3.1c's does, and a right double-click is two of the game's right presses.

A player can give **Select type on screen** another button in the key
editor. Its double-click then takes the shortcut, choosing the unit under
it first when it is not selected, and the left and right ones no longer do.

#### Ctrl+S, Ctrl+B, Ctrl+F

- Ctrl+S replaces the selection with the local player's finished mobile
  combat units on screen.
- Ctrl+B selects the next idle constructor and centres on it. A unit counts
  when its health is above 1 percent, it can move, its type is a
  constructor and its first order is none or standing by. The walk goes
  through the player's units by index from after the last one picked; past
  the end it starts again once from the beginning, so the player's first
  unit is never picked after the walk wraps, nor at the very start.
- Ctrl+F does the same for factories: a unit counts when it is selectable,
  finished, its type is a factory and its first order is not building.

Shift with these keys leaves them to the game.

#### Drag box filters

Holding W, B or Y as a drag box closes keeps only the mobile combat units,
constructors or factories of the box's selection; W wins over B, and B over
Y. A key let go at the same moment as the button, its release arriving
with the button's, still counts as held.

#### `unfinished-alone`

With [orders.factory-prequeue](orders.factory-prequeue.md) a click selects a
factory still being built. This parameter keeps such a factory selected only
on its own: as soon as anything else is selected too, by a Shift-click, a
box, a key or a squad, on the battlefield or on the megamap, the unfinished
factory leaves the selection. So an order for a group never also goes to a
factory that was clicked before. Without it, a Shift-click adds units to the
unfinished factory and the factory to other units.

![A click on an unfinished kbot lab, then a Shift-click on a tank and one on another, side by side: Total Annihilation 3.1c selects only the tanks; Open Annihilation without the parameter keeps the lab selected with the tanks; with it, the lab leaves the selection as the first tank joins.](images/ui.selection-shortcuts-unfinished-alone.gif)

*The same clicks on the same saved game. In 3.1c an unfinished factory cannot be selected; with `orders.factory-prequeue` it can, and `unfinished-alone` drops it as soon as a tank is selected too.*

#### Queue step

A Shift-click on a build button adds or removes 100 instead of 5 while Ctrl
is held.

#### `same-type-bitset-fix`

This parameter makes Ctrl+Z, which adds every unit of the selected types
anywhere on the map, work with every unit type. Without it Ctrl+Z gathers
the selected types in a set of `limits.unit-types`' `bitset-bits` type ids
(512 in 3.1c), and a unit whose type id is past that set is neither matched
nor added; 3.1c itself fails there. With it, and the hack on, the set holds
every type id. The double-click's type set holds as many types as the
category masks.

3.1c has none of these shortcuts and steps a build queue by 5 with Shift.

### In a network game

This is a view rule: it changes only what this machine shows and how its own input works, never what another machine is told. It is not part of the match hash, so players in one game may have it on, off or set differently without breaking the game.

### Related hacks

- [ui.megamap](ui.megamap.md) has its own double-click selection on the
  megamap.
- [console.key-remaps](console.key-remaps.md) moves keys that would clash
  with these.
- [ui.build-tools](ui.build-tools.md) uses the line-build key that turns
  the double-click off.

### In Kingdoms

Kingdoms already selects the units of one type with a double-click and has keys for the units on
screen, so there the hack adds the two cycles:

- Ctrl+B selects your next idle builder, alone, and centres on it;
- Ctrl+F does the same for buildings that build.

A unit is idle while it has no order or stands by. The cycle starts after the last unit it gave and
comes round to the first. With Shift or Alt the two keys do what the game's key table says, as
they do with the hack off. Ctrl+S stays Save Game, and there are no drag box filters and no queue
step.

### Implementation notes

- The engine reads `UiRules::selection_shortcuts` (fields `enabled` and
  `same_type_bitset_fix`); `src/totala/app/runtime_hotkeys.cpp` reads the latter
  for Ctrl+Z.
- `src/totala/sim/selection/include/oa/sim/selection/shortcuts.hpp` holds the
  sets, the selections, the idle cycles, the drag filters and the queue
  step.
- `src/totala/app/runtime_selection_shortcuts.cpp` takes the double-click, the
  Ctrl keys and the drag filters; `src/totala/app/runtime_events.cpp` routes the
  right double-click; `src/totala/app/runtime_order_panel.cpp` sets the queue step.
- In Kingdoms `select_next_idle` in `src/kingdoms/ui/hud/src/desktop.cpp` makes the walk and
  `take_idle_key` in `src/kingdoms/app/src/runtime_hotkeys.cpp` takes the keys;
  `kingdoms-ui-hud-desktop` (`check_idle_cycle`) tests it.
- Tests: `sim-selection-shortcuts` (`src/totala/sim/selection/tests/shortcuts_test.cpp`)
  and `ui-hud-order-panel` (the Ctrl queue step).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.selection-shortcuts`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.selection-shortcuts: true` | On, every parameter at its default. |
| `ui.selection-shortcuts: {same-type-bitset-fix: true}` | On, the parameters named set and the rest at their defaults. |
| `ui.selection-shortcuts: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `same-type-bitset-fix` | `bool` | - | `true`, `false` | - | `false` | `true` | `fixed` | `view` | - |
| `unfinished-alone` | `bool` | - | `true`, `false` | - | `false` | `false` | `fixed` | `view` | - |

Adjustable: `fixed`: only the profile sets it.

- `unfinished-alone` was added after the entry was released. A profile that leaves it at `false` keeps the hashes it had.

### Presets

This hack has no presets.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### In Kingdoms

A profile whose base is `tak-30bb` has these parameters instead:

| Parameter | Type | Unit | Allowed | Length | Baseline (4.0BB) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |

### Every parameter at its default

```yaml
hacks:
  ui.selection-shortcuts:
    same-type-bitset-fix: true
    unfinished-alone: false
```
<!-- END GENERATED: schema -->

## Keys

<!-- BEGIN GENERATED: keys -->
| Action | Default chords | What it does |
| --- | --- | --- |
| `pointer.select-type-on-screen` | `MouseLeft:double` | The selected types on screen, or that type on the map, as Settings says |
| `build.hundred-modifier` | `Ctrl` | Held with the queue modifier: a build button adds or takes 100 |
| `select.idle-builders` | `Ctrl+B` | Cycles idle constructors, centring on each |
| `select.idle-factories` | `Ctrl+F` | Cycles idle factories |
| `select.armed-on-screen` | `Ctrl+S` | Mobile armed units on screen, not aircraft |
| `select.box-combat` | `@KeyW` | Held as a box is released: keep mobile combat units |
| `select.box-builders` | `@KeyB` | Held as a box is released: keep constructors |
| `select.box-factories` | `@KeyY` | Held as a box is released: keep factories |
<!-- END GENERATED: keys -->

These keys move in the [key editor](../../keys.md#the-key-editor), in **Pointer** and **Selection**, while this hack is on.
