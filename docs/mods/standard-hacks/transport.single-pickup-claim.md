# Single Pickup Claim

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `transport.single-pickup-claim` |
| Games | Total Annihilation |
| Area | Transports (`transport`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

When several transports are sent for the same unit, the first to lift it keeps it. An air transport gives up as soon as another transport has its unit, and every transport already on its way to that unit is told at once.

![Two Atlases sent for the same Peewee, 3.1c on the left and Open Annihilation with the hack on the right. In 3.1c the second one flies on to the first and hangs over it; with the hack it gives up and lands where it is](images/transport.single-pickup-claim.gif)

*Two Atlases are sent for one Peewee. Left: 3.1c, where the second still comes for it. Right: Open Annihilation with this hack.*

## Configuration example

```yaml
hacks:
  transport.single-pickup-claim: true
```

## Details

### Behaviour

Two things change:

- An air transport's pickup order checks at each step whether its unit is already carried. If it is, the order ends without a failure message. An air transport that was just about to attach the unit first closes its claw again, by running its script's `EndTransport`. The transport that has the unit finishes its own order as before.
- When a unit is attached to a transport, the pickup orders of the other transports for it are told that they lost their target, and end on their next step. Only orders being carried out hear it: a pickup queued behind another order stays in the queue and ends when its turn comes. A ground transport told this way says that its transport mission failed.

### 3.1c baseline

An air transport does not look at whether its unit is already carried. It flies on to the unit under the other transport, hangs over it, and can take it off the transport that has it.

### Network games

The machine that owns the transport applies the rule. The hack is part of the profile hash, so every machine must run with the same setting. The attach that wakes the other orders is applied on every machine, and each machine wakes the orders of the units it owns.

### Interactions

- [`transport.projected-capacity`](transport.projected-capacity.md) covers a transport that is full; this hack covers a unit that is gone. Neither needs the other.

### Implementation notes

- The check at each step is in `VtolMissions::pickup` in `src/totala/sim/match-runtime/src/tick_missions_vtol.cpp`; the wake is `CarryAccess::wake_rival_pickups` in `src/totala/sim/match-runtime/src/tick.cpp`. Both read `MatchRules::transport.single_pickup_claim.enabled`.
- Tested by `second_air_transport_gives_up_a_taken_unit` and `ground_transport_hears_that_its_unit_is_taken` in `src/totala/sim/match-runtime/tests/transports_test.cpp` (ctest `match-transports`), with the hack on and off.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `transport.single-pickup-claim`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `transport.single-pickup-claim: true` | On. |
| `transport.single-pickup-claim: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  transport.single-pickup-claim: true
```
<!-- END GENERATED: schema -->
