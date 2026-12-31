# Take-Over Election

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `sharing.take-election` |
| Games | Total Annihilation and Kingdoms |
| Area | Sharing (`sharing`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

When a player drops out, an ally can type `.take` for the units they left. If two allies do so at nearly the same time, this gives all the units to one of them, the first to ask.

![Diagram: two allies claim a dropped player at ticks 1000 and 1003; at tick 1045 both machines name the first, who takes all the units](images/sharing.take-election.png)

![Kingdoms, two allies type .take in the same moment for a silent player's tower; Alpha's screen above, Charlie's below. Left, hack off: both are told that they are taking Bravo's units, and each gets a tower. Right, hack on: Alpha takes them, and Charlie reads that another player is taking Bravo's units](images/sharing.take-election-kingdoms.png)

*Kingdoms, Alpha and Charlie ask at the same moment. Both sides are Open Annihilation with [Take and Give Commands](sharing.recorder-take-give.md) on, since 4.0BB has no such command. Without the election each machine hands itself the tower, so there are two of it; with it one player gets it.*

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

A `.take` or `.takecmd` is not sent as chat. It goes to the other machines as a claim, with the game tick it was made at.

**Naming the player.** Everything after the command is the name, with or without double quotes, in any case. The whole name works, and so does a start that only one player's name has. Without a name, the command takes the one player who can be taken from; when there are several it lists them.

**Who can be taken from.** A player who allies this one or typed `.give` for them, and who is gone: silent for 30 seconds, or already the subject of a vote on their silence ([network.vote-reject](network.vote-reject.md)). For anyone else a line on this machine alone says why not: the name is unknown or fits several players, the player is this one, does not play, is no ally, or is still connected.

**Deciding.** `settle-ticks` after the first claim, the earliest one wins, and on the same tick the player with the lowest player id does. The winner's machine then says `.take <name>` and takes the units as `sharing.recorder-take-give` does. The others who asked are told who is taking them.

- A claimant who has left by then is passed over.
- A `.take` said by any other player while the time runs ends the wait, so a player without this hack who takes at once still gets the units.
- If the silent player is heard from again before the time is up, each claimant withdraws its claim and nothing is taken.
- When the winner has taken the last unit it says so to the other machines.

It needs `sharing.recorder-take-give` and [network.chat-extension-channel](network.chat-extension-channel.md); without them it does nothing.

### 3.1c behaviour

3.1c has no such command. With `sharing.recorder-take-give` alone, a `.take` starts at once, and one that comes from another machine stops this one's.

### Network games

All machines must use the same setting; it is part of the profile hash.

### The messages

Each is a 65-byte private chat record: `05 00 30`, the 16-bit word 0x41, a byte that says which, the silent player's id, the sender's game tick (32 bits each) and a byte that is 1 for `.takecmd`; the rest is zero.

| Byte | Message |
| --- | --- |
| 1 | A claim. A tick more than 90 from the receiver's own counts as the receiver's. |
| 2 | The sender withdraws its claim. |
| 3 | The sender has taken the units. The record that removes the silent player goes out with it, so a receiver does nothing more. |

### Kingdoms

The claims are the `.take` lines themselves: Kingdoms has no private channel. A player who has read
another's `.take` cannot ask as well, so more than one claim stands only when they cross on their way.
When `settle-ticks` have gone by, the claimant with the lowest player id takes the units and the
others read who does. A name after the command picks the silent player, whole or by its start;
without one it is the first of them. A take cannot be withdrawn, but nothing is taken when the silent
player is heard from again before the time is up.

### Implementation notes

- `take_victim`, `claim_take`, `handle_take_claim` and `take_elections_step` in `src/totala/netgame/match/src/net_match.cpp`.
- `recorder_arguments_as_name` and `recorder_name_match` in `src/netgame/recorder-commands/src/recorder_commands.cpp` read the name.
- Tests: `net-recorder-commands` and `net-match` (`the_earliest_claim_takes_a_silent_players_units`).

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
