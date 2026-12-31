# Computer Players Reuse Slots

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ai.unit-limit-reuses-slots` |
| Games | Total Annihilation |
| Area | AI (`ai`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A computer player that has reached its unit limit builds again when its units die. Open Annihilation always does this, for every player, so the hack changes nothing: it stays part of the profile hash, for profiles that name it.

![Chart, measured in a match: a computer player at a unit limit of 20 loses ten units after 2 minutes, falls to 8 and is back at 20 after 7 minutes 38 seconds, with the hack off and on alike](images/ai.unit-limit-reuses-slots.png)

*Off and on give the same units in the same places. Both lines are Open Annihilation's.*

## Configuration example

```yaml
hacks:
  ai.unit-limit-reuses-slots: true
```

## Details

### Behaviour

Each player has as many places for units as the unit limit. When a unit dies its place is free, and the same player's next unit takes it. This holds for people and computer players, whichever place in the game they have, on or off.

With [`units.id-reuse-delay`](units.id-reuse-delay.md) and `round-robin` on, a place is given out again only after the delay, the one free the longest first. A player at the limit then waits that long.

### 3.1c baseline

3.1c gives a new unit the first free place of its player, so it reuses places as well. The hack exists for profiles that take places in turn, where a player other than the first could otherwise run out for good.

### Implementation notes

- `take_queued_slot` in `src/totala/sim/unit-spawn/src/spawn.cpp` keeps a queue of places for each player.
- Tested by `every_player_reuses_places_at_the_limit` in `src/totala/sim/match-runtime/tests/unit_rules_test.cpp` (ctest `match-unit-rules`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ai.unit-limit-reuses-slots`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ai.unit-limit-reuses-slots: true` | On. |
| `ai.unit-limit-reuses-slots: false` | Off, the same as leaving it out. Every player's new units take the places of dead ones either way. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ai.unit-limit-reuses-slots: true
```
<!-- END GENERATED: schema -->
