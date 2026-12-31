# Remote Health Display

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.remote-health-sync` |
| Games | Total Annihilation |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

In a network game, other players' units show repairs and building progress as they happen. In 3.1c a repaired enemy or ally keeps its old health on your screen until its next full report comes round, which can take many seconds, and a building going up stands still in between.

![An ally's Solar Collector going up, seen on the other player's screen nine seconds into the same scene: on the left, Total Annihilation 3.1c, a few lines and a health bar one seventh full; on the right, Open Annihilation, the building half formed and its health bar more than half full.](images/ui.remote-health-sync.png)

*The same building at the same moment on the ally's screen. In these runs 3.1c's bar went from almost nothing to 15%, stood still for eight seconds and was then full; with the hack it moved more than thirty times.*

## Configuration example

```yaml
hacks:
  network.chat-extension-channel: true
  ui.remote-health-sync: true
```

## Details

### Behaviour

Each machine tells the players who see its units how those units' health changes and how far their building is. The other machines show it. The match itself does not change: a unit's own health and build progress stay as the game's records leave them.

**What is sent.** The local human player's machine looks its units over every 200 ms. A unit is due for a player when:

- its health changed, since that player was last told, by a hundredth of its most health or more, by anything once it is at full health, or by anything once 400 ms have passed without another change;
- it is unfinished and its whole percentage of building left differs from the one last told.

Damage that every machine hears of from another machine's record is left out. When a unit is finished, only the changes that were not building are told, because every machine adds what the building still owed. A unit out of a player's sight keeps its change until that player sees it. The game's own full record of a unit settles what was due for it.

At most one message goes out each 50 ms, to one player in turn, and to each player at most one each 200 ms. Watchers send and are sent nothing.

**The message.** It travels as a 65-byte chat record on the chat extension channel, which 3.1c shows as nothing. Numbers are little-endian.

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 3 | `05 00 41`: chat, NUL, sub-id |
| 3 | 1 | 65, the message's length |
| 4 | 1 | 13, the version |
| 5 | 1 | how many units it tells of, 1 to 5 |
| 6 | 4 | the owner's tick |
| 10 | 55 | five records of 11 bytes |

| Offset in a record | Size | Field |
| --- | --- | --- |
| 0 | 2 | the unit's index |
| 2 | 2 | its type index |
| 4 | 2 | its health change since the last one told, signed |
| 6 | 2 | its health |
| 8 | 2 | its building left, 65535 (unbuilt) to 0 (finished) |
| 10 | 1 | bit 0: finished |

**Receiving.** A record counts when the sender owns the unit, the type matches, the viewed player sees it and its health is no more than the type has. A record no newer than the unit's last full record is dropped.

- A unit not hit for 1000 ms (30 ticks in a replay) shows the owner's health.
- In a fight only the change told is added, because hits already on their way are counted here at once.
- When a unit's building ends, it shows its health plus what the building still owed.
- The unit's next full record ends the correction.

**What shows it.** The unit panel's health bar, the nanoframe (when it is further built than the record here says) and the damage smoke, which is left out while the health shown is 66 % or more. Only units the viewed player sees are corrected.

### 3.1c behaviour

3.1c shares hits as they land, and repairs not at all: a unit's health and building left reach the other machines only in its full record, one unit of each player a tick.

### Network games

Only display changes, so machines may differ: one without the hack sends nothing and ignores what it is sent. The hack needs [network.chat-extension-channel](network.chat-extension-channel.md) with `framing: sub-id-dispatch`; without it, it does nothing. In a game on one machine it does nothing. A replay shows the messages its recording holds.

### Interactions

- [sharing.take-current-health](sharing.take-current-health.md) works out a taken unit's health from the game's own records, not from these messages.

### Implementation notes

- The record is `RemoteHealthMessage` in `src/totala/netgame/include/oa/netgame/private_channel.hpp`.
- `RemoteHealth` in `src/totala/netgame/match/src/remote_health.cpp` keeps what each player was told and what is shown; `send_remote_health` and `apply_remote_health` in `net_match.cpp` carry it.
- The display reads it through `MultiplayerHooks::shown_health`, `shown_build_remaining` and `hides_damage_smoke`.
- Tests: `net-remote-health`, `net-match` (`remote_health_reaches_the_viewer`), `net-wire-rules` (`remote_health_record`), `netgame-wire-rules` (`every_rule_maps`) `model-render-model-draw` and `native-net-loopback-remote-health`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.remote-health-sync`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.remote-health-sync: true` | On. |
| `ui.remote-health-sync: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ui.remote-health-sync: true
```
<!-- END GENERATED: schema -->
