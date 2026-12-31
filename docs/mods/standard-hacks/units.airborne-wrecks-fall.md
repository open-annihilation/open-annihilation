# Airborne Wrecks Fall

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `units.airborne-wrecks-fall` |
| Games | Total Annihilation and Kingdoms |
| Area | Units (`units`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

The wreck of a unit that dies in the air falls to the ground. In 3.1c it can hang where the unit died.

![Diagram: off, the wreck of an aircraft hangs where it died; on, it falls to the ground](images/units.airborne-wrecks-fall.png)

## Configuration example

```yaml
hacks:
  units.airborne-wrecks-fall: true
```

## Details

### Behaviour

When a dead unit leaves a wreck model that is at rest, above the ground, and the ground there is higher than the sea, the wreck starts to fall. Gravity takes it down from there as it does any falling wreck.

Wrecks over water sink as in 3.1c, and a wreck that is a sprite is not changed.

### 3.1c behaviour

A wreck model over land starts with no speed. One that was placed above the ground stays there.

### Network games

All machines must use the same setting; it is part of the profile hash.

### Implementation notes

- `Match::spawn_corpse` in `src/totala/sim/match-runtime/src/tick_damage.cpp`.
- Test: `match-mod-rules` (`airborne_wrecks_fall`).

### Kingdoms

The remains of a Kingdoms unit fall the same way, whether it left its body, a statue or a block of
ice.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `units.airborne-wrecks-fall`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `units.airborne-wrecks-fall: true` | On. |
| `units.airborne-wrecks-fall: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  units.airborne-wrecks-fall: true
```
<!-- END GENERATED: schema -->
