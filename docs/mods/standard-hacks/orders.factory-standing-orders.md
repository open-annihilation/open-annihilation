# Factory Standing Orders

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `orders.factory-standing-orders` |
| Games | Total Annihilation |
| Area | Orders (`orders`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A factory hands its fire and move orders to every unit it builds. With this hack, a factory that changes hands starts with the orders in its own file, so what it builds for its new owner is ready to fight. In 3.1c such a factory starts on Hold Fire and Hold Position, and so does everything that leaves it.

![A captured Kbot Lab and the Storm it built, selected. Off, its buttons read Hold Fire and Hold Position. On, they read Fire at Will and Maneuver.](images/orders.factory-standing-orders.png)

*The same Storm, built by a Kbot Lab the commander has just captured.*

## Configuration example

```yaml
hacks:
  orders.factory-standing-orders: true
```

## Details

### Behaviour

- A captured factory starts with the `StandingFireOrder` and `StandingMoveOrder` of its own unit file. For the game's own factories these are Fire at Will and Maneuver.
- The same holds for a factory given to another player, unless [sharing.keep-unit-states](sharing.keep-unit-states.md) is on: then it keeps the orders its giver had set.
- The new owner can change the orders with the Orders page's buttons, as on any factory.
- Every other captured or given unit still starts on Hold Fire and Hold Position. So does a factory while the hack is off.
- A factory is any building that builds.

### 3.1c behaviour

Some of this is how 3.1c already plays, with the hack on or off:

- A factory the player builds starts with the orders in its own file.
- A unit takes the factory's fire and move orders when its construction starts, and again when it leaves the factory, so an order changed in between still reaches it. The units a factory has already sent out keep theirs.
- This goes for every unit of the queue, and so for those [Factory Repeat](orders.factory-repeat.md) adds.

A factory that is captured or given away loses both orders, which reads as Hold Fire and Hold Position, and hands that on.

### Computer players

A computer player sets the orders of its own units itself, whatever the factory says.

### Network games

All machines must use the same setting; it is part of the profile hash. The machine of the new owner sets the factory's orders and builds its units. No new packet and nothing new in a saved game: the orders are in each unit's record, as they always were.

### Implementation notes

- `Match::hand_over` in `src/totala/sim/match-runtime/src/tick_damage.cpp` leaves a factory the orders it is created with. `building_build` and `get_built` in `tick_missions_command.cpp` hand a factory's orders on, in every game.
- Tests: `match-missions-orders` (`factory_standing_orders_after_a_capture`, `factory_move_hands_off`), `native-hacks` and `native-scenery-cover` (a lab captured between two machines).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `orders.factory-standing-orders`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `orders.factory-standing-orders: true` | On. |
| `orders.factory-standing-orders: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  orders.factory-standing-orders: true
```
<!-- END GENERATED: schema -->
