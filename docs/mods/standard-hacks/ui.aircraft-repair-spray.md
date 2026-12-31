# Aircraft Repair Spray

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.aircraft-repair-spray` |
| Games | Total Annihilation |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

An aircraft that repairs a unit stops spraying nanolathe while its player cannot pay for the repair.

![A construction aircraft repairs a tank with no energy left: off, it still sprays; on, it does not](images/ui.aircraft-repair-spray.gif)

## Configuration example

```yaml
hacks:
  ui.aircraft-repair-spray: true
```

## Details

### Behaviour

A repairing aircraft tries a repair step each tick. The spray is drawn only for a step that went through.

### 3.1c behaviour

The spray is drawn for every step, paid for or not, so a stalled repair looks like one that is working. Ground units already spray only when the step goes through.

### Network games

This changes only what this machine shows. Players of one game may differ in it.

### Implementation notes

- `DisplayRules::repair_spray_when_repairing`, read in `src/totala/sim/match-runtime/src/tick_missions_vtol_build.cpp`.
- Test: `match-missions-vtol-build`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.aircraft-repair-spray`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.aircraft-repair-spray: true` | On. |
| `ui.aircraft-repair-spray: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ui.aircraft-repair-spray: true
```
<!-- END GENERATED: schema -->
