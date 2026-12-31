# Projected Transport Capacity

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `transport.projected-capacity` |
| Games | Total Annihilation |
| Area | Transports (`transport`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Loads queued with Shift count the room the transport will have when it gets to them, not the room it has now. You can queue a full round trip, load, unload and load again, without waiting for the hold to empty, and you can no longer queue more than fits.

![A Valkyrie carrying an A.K. gets an Unload and then a Load of a second A.K., both with Shift held, 3.1c on the left and Open Annihilation with the hack on the right. In 3.1c it sets the first one down and stays there; with the hack it flies on and lifts the second](images/transport.projected-capacity.gif)

*A Valkyrie has room for one. With Shift held it is told to set its A.K. down and then to fetch another. Left: 3.1c, which refuses the second click. Right: Open Annihilation with this hack.*

## Configuration example

```yaml
hacks:
  transport.projected-capacity: true
```

## Details

### Behaviour

With Shift held, a Load click counts the cargo the transport will hold at the end of its queue:

- it starts from the units aboard now;
- each queued pickup adds one, up to the capacity, unless its unit is already aboard;
- each queued unload takes one off, unless it has already set its unit down;
- a queued landing on a repair pad takes one off, because the transport hands its cargo to the pad.

The click is accepted when that count is below the transport's capacity. A Shift-click on a unit whose pickup is already queued still takes that order back, even when the queue is full. Without Shift the click replaces the queue, so only the cargo aboard counts, as in 3.1c.

A ground transport also checks its hold when it comes to a pickup: if it is full, the order ends without a failure message. Air transports already do this in 3.1c.

The unit's size, its type and whether it can be carried at all are checked as before.

### 3.1c baseline

The Load click counts only the cargo aboard at that moment. A full transport refuses every queued pickup, even behind an unload, and an empty one accepts any number. A ground transport then loads them all, past its capacity.

### Network games

The player's own machine decides whether a click gives an order. The machine that owns the transport refuses a pickup when the hold is full. The hack is part of the profile hash, so every machine must run with the same setting.

### Interactions

- [`orders.group-transport`](orders.group-transport.md) uses the same count to share out clicks among several transports.

### Implementation notes

- The count at the end of the queue is `Match::queued_cargo_count` in `src/totala/sim/match-runtime/src/tick_orders.cpp`. The order cursor in `src/totala/sim/gameplay-input/src/order_cursor.cpp` asks for it through its hooks while Shift is held.
- The refusal is in `GroundMissions::pickup` in `src/totala/sim/match-runtime/src/tick_missions_ground.cpp`. Both read `MatchRules::transport.projected_capacity.enabled`.
- Tested by `full_ground_transport_refuses_a_queued_pickup` and `queued_cargo_is_counted_to_the_end_of_the_queue` in `src/totala/sim/match-runtime/tests/transports_test.cpp` (ctest `match-transports`), and by `test_transport` in `src/totala/sim/gameplay-input/tests/order_cursor_test.cpp`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `transport.projected-capacity`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `transport.projected-capacity: true` | On. |
| `transport.projected-capacity: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  transport.projected-capacity: true
```
<!-- END GENERATED: schema -->
