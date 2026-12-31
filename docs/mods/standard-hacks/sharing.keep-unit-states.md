# Shared Units Keep Their Settings

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `sharing.keep-unit-states` |
| Games | Total Annihilation |
| Area | Sharing (`sharing`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A unit given to an ally arrives with the settings it had: its fire and move orders, whether it is switched on and whether it is cloaked. A radar tower stays on, a cloaked spy stays hidden and a unit on Hold Fire keeps holding its fire.

![A light laser tower just given to Ben by Anna, selected on Ben's screen: on the left, Total Annihilation 3.1c, its order button reads HOLD FIRE; on the right, Open Annihilation, it reads FIRE AT WILL, as it did for Anna.](images/sharing.keep-unit-states.png)

*The tower fired at will when Anna gave it away. 3.1c hands it over on Hold Fire; with the hack it still fires at will.*

## Configuration example

```yaml
hacks:
  sharing.keep-unit-states: true
```

## Details

### Behaviour

A gift, from the share panel or from structures held back by [sharing.structure-gift-rate-limit](sharing.structure-gift-rate-limit.md), carries four settings over:

- the standing move order (Hold, Maneuver or Roam);
- the standing fire order (Hold Fire, Return Fire or Fire at Will);
- the cloak order;
- the unit's on/off and cloak state.

They are the settings at the moment the unit goes across, so a structure that waits for the rate limit takes those it has when the wait ends. Switching on and cloaking happen as they would by an order, with their scripts and sounds.

A captured unit still loses its orders, as does one taken over from a player who left ([sharing.recorder-take-give](sharing.recorder-take-give.md)). The unit's order queue, a factory's build queue, its group and its experience do not go with it. Health, facing and stockpiled rounds do, as always.

### 3.1c behaviour

The new owner's unit starts without a move or fire order, which reads as Hold and Hold Fire. It takes the on/off and cloak state that the receiver's machine last knew, and no cloak order.

### Network games

All machines should use the same setting; it is part of the profile hash. The settings travel inside the ordinary unit transfer record, in the half of its health number that 3.1c does not read, so the record is no longer and a machine without the hack reads the health it always did.

| Bits of the health's high half | Hold |
| --- | --- |
| 0-1 | Move order |
| 2-3 | Fire order |
| 4 | Cloak order |
| 5-12 | On/off and cloak state |
| 13-15 | 5, which marks the settings |

A record without the mark, or with an order no player can give, is read as 3.1c reads it.

### Implementation notes

- `Match::hand_over` in `src/totala/sim/match-runtime/src/tick_damage.cpp`; `UnitSettings` in `src/totala/sim/unit-activation`; `unit_settings_word` and `transferred_settings` in `src/totala/netgame/match/src/sim_records.cpp`.
- Tests: `match-shared-events` (`gift_keeps_settings`) and `net-sim-records` (`unit_transfer_settings`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `sharing.keep-unit-states`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `sharing.keep-unit-states: true` | On. |
| `sharing.keep-unit-states: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  sharing.keep-unit-states: true
```
<!-- END GENERATED: schema -->
