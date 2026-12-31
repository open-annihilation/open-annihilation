# Projectile Pool

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `weapons.projectile-pool` |
| Games | Total Annihilation and Kingdoms |
| Area | Weapons (`weapons`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 2 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Raises how many shots may be in flight at once. In 3.1c the limit is 300 for all players together, and a
weapon that finds no room does not fire, which large battles run into.

![Chart: 300 shots in flight at most when off, 3,000 with the hack at shots: 3000](images/weapons.projectile-pool.png)

## Configuration example

Room for 3,000 shots:

```yaml
hacks:
  weapons.projectile-pool: true
```

Room for 1,000 shots, and 3.1c's 300 explosions:

```yaml
hacks:
  weapons.projectile-pool:
    shots: 1000
    explosions: 300
```

## Details

### Behaviour

The match's shot pool holds `shots` records instead of 300. Nothing else about a shot changes. Enhanced Mode's
own, larger pool is kept when it is on.

`explosions` does the same for the pictures of explosions and flying pieces: past the limit a new one is not
shown. Each one shown draws from the match's random numbers, so this count too must be the same on every
machine.

### Network games

Each machine flies every player's shots, so all of them must have the same room. The hack plays only between
machines that agree on it.

### Implementation notes

- `projectile_pool_size` in `src/totala/sim/match-runtime/src/match.cpp` sizes the pool, which every reader bounds
  with `world_projectile_capacity`.
- Tests: `match-mod-rules`, and `kingdoms-app-match-radar` for the radar of a Kingdoms battle with more
  than 300 shots in flight.

### Kingdoms

The pool holds `shots` records instead of 300, and the emitters of hail, flames and waves that shots
carry grow with it. There is no `explosions`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `weapons.projectile-pool`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `weapons.projectile-pool: true` | On, every parameter at its default. |
| `weapons.projectile-pool: {shots: 3000}` | On, the parameters named set and the rest at their defaults. |
| `weapons.projectile-pool: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `weapons.projectile-pool: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `shots` | `int` | shots | `300` to `32767` | - | `300` | `3000` | `fixed` | `sim` | - |
| `explosions` | `int` | explosions | `300` to `3000` | - | `300` | `3000` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{shots: 300, explosions: 300}` |

`baseline` sets every parameter to its 3.1c value: the hack is on and plays as 3.1c.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### In Kingdoms

A profile whose base is `tak-30bb` has these parameters instead:

| Parameter | Type | Unit | Allowed | Length | Baseline (4.0BB) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `shots` | `int` | shots | `300` to `32767` | - | `300` | `3000` | `fixed` | `sim` | - |

| Preset | Values |
| --- | --- |
| `baseline` | `{shots: 300}` |

### Every parameter at its default

```yaml
hacks:
  weapons.projectile-pool:
    shots: 3000
    explosions: 3000
```
<!-- END GENERATED: schema -->
