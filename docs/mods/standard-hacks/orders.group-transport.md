# Group Transport Orders

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `orders.group-transport` |
| Games | Total Annihilation |
| Area | Orders (`orders`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

With several transports selected, each Load click sends one of them, the nearest with room, and each Unload click empties one of them, the first that loaded. In 3.1c every selected transport flies to every unit you click and to every place you unload at.

![Two Atlases selected and two Load clicks, one on each of two Peewees, 3.1c on the left and Open Annihilation with the hack on the right. In 3.1c both Atlases go to the Peewee clicked last; with the hack each lifts one](images/orders.group-transport.gif)

*Two Atlases are selected, and each of two Peewees gets one Load click. Left: 3.1c, where both Atlases go for the last one clicked. Right: Open Annihilation with this hack.*

## Configuration example

```yaml
hacks:
  orders.group-transport: true
```

## Details

### Behaviour

The hack acts when two or more finished transports are selected. A click then gives one order to one of them:

- **Load** on a unit goes to the nearest transport that has room and may carry it. The next click goes to a transport that has had none yet. A unit already aboard a transport, already in the queue of a selected one or already clicked is not given out again.
- **Unload** on a place goes to the transport that picked its cargo up first. Transports that were loaded when the game was saved come after the others.
- A **Move** or **default order** click on a unit to load works like Load, as long as only transports are selected.

With Shift held:

- distances are measured from the end of each transport's queue;
- once every transport has had a click, the next click begins another round with those that have room or cargo left;
- Unload also goes to transports still on their way to their cargo, in the order you sent them.

Without Shift, a transport that has no pickup or unload of its own yet is preferred to one that has.

When no transport is left to give an order to, Load and Unload end by themselves, even with Shift still held. Any other order, or adding a transport to the selection, starts the sharing over.

Units that are not transports take no part in Load and Unload, as before. Where no selected transport can take the click, Load, Unload and Move show the plain cursor and the click does nothing.

### 3.1c baseline

A click gives its order to every selected unit that can carry it out. All selected transports go for the same unit, one gets it, and all of them unload at the same place.

### Network games

The player's own machine decides which transport takes a click, then sends an ordinary Load or Unload order. The hack is part of the profile hash, so every machine must run with the same setting. It does nothing for a player who only watches, or in a replay.

### Interactions

- [`transport.projected-capacity`](transport.projected-capacity.md) lets a full transport take a Load queued behind an Unload. Without it, a full transport takes no part in a queued Load.
- [`transport.single-pickup-claim`](transport.single-pickup-claim.md) settles two transports sent for the same unit by separate orders.

### Implementation notes

- The choice is made in the module `src/sim/transport-groups`, which knows no unit records. `Runtime::share_transport_order` in `src/totala/app/runtime_group_transport.cpp` describes the selected transports to it and gives the order; `Runtime::no_transport_takes` decides the plain cursor. Both read `MatchRules::orders.group_transport.enabled`.
- `Match::transport_orders` remembers the clicks and the order of the pickups. It is not simulation state and is not saved.
- Tested by `src/sim/transport-groups/tests/transport_groups_test.cpp` (ctest `sim-transport-groups`) for each preference, by `transports_are_described_for_a_shared_click` in `src/totala/sim/match-runtime/tests/transports_test.cpp` (ctest `match-transports`), and by a scene of `tools/check_native_hacks.py`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `orders.group-transport`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `orders.group-transport: true` | On. |
| `orders.group-transport: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  orders.group-transport: true
```
<!-- END GENERATED: schema -->
