# Commander Start State

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `network.commander-start-state` |
| Area | Network (`network`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

As a network game begins, each machine sends the whole state of its players' commanders, and the other machines bring their copies to it: the place, the facing, the health and the finished build. Nobody sees a commander half built or standing in the wrong place at the start.

![Diagram: at tick 1 each machine sends its commander's place, facing, health and flags, and the other brings its copy to them](images/network.commander-start-state.png)

## Configuration example

```yaml
hacks:
  network.chat-extension-channel: true
  network.commander-start-state: true
```

## Details

### Behaviour

**Sending.** From tick 1, while the game's tick is below the unit limit, a machine broadcasts one state for each local player, human or computer, whose first unit is a live commander that nothing carries. Each player's state goes out once. Watchers and rejected players send nothing.

A commander is a unit type that a side names as its commander, or one with both `showplayername` and `hidedamage`.

**The message.** The state travels as a 65-byte chat record on the chat extension channel, which 3.1c shows as nothing. Numbers are little-endian.

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 3 | `05 00 43`: chat, NUL, sub-id |
| 3 | 2 | `41 01`: tag and version |
| 5 | 1 | the owner's player slot, 0 to 9 |
| 6 | 2 | the commander's unit index |
| 8 | 2 | its type index |
| 10 | 2 | its health |
| 12 | 4 | its build left, a float from 1 (unbuilt) to 0 (finished) |
| 16 | 1 | its state flags (on, cloaked and so on) |
| 17 | 1 | its two occupancy bits |
| 18 | 1 | bit 0: the owner placed it by hand; bit 1: the speed word is set |
| 19 | 1 | 0 |
| 20 | 12 | x, y and z, 16.16 fixed point |
| 32 | 6 | bank, heading and pitch |
| 38 | 4 | the speed word |
| 42 | 4 | the owner's tick |
| 46 | 19 | 0 |

**Receiving.** While the game's tick is below the unit limit, a receiver takes a state from a remote, non-watching player when it names that player's slot, first unit and a commander type, and a place on the map. If the slot is still empty the commander is created first; a slot holding another type is left alone.

- The state flags always apply, and a commander the owner has finished becomes finished.
- Health, build, position, angles and speed apply too, unless the owner's unit states received here are more than 2 ticks newer than the state. A commander its owner placed by hand always moves.
- A create record that then arrives for a commander already standing finished is dropped, so the commander is not replaced.

### 3.1c behaviour

3.1c sends no such state. Each machine places a remote commander from its own unit records.

### Network games

Every machine sends for its own players and applies the states of the others, so all machines must use the same setting; it is part of the profile hash. The hack needs [network.chat-extension-channel](network.chat-extension-channel.md) with `framing: sub-id-dispatch`; without it, it does nothing.

### Interactions

- [network.commander-start-sync](network.commander-start-sync.md) is an earlier form that corrects x and z alone, at a set tick. A profile uses the one its original uses.
- [setup.commander-warp](setup.commander-warp.md) lets players place their commanders before the game runs; the states sent then say so.

### Implementation notes

- The record is `CommanderState` in `src/totala/netgame/include/oa/netgame/private_channel.hpp`.
- `send_commander_state` and `apply_commander_state` in `src/totala/netgame/match/src/net_match.cpp` send and take it, and `replication_apply_commander_state` in `src/totala/netgame/replication/replication.cpp` applies it.
- The profile's setting becomes `WireRules::commander_state` in `src/totala/app/netgame/wire_rules_binding.cpp`.
- Tests: `net-wire-rules` (`commander_state_record`), `net-match` (`commander_start_state_places_the_commander`) and `netgame-wire-rules` (`every_rule_maps`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `network.commander-start-state`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `network.commander-start-state: true` | On. |
| `network.commander-start-state: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  network.commander-start-state: true
```
<!-- END GENERATED: schema -->
