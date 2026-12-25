# Take-Over Election

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `sharing.take-election` |
| Area | Sharing (`sharing`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

When a player drops out, an ally can type `.take` for the units they left. If two allies do so at nearly the same time, this gives all the units to one of them, the first to ask.

![Diagram: two allies claim a dropped player at ticks 1000 and 1003; at tick 1045 both machines name the first, who takes all the units](images/sharing.take-election.png)

## Configuration example

```yaml
hacks:
  recorder.ta-demo-recorder: true
  network.chat-extension-channel: true
  sharing.recorder-take-give: true
  # Wait 30 ticks, one second, for other claims.
  sharing.take-election: 30
```

## Details

### Behaviour

A `.take` or `.takecmd` typed when there is a player to take from is not sent as chat. It goes to the other machines as a claim, with the game tick it was made at. A name after the command picks the player; without one it is the first who can be taken from.

`settle-ticks` after the first claim, the earliest one wins, and on the same tick the player with the lowest player id does. The winner's machine then says `.take <name>` and takes the units as `sharing.recorder-take-give` does. The others who asked are told who is taking them.

- A claimant who has left by then is passed over.
- A `.take` said by any other player while the time runs ends the wait, so a player without this hack who takes at once still gets the units.
- If the silent player is heard from again before the time is up, nothing is taken.

It needs `sharing.recorder-take-give` and [network.chat-extension-channel](network.chat-extension-channel.md); without them it does nothing.

### 3.1c behaviour

3.1c has no such command. With `sharing.recorder-take-give` alone, a `.take` starts at once, and one that comes from another machine stops this one's.

### Network games

All machines must use the same setting; it is part of the profile hash.

### The claim

It is a 65-byte private chat record: `05 00 30`, the 16-bit word 0x41, the byte 1, the silent player's id, the claimant's game tick (32 bits each) and a byte that is 1 for `.takecmd`; the rest is zero. A tick more than 90 from the receiver's own counts as the receiver's.

### Implementation notes

- `claim_take`, `handle_take_claim` and `take_elections_step` in `src/totala/netgame/match/src/net_match.cpp`.
- Test: `net-match` (`the_earliest_claim_takes_a_silent_players_units`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `sharing.take-election`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `sharing.take-election: true` | On, every parameter at its default. |
| `sharing.take-election: {settle-ticks: 45}` | On, the parameters named set and the rest at their defaults. |
| `sharing.take-election: 45` | On, the shorthand: a bare value sets `settle-ticks`. |
| `sharing.take-election: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `settle-ticks` | `int` | ticks | `1` to `300` | - | `45` | `45` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

This hack has no presets.

### Shorthand

The hack has one parameter, so a bare value sets `settle-ticks`: `sharing.take-election: 45` is `sharing.take-election: {settle-ticks: 45}`.

### Every parameter at its default

```yaml
hacks:
  sharing.take-election:
    settle-ticks: 45
```
<!-- END GENERATED: schema -->
