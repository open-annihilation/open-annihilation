# Reload Bars

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.reload-bars` |
| Games | Total Annihilation |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A bar under the health bar shows how far a slow weapon has reloaded. The mod marks the weapons that get one.

![Two artillery vehicles with a reload bar under the health bar: half full on the left after a shot, full on the right](images/ui.reload-bars.png)

![Two artillery vehicles firing at the ground, in both games: Total Annihilation 3.1c on the left shows only their green health bars; Open Annihilation on the right shows a second bar under each health bar that empties with a shot and fills again as the weapon reloads.](images/ui.reload-bars-comparison.gif)

*The same saved game in both: 3.1c shows no reload, and with the hack the bar under the health bar fills until the next shot.*

## Configuration example

```yaml
data-keys:
  weapon:
    reloadbar: weapons.reload-bar
hacks:
  ui.reload-bars: true
```

A weapon file then marks a weapon:

```text
[ARM_GUARDIAN_GUN]
{
...
reloadbar=1;
}
```

## Details

### Behaviour

The bar shows wherever the health bar does: for the player's own units, while health bars are on. It has the health bar's size and touches it from below, and it shrinks with it as the view zooms out.

- It is full while the weapon is ready, empties when the weapon fires, and fills again over the weapon's reload time. It gets brighter in seven steps on the way.
- A unit with several marked weapons shows the one with the longest reload time, the first of equals.
- A stockpiled weapon shows none; [ui.unit-counters](ui.unit-counters.md) counts its shots. Neither does a unit under construction.
- The number of the unit's squad moves down to stay clear of the bar.

The mark is the `weapons.reload-bar` data key, the low bit of the weapon's integer under the key the profile binds. A profile may bind it only with this hack on.

### 3.1c behaviour

3.1c shows nothing of a weapon's reload.

### Network games

This changes only what this machine shows. Players of one game may differ in it.

### Implementation notes

- `unit_reload_bar` in `src/totala/ui/hud/src/reload_bar.cpp` lays the bar out and `Runtime::draw_reload_bar` draws it, in the classic and the Full 3D view.
- Tests: `ui-hud-reload-bar`, `data-defs-rule-keys` and the scene `ui.reload-bars` of [the hack checks](../hack-checks.md).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.reload-bars`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.reload-bars: true` | On. |
| `ui.reload-bars: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Data keys

These data keys are read only while the hack is on:

| Data key | File | Usual key | Overrides |
| --- | --- | --- | --- |
| `weapons.reload-bar` | weapon | `reloadbar` | - |

### Every parameter at its default

```yaml
hacks:
  ui.reload-bars: true
```
<!-- END GENERATED: schema -->
