# Drawn Move Formations

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.move-formations` |
| Games | Total Annihilation and Kingdoms |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A group can be sent to a line of any shape. Hold Alt, draw the line, and the selected units spread out along it.

![Alt and a drag with a group selected: off, a selection box; on, marks along the drawn line, and the units walk to them](images/ui.move-formations.gif)

![The marks beside those of 3.1c with a mod that has them](images/ui.move-formations-compare.png)

![Kingdoms, eight swordsmen, Move armed and a curve drawn with Alt held. In 4.0BB the drag draws a selection box and nobody moves. In Open Annihilation a square marks each unit's place along the curve, and the swordsmen walk to them.](images/ui.move-formations-kingdoms.gif)

*In Kingdoms, the same drag with Move armed and Alt held. Left: in 4.0BB it draws a selection box, and nobody moves. Right: with the hack on, the eight swordsmen spread out along the drawn curve.*

## Configuration example

```yaml
hacks:
  ui.move-formations: true
```

## Details

### Behaviour

With two or more movable units selected, hold Alt (`build.snap-override`) and press the button that would give a move: the left one with Move armed or in the left-click interface, the right one in the right-click interface. Drag to draw the line. A mark shows each unit's place.

- The places are the same distance apart along the line, with one at each end.
- Each unit takes one place, shared out so that the units walk as little as possible. Above 200 units they keep the order they stand in along the line.
- With Shift held at the press, the moves join the queues and Move stays armed.
- A press without a drag gives the ordinary move. Pressing another button gives the line up.

In the Full 3D view, Alt and a left drag turns the camera. There, arm Move first (its button, or its key), and the drag draws the line instead. With the right-click interface the right button draws it at once in every view.

### Kingdoms behaviour

The line is drawn as above, with a small square at each unit's place. Under
the pointer's own order, a press on a unit is an ordinary click.

### 3.1c behaviour

A move sends each unit to its place in the group around the click. Kingdoms 4.0BB does the same.

### Network games

The units get ordinary move orders, so other machines need nothing. Players of one game may differ in this setting.

### Implementation notes

- `spread_along` and `share_places` in `src/ui/placement-tools/src/move_formation.cpp`, driven by `Runtime::formation_pointer`.
- Kingdoms: `draw_move` in `src/kingdoms/app/src/runtime_build_tools.cpp`.
- Test: `ui-placement-tools` (`drawn_moves`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.move-formations`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.move-formations: true` | On. |
| `ui.move-formations: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ui.move-formations: true
```
<!-- END GENERATED: schema -->

## Keys

<!-- BEGIN GENERATED: keys -->
| Action | Default chords | What it does |
| --- | --- | --- |
| `build.snap-override` | `Alt` | Held: no mex or wreck snap, and drag queued orders |
<!-- END GENERATED: keys -->
