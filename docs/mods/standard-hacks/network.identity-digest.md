# Unit Identity Digest

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `network.identity-digest` |
| Games | Total Annihilation |
| Area | Network (`network`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Every five seconds of a network game, each player's machine sends a short digest of which units that player has. The other machines compare it with the units they show for that player, and write a line to the log when the two differ. Players see nothing, and the game goes on unchanged: the digest is there to find out when, and for whom, two machines began to play different games.

![Two screens of one game at the same time and Ben's log below them: on Anna's screen a finished Solar Collector stands beside Anna's commander, on Ben's there is none. With the hack off Ben's log has no line about it; with it on, one line says that player 2 has other units there than here at tick 450, 2 units against 1, and another at tick 900 that it lasts.](images/network.identity-digest.png)

*Anna's machine was made to withhold its unit records, so Ben never sees the Solar Collector. Nothing on either screen says so; with the hack Ben's log does, and says since when.*

## Configuration example

```yaml
hacks:
  network.chat-extension-channel: true
  network.identity-digest: true
```

## Details

### Behaviour

**Digesting.** Once a tick that 150 divides has run, a machine digests the units of all ten players and keeps its last four sets. A digest covers every slot of the player's block that holds a unit, in slot order, whether the unit is finished or not. It is a 32-bit FNV-1a, begun at `0x811c9dc5`, over four bytes for each unit: the type index, then the unit index, each little-endian. A player with no units has the starting value and a count of 0.

**Sending.** A machine broadcasts the digest of its own human player at the tick after the one it was taken at, and 3 ticks later for each player slot before its own, so the players' digests do not all go out at once. Watchers and rejected players send nothing. Nobody sends a computer player's.

**The message.** The digest travels as a 65-byte chat record on the chat extension channel, which 3.1c shows as nothing. Numbers are little-endian.

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 3 | `05 00 31`: chat, NUL, sub-id |
| 3 | 2 | `41 01`: tag and version |
| 5 | 1 | the player's slot on its own machine, 0 to 9 |
| 6 | 2 | how many units the digest covers |
| 8 | 4 | the digest |
| 12 | 4 | the tick it was taken at |
| 16 | 49 | 0 |

**Receiving.** A receiver compares a digest with the one it took itself of the sender's units at the same tick. The slot the digest names is not compared, since each machine orders the players for itself. A digest of a tick it no longer has is ignored.

- The first that differs is logged. A unit whose record is still on its way explains one such line.
- The third in a row is logged once more as one that lasts.
- One that agrees starts the count again.

### 3.1c behaviour

3.1c sends no digest and does not notice when two machines show different units.

### Network games

All machines must use the same setting; it is part of the profile hash, though it changes no unit. The hack needs [network.chat-extension-channel](network.chat-extension-channel.md) with `framing: sub-id-dispatch`; without it, it does nothing.

### Interactions

- [network.vercheck](network.vercheck.md) compares the players' game data once; this compares what became of it as the game runs.

### Implementation notes

- The record is `IdentityDigest` in `src/totala/netgame/include/oa/netgame/private_channel.hpp`.
- The digests and the comparison are in `src/totala/netgame/match/src/identity_audit.cpp`; `identity_step` and `handle_identity_digest` in `src/totala/netgame/match/src/net_match.cpp` send and take them, and `NetMatchHooks::identity_differs` hears of a difference.
- The profile's setting becomes `WireRules::identity_digest` in `src/totala/app/netgame/wire_rules_binding.cpp`.
- Tests: `net-wire-rules` (`identity_digest_record`), `net-match` (`identity_digests_are_compared`), `netgame-wire-rules` (`every_rule_maps`) and `native-net-unit-checks`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `network.identity-digest`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `network.identity-digest: true` | On. |
| `network.identity-digest: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  network.identity-digest: true
```
<!-- END GENERATED: schema -->
