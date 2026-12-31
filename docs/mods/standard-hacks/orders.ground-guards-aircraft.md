# Ground Units Guard Aircraft

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `orders.ground-guards-aircraft` |
| Games | Total Annihilation and Kingdoms |
| Area | Orders (`orders`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Ground units can be told to guard an aircraft. They follow it, and builders help with what it builds or repairs. Clicking on an aircraft with a move no longer turns into a guard order. In Kingdoms the same goes for units that fly, such as dragons and flying builders.

![A ground builder told to guard a construction aircraft: off, it stands still; on, it follows and helps build](images/orders.ground-guards-aircraft.gif)

![Kingdoms, a swordsman told to guard a flying builder. In 4.0BB the pointer refuses the order and the swordsman stays when the builder flies off. In Open Annihilation the swordsman walks after it.](images/orders.ground-guards-aircraft-kingdoms.gif)

*In Kingdoms, a swordsman told to guard a flying builder, which then flies off. Left: 4.0BB refuses the order, and the swordsman stays. Right: with the hack on, the swordsman follows.*

## Configuration example

```yaml
hacks:
  orders.ground-guards-aircraft: true
```

## Details

### Behaviour

- **Guard command:** it shows the guard cursor over an allied aircraft for ground units too, and the order holds.
- **Following:** the unit keeps by the aircraft as it would by a ground unit.
- **Helping:** when a guarding ground builder's aircraft is building, or helping to build, the ground unit helps build the same unit; when the aircraft repairs a unit, the ground unit repairs it too. It takes part in nothing else the aircraft does.
- **Moves:** a Move command, or a right click in the right-click interface, on an allied aircraft moves a ground unit to that place instead of guarding the aircraft.

### 3.1c behaviour

The Guard command shows no cursor over an aircraft for a ground unit. A move onto an allied aircraft gives a guard order, which ends at once, so the unit does nothing.

### Kingdoms behaviour

Kingdoms 4.0BB refuses the Guard command over a flyer for a unit on the ground, and a move onto a friendly flyer gives a guard order that ends at once. With the hack on both work as described above.

### Network games

All machines must use the same setting; it is part of the profile hash.

### Implementation notes

- `moves_to_aircraft` in `src/totala/sim/gameplay-input/src/order_cursor.cpp` and `GroundMissions::follow` in `src/totala/sim/match-runtime/src/tick_missions_attack.cpp`.
- Kingdoms: `moves_to_flyer` in `src/kingdoms/sim/orders/src/order_choice.cpp`, the same test for the pointer in `order_commands.cpp`, and the order `Follow_Ground`, `sim_order_move_seek_pickup` in `reclaim_orders.cpp`.
- Tests: `gameplay-input` (`ground_units_and_aircraft`) and `match-mod-rules` (`ground_units_guard_aircraft`). For Kingdoms, `check_moves_to_flyers` in `src/kingdoms/sim/orders/tests/order_choice_test.cpp` and `test_guarding_a_flyer` in `src/kingdoms/app/tests/order_hacks_test.cpp`. `native-kingdoms-hack-battles` plays it in Kingdoms, off and on.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `orders.ground-guards-aircraft`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `orders.ground-guards-aircraft: true` | On. |
| `orders.ground-guards-aircraft: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  orders.ground-guards-aircraft: true
```
<!-- END GENERATED: schema -->
