# Stacked Aircraft Damage

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `weapons.stacked-aircraft-damage` |
| Games | Total Annihilation and Kingdoms |
| Area | Weapons (`weapons`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Aircraft that hover over one another all take a blast's damage. In 3.1c each map cell keeps one aircraft, so
the rest of a stack is never hurt by area damage.

![Diagram: three aircraft share a cell; off, a 50-damage blast hurts one of them; on, all three](images/weapons.stacked-aircraft-damage.png)

![Kingdoms chart, measured in eight battles: Rocs hurt in the first five seconds, of 30 that take off over one another beside four Fire Wagons. Off: 2 to 5. On: 3 to 15](images/weapons.stacked-aircraft-damage-kingdoms.png)

*Kingdoms, thirty Rocs taking off over one another beside four Fire Wagons, in eight battles each played with the hack off and on. Off, two to five of them are hurt; on, up to fifteen. Where the flames meet no crowded cell, both come out the same.*

## Configuration example

Reach six more aircraft over each cell:

```yaml
hacks:
  weapons.stacked-aircraft-damage: true
```

Reach two more:

```yaml
hacks:
  weapons.stacked-aircraft-damage: 2   # shorthand for {extra-per-cell: 2}
```

## Details

### Behaviour

A blast walks the map cells around it and hurts the ground unit and the aircraft each one holds. With the hack
on it then also hurts the airborne units whose footprint covers the cell, in unit-number order, up to
`extra-per-cell` of them; one the cell itself holds counts among them. The list of aircraft is made at the
first blast of each tick. Carried units and aircraft off the map are not on it (see
[air.off-map-targets](air.off-map-targets.md)).

Each unit is hurt once by a blast. 3.1c remembers only so many units a blast has reached, and past that count
may hurt one again; with the hack on every one is remembered. A unit reached by a blast that another blast set
off, as an interceptor's does, is not hurt again by the outer one.

Distance, armour and edge effectiveness are as in 3.1c.

### Implementation notes

- `Match::detonate_area` in `src/totala/sim/match-runtime/src/tick_projectiles.cpp`, with
  `Match::list_stacked_aircraft` in `off_map_targets.cpp` and `strike_stacked_aircraft` in
  `blast_targets.hpp`.
- Tests: `match-mod-rules`.

### Kingdoms

A Kingdoms map cell also holds one flyer. Up to seven that share a cell take turns in it by chance;
a cell more of them share holds none, and a blast there hurts none in 4.0BB. With the hack on, a
blast reaches up to `extra-per-cell` more flyers over each cell, in the order of their unit slots.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `weapons.stacked-aircraft-damage`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `weapons.stacked-aircraft-damage: true` | On, every parameter at its default. |
| `weapons.stacked-aircraft-damage: {extra-per-cell: 6}` | On, the parameters named set and the rest at their defaults. |
| `weapons.stacked-aircraft-damage: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `weapons.stacked-aircraft-damage: 6` | On, the shorthand: a bare value sets `extra-per-cell`. |
| `weapons.stacked-aircraft-damage: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `extra-per-cell` | `int` | aircraft | `0` to `64` | - | `0` | `6` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{extra-per-cell: 0}` |

`baseline` sets every parameter to its 3.1c value: the hack is on and plays as 3.1c.

### Shorthand

The hack has one parameter, so a bare value sets `extra-per-cell`: `weapons.stacked-aircraft-damage: 6` is `weapons.stacked-aircraft-damage: {extra-per-cell: 6}`.

### Every parameter at its default

```yaml
hacks:
  weapons.stacked-aircraft-damage:
    extra-per-cell: 6
```
<!-- END GENERATED: schema -->
