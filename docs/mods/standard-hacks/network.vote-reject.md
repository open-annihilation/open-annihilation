# Vote to Remove Players

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `network.vote-reject` |
| Games | Total Annihilation and Kingdoms |
| Area | Network (`network`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game, and the host's machine. |
| Parameters | 2 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

The host's dialog for dropping a player is replaced by a vote of every
machine. A player who stops answering, or one somebody asks to remove, is
removed when enough players vote yes. When the player has allies, one of
them must agree.

![A guest's machine stops answering. The original 3.1c host shows its own dialog, "Bravo will be rejected in 120 seconds" with Reject Now; the original game as patched by a mod asks "has timed out - vote to reject?" with YES and NO; this engine with the hack on writes "Vote Yes or Vote No in the console answers the vote" and "Timeout: reject Bravo (0 yes/0 no/1, 90s)"](images/network.vote-reject.png)

The vote opened about 30 seconds into the silence, as the original game
patched by a mod opens its own. The guest answered again 55 seconds into the silence,
before the vote passed, and stayed in the game.

![Kingdoms, a minute after a guest's game stopped answering. Left, Kingdoms 4.0BB: the host's window counts down from "bravo will be rejected in 20 seconds", then Bravo and their units are gone. Right, Open Annihilation with the hack on: "Timeout: reject bravo (0 yes/0 no/1, 90s)" shows, the host types .vote yes, and "bravo rejected" follows at once](images/network.vote-reject-kingdoms.gif)

*Kingdoms, a guest who has stopped answering. 4.0BB's host counts down and drops them; the hack asks for a vote, which the only other player answers here with `.vote yes`.*

## Configuration example

```yaml
hacks:
  network.vote-reject: true
```

```yaml
hacks:
  network.vote-reject:
    vote-timeout-s: 30    # a vote someone asks for closes after 30 s
    timeout-vote-s: 120   # a vote on a silent player stays open for 2 minutes
```

## Details

### Behaviour

Every machine keeps the same board of open votes, at most one per
player. Every machine counts the votes it hears, and every machine
removes the player itself once a vote passes. Times use the connection's
clock, which counts 1/30 s.

A vote opens in one of two ways:

- **Manual:** a player uses the team panel's remove-player control. The
  proposal goes to every machine and counts as the proposer's yes. The
  vote stays open for `vote-timeout-s`.
- **Timeout:** a player stops answering past the game's timeout. Every
  machine opens a vote of its own on that player; the host does not
  decide alone. The vote stays open for `timeout-vote-s`. A machine never
  votes in a timeout vote on its own player. Hearing from the player
  again cancels the vote.

Players answer with the console command `Vote yes` or `Vote no`. A no
withdraws an earlier yes, and a yes withdraws an earlier no. With n
players in the game (slots in use with a transport id), the yes votes
needed are:

| Vote | Yes votes needed |
| --- | --- |
| manual | `max(1, (2n + 2) / 3)`, rounded down |
| timeout | 2, or 1 when only one player takes part |

A vote passes with the yes votes it needs. When the target has allies
(players allied with them both ways), at least one of those yes votes
must come from an ally. A vote fails as soon as enough players have voted
no that the rest cannot reach the number needed. When time runs out
undecided, a timeout vote passes and a manual vote fails. After a failed
manual vote, the target cannot face a new vote for 90 seconds.

The private channel carries the votes as sub-id `0x2C`:

| Byte | Value |
| --- | --- |
| op | `1` propose, `2` yes, `3` no |
| payload +0 | u32 transport id of the target |
| payload +4 | u8 flag: `1` manual, `6` timeout |

The rest of the payload is zero.

### Baseline (3.1c)

When a player stops answering, the host gets a dialog and alone decides
whether to drop them: about 30 seconds into the silence it names the
player, counts down from 120 seconds and offers Reject Now. A player whose
silence runs past the countdown is dropped. Removing a player from the team panel removes them at once.

### Network games

Every machine runs the board and removes players itself. All machines
must agree on the hack and both windows, which are part of the profile
hash. 3.1c has no vote, and no value of the two parameters plays as its
dialog, so the hack has no `baseline` preset. Their defaults are the
windows of the original game as patched by a mod: 60 seconds for a vote a
player asks for and 90 seconds for a vote on a silent player.

### In Kingdoms

Without the hack a machine that hears nothing from a player for the game's
timeout shows a window that counts down, and removes them at its end. With it,
the same silence opens a vote, shown in the battle's messages. The votes needed,
the times and the 90 seconds after a failed vote are those above, with these
differences:

- only people vote and are counted, not computer players;
- `.reject <name>` typed as chat asks for a vote on a player, by their exact
  name, and `.vote yes` or `.vote no` votes on the open vote that ends first;
  none of these lines is sent as chat;
- the votes travel between machines that run this engine, beside the game's own
  records, and need no other hack.

A vote is only for a battle: in the room the host still puts a player out, and
while the battle loads a silent player is dropped as without the hack.

### Interactions

- In Total Annihilation, needs [network.chat-extension-channel](network.chat-extension-channel.md)
  with `framing: sub-id-dispatch`. With any other framing, the engine
  keeps 3.1c's drop dialog.

### Implementation notes

- The profile's `network.vote_reject` becomes `WireRules::vote_reject`,
  `vote_seconds` and `timeout_vote_seconds` in
  `src/totala/app/netgame/wire_rules_binding.cpp`.
- `src/netgame/vote-reject` holds the board, the count and the cooldown for both
  games. In Kingdoms `poll_votes` in `src/kingdoms/app/src/lan.cpp` opens and
  counts the votes, and `take_vote_line` in
  `src/kingdoms/app/src/runtime_shared_views.cpp` reads the typed lines.
- In `src/totala/netgame/match/src/net_match.cpp`:
  - `propose_vote` and the vote message handler send and receive votes;
  - the timeout check opens timeout votes;
  - `net_match_remove_player` turns a removal into a proposal;
  - `net_match_cast_vote` takes the local player's vote.
- The `Vote` console command is in
  `src/totala/netgame/console/src/console_commands.cpp`.
- Tests:
  - `netgame-vote-reject`, the third match of
    `src/kingdoms/app/tests/check_native_lan_failure.py`, and
    `test_votes_typed_between_steps` in `kingdoms-app-lan-control-data`
    (`src/kingdoms/app/tests/lan_control_test.cpp`).
  - `vote_tally_rules`, `votes_reject_on_every_machine`,
    `silence_opens_a_timeout_vote` and
    `timeout_vote_leaves_out_its_target` in `net-match`
    (`src/totala/netgame/match/tests/net_match_test.cpp`).
  - `every_rule_maps` and `rules_need_their_channel` in
    `netgame-wire-rules`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `network.vote-reject`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `network.vote-reject: true` | On, every parameter at its default. |
| `network.vote-reject: {vote-timeout-s: 60}` | On, the parameters named set and the rest at their defaults. |
| `network.vote-reject: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `vote-timeout-s` | `int` | s | `1` to `3600` | - | `60` | `60` | `fixed` | `sim` | - |
| `timeout-vote-s` | `int` | s | `1` to `3600` | - | `90` | `90` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

This hack has no presets.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### Every parameter at its default

```yaml
hacks:
  network.vote-reject:
    vote-timeout-s: 60
    timeout-vote-s: 90
```
<!-- END GENERATED: schema -->
