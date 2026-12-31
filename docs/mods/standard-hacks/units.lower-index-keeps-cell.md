# Lower Unit Keeps Its Cell

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `units.lower-index-keeps-cell` |
| Games | Total Annihilation |
| Area | Units (`units`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

When two units stand on one map cell, the one with the lower unit number has it on every machine. In 3.1c
machines can disagree about who stands there, and units of different players push through each other.

![Diagram: off, two machines each give a contested cell to their own unit; on, both give it to the unit with the lower number](images/units.lower-index-keeps-cell.png)

## Configuration example

```yaml
hacks:
  units.lower-index-keeps-cell: true
```

## Details

### Behaviour

Each map cell keeps one ground unit and one aircraft. When a unit claims a cell another one holds, 3.1c leaves
it to the holder, unless the holder belongs to a player on another machine, who is then moved off. Each
machine therefore favours its own players.

With the hack on the claim goes by unit number: a unit with a lower number takes the cell, and any other
waits. The one without the cell is marked as before and claims it again when it is free.

### Network games

Unit numbers are the same on every machine, so all of them settle a cell the same way. In a game on one
machine it can change which of two overlapping units holds a cell.

### Implementation notes

- `occupy` in `src/totala/sim/spatial-state/src/spatial.cpp`, by `World::lower_index_keeps_cell`.
- Tests: `spatial-state` (`lower_index_keeps_a_cell`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `units.lower-index-keeps-cell`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `units.lower-index-keeps-cell: true` | On. |
| `units.lower-index-keeps-cell: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  units.lower-index-keeps-cell: true
```
<!-- END GENERATED: schema -->
