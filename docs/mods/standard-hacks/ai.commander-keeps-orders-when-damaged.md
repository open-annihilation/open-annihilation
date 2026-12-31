# Commander Keeps Orders When Hit

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ai.commander-keeps-orders-when-damaged` |
| Games | Total Annihilation and Kingdoms |
| Area | AI (`ai`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A computer player's commander keeps its orders when it is hit. In 3.1c, damage to it clears all its orders and stops it taking build jobs for a short while.

![Chart, measured in a match with an enemy Light Laser Tower beside the computer player's commander: off, the commander loses its orders at every hit, stands still under fire and is destroyed at 32 seconds; on, its build order takes it into range and it destroys the tower at 10 seconds, at about 85% health](images/ai.commander-keeps-orders-when-damaged.png)

The hold starts again at every hit, so in 3.1c a commander under steady fire from something it cannot reach takes no build job until the fire stops.

![Kingdoms: Lokken, a computer player's monarch, builds a Cabal and is shot at by two Archers. Left, hack off: it walks away to fight them and the unfinished Cabal is lost. Right, on: it keeps building](images/ai.commander-keeps-orders-when-damaged-kingdoms.gif)

*Kingdoms, a computer player's monarch at work on a Cabal when two Archers shoot at it. With the hack off, as in 4.0BB, it goes after them and the Cabal falls apart; with it on the building goes on.*

## Configuration example

```yaml
hacks:
  ai.commander-keeps-orders-when-damaged: true
```

## Details

### Behaviour

In 3.1c, when a unit takes damage and its type has the capture ability (`CanCapture`, which the computer player treats as its commander) and its owner is a computer player, the game:

1. draws a number from 0 to 299 from the simulation's random stream;
2. holds that player's commander from build jobs until the current tick plus 30 plus the draw;
3. clears the damaged unit's order queue.

With the hack on, none of this happens, the random draw included. The random stream therefore advances differently from 3.1c from the first such hit on.

The rest of the reaction to damage runs as in 3.1c: weapons still turn on the attacker, and the attack notice still sounds. Units owned by human players were never affected, and still are not.

### Baseline (3.1c)

As in the list above. Leaving the hack out, or writing `false`, keeps it.

### Network play

The damage reaction runs on the machine that owns the damaged unit, which for a computer player is the machine that hosts it. Every machine must load the same setting: the hack is part of the profile hash the machines compare, and it changes the simulation's random draws.

### Interactions

- [ai.builder-withhold-threshold](ai.builder-withhold-threshold.md): the build hold this hack removes is one of the two reasons a commander takes no build job.

### Implementation notes

- The rules record is `AiCommanderKeepsOrdersWhenDamaged` (`rules.ai.commander_keeps_orders_when_damaged.enabled`) in `src/data/match-rules/include/oa/data/match_rules/records.inc`.
- `retaliate` in `src/totala/sim/weapon-execution/src/retaliation.cpp` skips the computer player's alert, and its draw, when the hack is on.
- With the hack off, the damage alert in `src/totala/sim/match-runtime/src/tick_damage.cpp` calls `hold_capturer_builds` (`src/totala/sim/match-runtime/src/computer_host.cpp`) and clears the unit's orders.
- Tests: ctest `weapon-retaliation` (`commander_keeps_orders`) and `match-computer-build` (`computer_rules_through_the_match`).

### Kingdoms

In 4.0BB a computer player's monarch that is hit may drop everything it was told to do, to answer the
attack or to get away. With the hack on it goes on building or walking, and none of the random
numbers of that choice are drawn. Its weapons still return fire.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ai.commander-keeps-orders-when-damaged`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ai.commander-keeps-orders-when-damaged: true` | On. |
| `ai.commander-keeps-orders-when-damaged: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ai.commander-keeps-orders-when-damaged: true
```
<!-- END GENERATED: schema -->
