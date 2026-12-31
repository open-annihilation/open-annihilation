# Guards Obey Standing Orders

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `orders.guard-respects-stances` |
| Games | Total Annihilation |
| Area | Orders (`orders`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A unit guarding another answers an attack on it by its own standing orders. On Hold Fire it does nothing, on Hold Position it shoots from where it is, and on Maneuver it chases only while it is close to the unit it guards. In 3.1c a guard always leaves to chase the attacker.

![Two Stumpies on Hold Position guard a Construction Kbot that a Storm shoots from far away, 3.1c on the left and Open Annihilation with the hack on the right. In 3.1c both tanks drive off after the Storm; with the hack they stay beside the builder](images/orders.guard-respects-stances.gif)

*Two Stumpies on Hold Position guard a builder under fire. Left: 3.1c, where they leave it to chase the Storm. Right: Open Annihilation with this hack.*

## Configuration example

```yaml
hacks:
  orders.guard-respects-stances: true
```

## Details

### Behaviour

When the unit it guards is hit, a guard is told and turns to the last unit that hit it. An allied attacker and a type the guard may not chase are ignored, as in 3.1c. With this hack on, the guard's standing orders then decide:

| Orders | The guard |
| --- | --- |
| Hold Fire | Lets the attacker be |
| Hold Position | Aims the weapons that reach the attacker and stays |
| Maneuver | Chases while it is within its leash of the unit it guards; beyond the leash it aims the weapons that reach and stays |
| Roam | Attacks, as in 3.1c |

The leash is the type's `ManeuverLeashLength`, measured in whole world units between the guard and the unit it guards. A type without one has no limit. The chase itself is leashed to where the guarded unit stood when it began, so the guard gives up and comes back when the attacker leads it further away.

A weapon is aimed when it may fire on its own, is not fired by command only, and reaches the attacker. A weapon already on a target it reaches, and is not told to avoid, keeps it.

After any of these the guard goes on with the rest of its work: it repairs, helps to build and follows. The hack covers guards on the ground and in the air.

### 3.1c baseline

A guard attacks whatever its fire and move orders are, with no leash. If the attack cannot be ordered and the guard is not on Hold Fire, its weapons aim at the attacker instead.

### Interactions

- [`air.guard-respects-hold-position`](air.guard-respects-hold-position.md) makes an aircraft on Hold Position ignore the attacker entirely. With both on, this hack decides, and the aircraft aims.
- [`orders.guard-stale-attacker`](orders.guard-stale-attacker.md) decides whether the attacker still counts before this hack is asked.

### Implementation notes

- `TickHost::answer_guard_attacker` in `src/totala/sim/match-runtime/src/tick_host_guard.cpp`, for the ground guard in `tick_missions_attack.cpp` and the air guard in `tick_missions_vtol.cpp`.
- Tested in `src/totala/sim/match-runtime/tests/order_rules_test.cpp` (ctest `match-order-rules`), on the ground for each order and both sides of the leash, and in the air.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `orders.guard-respects-stances`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `orders.guard-respects-stances: true` | On. |
| `orders.guard-respects-stances: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  orders.guard-respects-stances: true
```
<!-- END GENERATED: schema -->
