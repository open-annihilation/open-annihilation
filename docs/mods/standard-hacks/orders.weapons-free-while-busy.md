# Fire While Building

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `orders.weapons-free-while-busy` |
| Games | Total Annihilation and Kingdoms |
| Area | Orders (`orders`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A builder's weapons keep choosing their own targets while it builds or does other busy work, where 3.1c holds them idle until the work ends. The profile names which kinds of work leave the weapons free. Kingdoms 4.0BB holds a builder's weapons in the same way, and the hack frees them there too.

![A Commander building a Vehicle Plant while an enemy A.K. walks up beside it: off, the A.K. stands unharmed; on, the Commander shoots it without stopping the build](images/orders.weapons-free-while-busy.png)

**In the original game.** The original 3.1c game holds the weapons the same way: its Commander goes on building with an enemy A.K. beside it and does not fire until the work ends.

![The original 3.1c game: a Commander building a Vehicle Plant with an enemy A.K. standing beside it, not fired on](images/orders.weapons-free-while-busy-original.png)

![Kingdoms, the king raises a watch tower while a zombie walks up. In 4.0BB it claws him and he does not strike back while he builds. In Open Annihilation he kills it from afar and goes on building.](images/orders.weapons-free-while-busy-kingdoms.gif)

*In Kingdoms, the king raises a watch tower while a zombie comes at him. Left: 4.0BB's king does not fight while he builds. Right: with the hack on, he strikes it down and the tower goes on rising.*

## Configuration example

```yaml
hacks:
  orders.weapons-free-while-busy: true   # free while building (nanolathe) only
```

Free the weapons in every busy state, using the shorthand that sets `states`:

```yaml
hacks:
  orders.weapons-free-while-busy: [nanolathe, help-build, capture, reclaim-unit, repair]
```

## Details

When a builder enters a busy state, 3.1c **occupies** all its weapon slots: they fire only at what an order gives them and drop any target they had. For each state listed in `states`, the hack **frees** the slots instead, so an armed builder fights back while it works.

| State | The builder is |
| --- | --- |
| `nanolathe` | building a structure or unit it was ordered to build |
| `help-build` | helping another builder with its construction |
| `capture` | capturing an enemy unit |
| `reclaim-unit` | reclaiming a unit |
| `repair` | repairing a unit |

### Kingdoms behaviour

Kingdoms has three of these kinds of work: `nanolathe` (building), `help-build` and `repair`, for builders on foot and flying builders alike. No Kingdoms unit captures or reclaims another, so `capture` and `reclaim-unit` may be listed there and change nothing. Clearing or raising a feature holds the weapons as in 4.0BB.

### States that never change

States the hack does not cover stay as in 3.1c whatever the list says: reclaiming a feature, resurrecting, being built, being transported and being paralysed.

**Baseline.** The `baseline` preset, an empty list, occupies the weapons in every busy state, as 3.1c does.

**Network games.** The machine that owns the builder runs its orders. The list is part of the profile hash, so every machine plays by the same states.

**Related hacks.** [orders.selective-weapon-occupy](orders.selective-weapon-occupy.md) makes the same occupy-or-free choice for Attack orders.

### Implementation notes

- The engine applies it in `GroundMissions::occupy_weapons_while_busy` (`src/totala/sim/match-runtime/src/ground_missions.hpp`), which reads `rules.orders.weapons_free_while_busy.states`. The build, help-build, capture, unit-reclaim and repair missions in `src/totala/sim/match-runtime/src/tick_missions_build.cpp` call it as they enter their busy state.
- Kingdoms: `hold_weapons` in `src/kingdoms/sim/orders/src/construction_orders.cpp` for builders on foot and in `seat_orders.cpp` for flying builders, by the same `rules.orders.weapons_free_while_busy.states`.
- Tests: `busy_states_free_the_weapons` in `src/totala/sim/match-runtime/tests/order_rules_test.cpp` (ctest `match-order-rules`) checks each state with and without the hack. `src/data/mod-profile/tests/mod_profile_test.cpp` (ctest `data-mod-profile`) checks the shorthand, the preset and a repeated state. `test_weapons_while_busy` in `src/kingdoms/app/tests/order_hacks_test.cpp` (ctest `kingdoms-app-order-hacks`) checks Kingdoms with the hack off, on for repairs, and on for other work. `native-kingdoms-hack-battles` plays it in Kingdoms, off and on.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `orders.weapons-free-while-busy`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `orders.weapons-free-while-busy: true` | On, every parameter at its default. |
| `orders.weapons-free-while-busy: {states: [nanolathe]}` | On, the parameters named set and the rest at their defaults. |
| `orders.weapons-free-while-busy: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `orders.weapons-free-while-busy: [nanolathe]` | On, the shorthand: a bare value sets `states`. |
| `orders.weapons-free-while-busy: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `states` | `set<enum>` | - | `nanolathe`, `help-build`, `capture`, `reclaim-unit`, `repair`; each at most once | any | `[]` | `[nanolathe]` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{states: []}` |

`baseline` sets every parameter to its 3.1c value: the hack is on and plays as 3.1c.

### Shorthand

The hack has one parameter, so a bare value sets `states`: `orders.weapons-free-while-busy: [nanolathe]` is `orders.weapons-free-while-busy: {states: [nanolathe]}`.

### Every parameter at its default

```yaml
hacks:
  orders.weapons-free-while-busy:
    states: [nanolathe]
```
<!-- END GENERATED: schema -->
