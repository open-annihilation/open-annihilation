# Repair Speed

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `repair.speed` |
| Games | Total Annihilation and Kingdoms |
| Area | Repair (`repair`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A builder's repair heals several times as much for the same energy and in the same number of steps.

![Chart, measured in a match: a construction kbot repairs a Bulldog in 22 seconds with repair.speed: 3, and is still at it after 50 when off](images/repair.speed.png)

![Kingdoms: a Mage Builder repairs a Caged Demon that starts at 10 % health. After 13 seconds: left, hack off, it is at 41 %. Right, on: 96 %](images/repair.speed-kingdoms.gif)

*Kingdoms, a Mage Builder repairing a Caged Demon that starts at 10 % health. After 13 seconds it is at 41 % with the hack off, as in 4.0BB, and at 96 % with it on.*

## Configuration example

Repair three times as fast:

```yaml
hacks:
  repair.speed: true
```

Repair twice as fast:

```yaml
hacks:
  repair.speed: 2   # shorthand for {multiplier: 2}
```

## Details

### Behaviour

The hack multiplies the heal of each repair step by `multiplier`. The energy asked is the step's own, so a
repair costs a `multiplier`th of what it did.

- Under [repair.rate](repair.rate.md) `exact-remainder` the multiplier goes in before the division by
  `BuildTime`, so the remainder carried is that of the faster repair.
- Under `clamp-min-1`, and in 3.1c's `clamp-max-1`, the step's whole heal is multiplied after it is clamped:
  3.1c's one hit point a step becomes `multiplier`.

Regeneration from `HealTime`, in which a unit repairs itself, keeps its own pace. Repair pads, towers and
builders all repair at the new speed.

### Network games

The machine that simulates the repairing unit runs the step.

### Implementation notes

- `recover_health` and `recover_health_exactly` in `src/totala/sim/unit-health/src/unit_health.cpp`.
- Tests: `unit-health-repair-rate`.

### Kingdoms

The multiplier applies to a builder's repair step, which costs mana. The step heals that many times
as much for the same mana. A unit that mends itself keeps its pace. The product is taken after
[repair.rate](repair.rate.md) has bounded the step.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `repair.speed`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `repair.speed: true` | On, every parameter at its default. |
| `repair.speed: {multiplier: 3}` | On, the parameters named set and the rest at their defaults. |
| `repair.speed: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `repair.speed: 3` | On, the shorthand: a bare value sets `multiplier`. |
| `repair.speed: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `multiplier` | `int` | x heal | `1` to `64` | - | `1` | `3` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{multiplier: 1}` |

`baseline` sets every parameter to its 3.1c value: the hack is on and plays as 3.1c.

### Shorthand

The hack has one parameter, so a bare value sets `multiplier`: `repair.speed: 3` is `repair.speed: {multiplier: 3}`.

### Every parameter at its default

```yaml
hacks:
  repair.speed:
    multiplier: 3
```
<!-- END GENERATED: schema -->
