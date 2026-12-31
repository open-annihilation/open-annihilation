# Give Resource Commands

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `sharing.give-commands` |
| Games | Total Annihilation and Kingdoms |
| Area | Sharing (`sharing`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Chat commands send metal or energy to an ally by name, and the automatic sharing thresholds can be a
percentage of storage.

![Three lines typed as chat: off, nothing answers; on, the game says the ally has no free storage](images/sharing.give-commands.png)

![Kingdoms, Alpha types +givemana bravo 700 and then +givemana 1 700; Alpha's screen above, Bravo's below. Left, Kingdoms 4.0BB: Alpha's two lines are only repeated, and Bravo has 3486 mana. Right, Open Annihilation with the hack on: Alpha also reads "Gave 700 mana to bravo." twice, and Bravo has 4162](images/sharing.give-commands-kingdoms.png)

*Kingdoms, 700 mana by name and 700 by seat number. In 4.0BB only the line with the number gives anything and the giver is told nothing; with the hack both do, and the giver reads what went across.*

## Configuration example

```yaml
hacks:
  sharing.give-commands: true
```

## Details

### Commands

| Command | Does |
| --- | --- |
| `+give <player> <amount> metal` | Gives metal to an ally. |
| `+give <player> <amount> energy` | Gives energy to an ally. |
| `+givemetal <player> <amount>` | Gives metal to an ally. |
| `+giveenergy <player> <amount>` | Gives energy to an ally. |
| `+setsharemetal <n>%` | Shares metal above that part of storage. |
| `+setshareenergy <n>%` | Shares energy above that part of storage. |

### Behaviour

`<player>` is a whole name, a slot number from 0 to 9, or the start of one player's name, in that order. Case
does not matter and the name may hold spaces. `<amount>` is a whole number of at least 1. The gift is no more
than the giver has and no more than the ally has room for.

The command says what was given, or why nothing was: no such player, more than one, not an ally, nothing to
give or no room. Both players must be allied with each other.

`+setsharemetal` and `+setshareenergy` still take a plain amount. A percentage is worked out from the storage
the player has when the command is given.

In 3.1c `+give` takes a slot number only, says nothing, and neither `+givemetal`, `+giveenergy` nor a
percentage exists.

### Implementation notes

- `give_to_ally` and `set_share_threshold` in `src/totala/ui/console/src/commands.cpp`; `console_apply_rules` adds the
  commands.
- Tests: `ui-console` (`test_give_commands`).

### Kingdoms

The command is `+givemana <player> <amount>`. In 4.0BB it takes a slot number only and answers
nothing. With the hack on, the player is a whole name, a slot, or the start of a name that only one
player has; names may hold spaces. The amount is a whole number. Both players must be allied to each
other. The answer says how much was given, or why nothing was. How much room an ally on another
machine has is not known here: what does not fit comes back, as with any gift.

The commands for sharing thresholds are those of 4.0BB.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `sharing.give-commands`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `sharing.give-commands: true` | On. |
| `sharing.give-commands: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  sharing.give-commands: true
```
<!-- END GENERATED: schema -->
