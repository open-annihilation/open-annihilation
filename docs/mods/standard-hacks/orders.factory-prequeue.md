# Factory Prequeue

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `orders.factory-prequeue` |
| Area | Orders (`orders`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A factory can be selected and given its first orders while it is still being built. It starts on them as soon as it is finished.

![A factory under construction: off, a click does not select it; on, its build page opens and a unit is queued](images/orders.factory-prequeue.gif)

## Configuration example

```yaml
hacks:
  orders.factory-prequeue: true
```

## Details

### Behaviour

A click on the player's own factory selects it while it is under construction. Its build pages open, units can be queued, and move and patrol orders set where its units go. It carries out none of it before it is finished, and Stop clears the orders without stopping its construction.

- A factory here is a building that builds units.
- With a builder selected, a click on the factory tells the builder to help with it, as in 3.1c. Clear the selection first.
- Only a click selects one. A box, a squad key and the other ways of selecting pass it over, as they do any unfinished unit.
- Orders given to a factory that dies unfinished are gone with it.

### 3.1c behaviour

A unit under construction cannot be selected.

### Network games

All machines must use the same setting; it is part of the profile hash.

### Implementation notes

- `unit_selectable` and `unfinished_factory` in `src/totala/sim/simulation-state/src/simulation.cpp`. The construction itself is an order that stays at the head of the unit's queue, so the others wait behind it.
- Test: `match-mod-rules` (`factories_take_orders_early`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `orders.factory-prequeue`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `orders.factory-prequeue: true` | On. |
| `orders.factory-prequeue: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  orders.factory-prequeue: true
```
<!-- END GENERATED: schema -->
