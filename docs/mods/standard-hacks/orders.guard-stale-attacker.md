# Guards Forget Dead Attackers

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `orders.guard-stale-attacker` |
| Games | Total Annihilation |
| Area | Orders (`orders`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Guards forget an attacker once it dies. In 3.1c they remember only its place among the units, so when something new is built in that place they may set off after it.

![Three Flashes guard a Construction Kbot, 3.1c on the left and Open Annihilation with the hack on the right. Once the attackers are dead, the 3.1c guards drive off and shoot an enemy Construction Kbot that has done nothing; with the hack they go back to the unit they guard](images/orders.guard-stale-attacker.gif)

*An A.K. that hit the guarded builder is dead, and a new enemy Construction Kbot stands in its place in the unit list. Left: 3.1c, where the guards hunt it down. Right: Open Annihilation with this hack, where they come back.*

## Configuration example

```yaml
hacks:
  orders.guard-stale-attacker: true
```

## Details

### Behaviour

Each unit remembers the last unit that hit it, and a guard goes after the one its guarded unit remembers. With this hack on:

- When a unit dies, after its explosion and wreck, every unit that remembers it forgets it. Which player attacked stays remembered.
- A shot that lands after its shooter has died hurts as before, and the shooter is not remembered.
- A guard answers only an attacker that is alive. If the one remembered is not, it is forgotten and the notice of its attack is dropped, and the guard goes on to repair, help or follow.

Because the memory is cleared, a unit that dies later is not counted as killed by a unit that died before it.

### 3.1c baseline

A unit remembers its attacker by its place in the unit list. The place keeps its number when the attacker dies, and the next unit made there takes it over. A guard then attacks that unit although it did nothing.

### Network games

Each machine clears its own memory as units die, so every machine must run the hack.

### Implementation notes

- `Match::forget_attacker` in `src/totala/sim/match-runtime/src/tick_damage.cpp` and `TickHost::guard_attacker_counts` in `tick_host_guard.cpp`.
- Tested in `src/totala/sim/match-runtime/tests/order_rules_test.cpp` (ctest `match-order-rules`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `orders.guard-stale-attacker`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `orders.guard-stale-attacker: true` | On. |
| `orders.guard-stale-attacker: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  orders.guard-stale-attacker: true
```
<!-- END GENERATED: schema -->
