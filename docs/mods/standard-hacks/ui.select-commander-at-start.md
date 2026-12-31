# Select Commander at Start

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.select-commander-at-start` |
| Games | Total Annihilation and Kingdoms |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A battle opens with your commander selected, or in Kingdoms your monarch, so that your first click gives an order and the build menu is open. In 3.1c and in Kingdoms 4.0BB a battle opens with nothing selected.

In a Total Annihilation skirmish, look at the panel below the minimap.

| Select Commander at Start | Side panel | First move order |
| --- | --- | --- |
| Off | Empty | Select your commander first. |
| On | The commander's build menu | Give the order straight away. |

![Kingdoms: the first moments of a skirmish. With the hack off nothing is selected and the side panel shows the shield; with it on the monarch is selected, with its orders and its build pictures open.](images/ui.select-commander-at-start-kingdoms.png)

*Kingdoms: a skirmish opens with the hack off, as 4.0BB opens it (left), and with the hack on (right).*

## Configuration example

```yaml
hacks:
  ui.select-commander-at-start: true
```

In Kingdoms the same line goes in a profile whose base is `tak-30bb`. In either game you can also turn it on in Settings, under Developer, with Developer Mode on. It acts from the next battle.

## Details

### Behaviour

| Battle | Total Annihilation | Kingdoms |
| --- | --- | --- |
| Skirmish | The commander is selected. | The monarch is selected. |
| Mission | Your first unit is selected: the commander where the mission gives you one. | The monarch is selected where the mission gives you one, and nothing otherwise. |
| Network game | Your own commander is selected. | Your own monarch is selected. |
| Loaded game | The selection the save holds stays. | The selection the save holds stays. |
| Watched recording | The first unit of the player you watch as is selected. | Nothing is selected: whoever watches has no units. |

In a Kingdoms campaign most chapters are led by a hero who is not a monarch, and open with nothing selected. Units you select before the battle's first tick stay selected in Kingdoms.

### 3.1c behaviour

A battle opens with nothing selected.

### Kingdoms behaviour

A battle opens with nothing selected.

### Network games

Players of one game may differ in it. Selecting a unit gives no order. It sets the mark on the unit that a click sets, on this machine alone, so a local trace that digests a unit's marks (`--trace-digest`) differs as it would after a click.

### Implementation notes

- Total Annihilation: `Runtime::enter_match_view` in `src/totala/app/runtime_loading.cpp`.
- Kingdoms: `select_opening_monarch` in `src/kingdoms/app/src/runtime_hotkeys.cpp`, which looks as the battle opens and once more after its first tick.
- The battle benchmark selects its commander itself (`Runtime::select_run_commander`) and does not depend on this hack.
- Tests: the scene `ui.select-commander-at-start` of `native-hacks`, `native-unit-page-memory` (the saved lab stays selected with the hack off and on), and `native-kingdoms-view-hacks-start`, `-mission`, `-load`, `-recording` and `-network`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.select-commander-at-start`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.select-commander-at-start: true` | On. |
| `ui.select-commander-at-start: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ui.select-commander-at-start: true
```
<!-- END GENERATED: schema -->
