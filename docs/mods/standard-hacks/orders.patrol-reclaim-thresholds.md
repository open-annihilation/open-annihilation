# Patrol Reclaim Thresholds

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `orders.patrol-reclaim-thresholds` |
| Games | Total Annihilation and Kingdoms |
| Area | Orders (`orders`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 2 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Builders on patrol reclaim wrecks and rocks when a resource runs low. In 3.1c low means under 20% of storage.
With this hack a mod chooses the shares, and each player can change their own during a game. In Kingdoms the share is of the mana pool, and the profile sets it.

![Diagram: off, builders on patrol reclaim below 20% of storage; on, below the shares a player has set](images/orders.patrol-reclaim-thresholds.png)

![Kingdoms, a Mage Builder on patrol beside a damaged cage and two rocks. In 4.0BB it repairs the cage. In Open Annihilation, told to save mana, it leaves the cage and clears the rocks.](images/orders.patrol-reclaim-thresholds-kingdoms.gif)

*In Kingdoms, a Mage Builder on patrol beside a damaged cage and two rocks. Left: 4.0BB's builder repairs the cage, which spends mana. Right: with `mana-percent: 100` and the patrol options on, it leaves the cage and clears the rocks.*

## Configuration example

Keep 3.1c's 20% and add the commands:

```yaml
hacks:
  orders.patrol-reclaim-thresholds: true
```

Start every player at half of the metal storage:

```yaml
hacks:
  orders.patrol-reclaim-thresholds:
    metal-percent: 50
```

## Details

### Behaviour

A patrolling builder, on the ground or in the air:

- looks for units to repair and buildings to help only while energy is at or above `energy-percent` of
  storage;
- on the ground, looks for things to reclaim only while metal is below `metal-percent` or energy below
  `energy-percent`;
- then picks metal when metal is low, energy when energy is low, and otherwise whatever still fits.

[orders.con-patrol-guard-options](orders.con-patrol-guard-options.md) still decides whether it does either.

### Kingdoms behaviour

Kingdoms has one parameter, `mana-percent`, a share of the player's mana pool. While mana is below it, a
patrolling builder on foot does not repair or help, which would spend mana. It clears features instead when
[orders.con-patrol-guard-options](orders.con-patrol-guard-options.md) lets it. In 4.0BB a patrolling builder repairs and helps
however little mana there is. The commands below are Total Annihilation's.

### Commands

| Command | Does |
| --- | --- |
| `+setreclaimmetal <0-100>` | Sets the player's own share for metal. |
| `+setreclaimenergy <0-100>` | Sets the player's own share for energy. |

A percent sign after the number is allowed. Without a number the command shows its use and the share now.
Computer players keep the profile's shares.

### Network games

A builder's machine alone decides what it looks for, so the shares are not sent. A saved game keeps them; the
match-state digest leaves them out, since machines differ.

### Implementation notes

- `Match::patrol_reclaim_percent`, read by `GroundMissions::repair_patrol`
  (`src/totala/sim/match-runtime/src/tick_missions_ground.cpp`) and the aircraft's patrol
  (`tick_missions_vtol_build.cpp`). The shares are the rule-state table `patrol-reclaim-shares`.
- The commands are in `src/totala/ui/console/src/commands.cpp`.
- Kingdoms: `mana_low` in `src/kingdoms/sim/orders/src/ground_orders.cpp`.
- Tests: `match-mod-rules` and `ui-console`; `kingdoms-sim-orders-ground-orders` (`check_patrol_work`). `native-kingdoms-hack-battles` plays it in Kingdoms, off and on.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `orders.patrol-reclaim-thresholds`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `orders.patrol-reclaim-thresholds: true` | On, every parameter at its default. |
| `orders.patrol-reclaim-thresholds: {metal-percent: 20}` | On, the parameters named set and the rest at their defaults. |
| `orders.patrol-reclaim-thresholds: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `metal-percent` | `int` | percent | `0` to `100` | - | `20` | `20` | `fixed` | `sim` | - |
| `energy-percent` | `int` | percent | `0` to `100` | - | `20` | `20` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

This hack has no presets.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### In Kingdoms

A profile whose base is `tak-30bb` has these parameters instead:

| Parameter | Type | Unit | Allowed | Length | Baseline (4.0BB) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `mana-percent` | `int` | percent | `0` to `100` | - | `0` | `20` | `fixed` | `sim` | - |

### Every parameter at its default

```yaml
hacks:
  orders.patrol-reclaim-thresholds:
    metal-percent: 20
    energy-percent: 20
```
<!-- END GENERATED: schema -->
