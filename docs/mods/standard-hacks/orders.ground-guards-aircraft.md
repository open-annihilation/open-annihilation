# Ground Units Guard Aircraft

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `orders.ground-guards-aircraft` |
| Area | Orders (`orders`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Ground units can be told to guard an aircraft. They follow it, and builders help with what it builds or repairs. Clicking on an aircraft with a move no longer turns into a guard order.

![A ground builder told to guard a construction aircraft: off, it stands still; on, it follows and helps build](images/orders.ground-guards-aircraft.gif)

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

### Network games

All machines must use the same setting; it is part of the profile hash.

### Implementation notes

- `moves_to_aircraft` in `src/totala/sim/gameplay-input/src/order_cursor.cpp` and `GroundMissions::follow` in `src/totala/sim/match-runtime/src/tick_missions_attack.cpp`.
- Tests: `gameplay-input` (`ground_units_and_aircraft`) and `match-mod-rules` (`ground_units_guard_aircraft`).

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
