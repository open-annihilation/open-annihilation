# Self-Repair by Hit Points

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `repair.heal-per-second` |
| Games | Total Annihilation and Kingdoms |
| Area | Repair (`repair`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A unit's `HealTime` becomes the hit points it regenerates each second. Regeneration costs no energy, runs
on every tick and does not depend on how long the unit takes to build. Units still under construction do
not regenerate.

![Chart, measured in a match: a commander regenerates 3.7 hit points a second when off and 27 when on](images/repair.heal-per-second.png)

![Kingdoms: a Swordsman, a Darkest Priest and Kirenna, each brought down to 20 % health, mend themselves for 30 seconds. Left, 4.0BB: all three are at 33 %. Right, on: 20 %, 55 % and 100 %](images/repair.heal-per-second-kingdoms.gif)

*Kingdoms, three units that start at 20 % health. In 4.0BB they all mend at one pace and stand at 33 % after 30 seconds. With the hack on each gets its own `HealTime` in points a second: Kirenna, with 417, is whole again, and the Swordsman, with 0.4, hardly gains.*

## Configuration example

Switch it on, scaled by each type's armour:

```yaml
hacks:
  repair.heal-per-second: true
```

Give every type its plain `HealTime` in hit points a second:

```yaml
hacks:
  repair.heal-per-second:
    scaled-by-armour: false
```

## Details

### Behaviour

On each tick a unit simulated on this machine regenerates when its type's `HealTime` is above 0, its
health is above 0 and below `MaxDamage`, and it is finished. The hit points are

`HealTime × scale / 30`

where `scale` is the type's `DamageModifier` when `scaled-by-armour` is on, else 1. A type with a
`DamageModifier` of 0.128 takes 12.8% of each hit, so 106 points of `HealTime` give it back 13.6 hit points a
second, which are worth 106 points of the damage it takes.

The part of a hit point left over is carried to the next tick, so slow rates lose nothing. What is carried is
dropped when the unit reaches full health or dies.

`HealTime` is read as a whole number, as 3.1c reads it; a negative one gives nothing.

### Interactions

- This hack takes the place of [repair.healtime-self-heal](repair.healtime-self-heal.md): with both on, that
  one does nothing.
- [repair.rate](repair.rate.md) does not change it.

### Network games

The machine that simulates the unit regenerates it; other machines see its health through the usual unit
updates.

### Implementation notes

- `heal_per_second_due` in `src/totala/sim/simulation-state/src/simulation.cpp` decides the tick, and
  `self_heal_step` in `src/totala/sim/unit-health/src/unit_health.cpp` the amount;
  `TickHost::regenerate_health` in `src/totala/sim/match-runtime/src/tick_host_health.cpp` applies it.
- What each unit carries is the rule-state table `self-heal-remainders`: it is part of the match-state digest,
  and a saved game keeps it.
- Tests: `simulation-state-self-heal`, `unit-health-repair-rate` and `match-mod-rules`.

### Kingdoms

A Kingdoms unit mends itself every 8 ticks by the health its build time allows its heal time, so the
same `HealTime` gives a slow unit to build more a second than a quick one. With the hack on, a unit
gets back `HealTime` points a second, eight ticks' worth at a time, with the fraction carried in the
unit. `scaled-by-armour` multiplies that by the unit type's armour. Nothing under construction mends,
as in 4.0BB.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `repair.heal-per-second`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `repair.heal-per-second: true` | On, every parameter at its default. |
| `repair.heal-per-second: {scaled-by-armour: true}` | On, the parameters named set and the rest at their defaults. |
| `repair.heal-per-second: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `scaled-by-armour` | `bool` | - | `true`, `false` | - | `false` | `true` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

This hack has no presets.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### Every parameter at its default

```yaml
hacks:
  repair.heal-per-second:
    scaled-by-armour: true
```
<!-- END GENERATED: schema -->
