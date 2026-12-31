# Circular Interceptor Coverage

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `weapons.circular-interceptor-coverage` |
| Games | Total Annihilation |
| Area | Weapons (`weapons`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

An interceptor, such as an anti-nuke, covers a circle around it instead of a square, and the ring on the minimap shows where that circle really is.

![The minimap ring of a missile defence, drawn short when off and at its real reach when on, above a diagram of the square and the circle it covers](images/weapons.circular-interceptor-coverage.png)

## Configuration example

```yaml
hacks:
  weapons.circular-interceptor-coverage: true
```

## Details

### Behaviour

An interceptor weapon may shoot at an enemy's targetable shot when the point the shot is aimed at lies no further from the unit than the weapon's `coverage`, measured on the map without height.

The minimap draws the ring of a selected interceptor at the whole `coverage`.

### 3.1c behaviour

The aim point has to be within `coverage` along x and along z separately, which is a square, so shots at its corners are intercepted from up to 1.4 times as far. The minimap's ring is drawn 512 map pixels inside `coverage`.

### Network games

All machines must use the same setting; it is part of the profile hash.

### Implementation notes

- `find_interceptor_target` in `src/totala/sim/weapon-execution/src/interceptor.cpp` and `radar_compose_final` in `src/totala/present/world-renderer/src/radar.cpp`.
- Test: `weapon-interceptor` (`circular_coverage`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `weapons.circular-interceptor-coverage`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `weapons.circular-interceptor-coverage: true` | On. |
| `weapons.circular-interceptor-coverage: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  weapons.circular-interceptor-coverage: true
```
<!-- END GENERATED: schema -->
