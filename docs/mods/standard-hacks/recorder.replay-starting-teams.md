# Replay Starting Teams

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `recorder.replay-starting-teams` |
| Games | Total Annihilation |
| Area | Recorder (`recorder`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Watching a recording of a team game, players who chose the same team in the battle room are allies from the first moment, as they were when it was played.

![A replay of a team game watched as Anna, the pointer on the commander of Anna's ally Ben: on the left, Open Annihilation with the hack off, which plays 3.1c's rule, the status bar shows only Ben's name; on the right Ben counts as an ally and the status bar shows the commander's health, that it is ready and its income.](images/recorder.replay-starting-teams.png)

*The same recording seen as Anna, who chose the same team as Ben. Only with the hack are the two allies, so with [ui.allied-unit-display](ui.allied-unit-display.md) also on Ben's commander shows its health and work. 3.1c itself plays no recordings.*

## Configuration example

```yaml
hacks:
  recorder.ta-demo-recorder: true
  recorder.replay-starting-teams: true
```

## Details

### Behaviour

A recording keeps each player's setup block and, after it, the team that player chose. Two players with the same team, 0 to 4, are allied both ways when the replay starts. A player with no team, or one whose recording has no team, starts allied with nobody. This holds for all ten players of a full game, whichever form of [recorder.ten-player-replay](recorder.ten-player-replay.md) is on.

Alliances the players made or broke during the game are in the recording and follow as it plays.

### 3.1c behaviour

3.1c allies the players of one team as a game starts and records nothing of it, so a replay shows them as strangers until one of them changes an alliance.

### Network games

It changes only how this machine plays a recording back.

### Implementation notes

- `demo_load` reads the team into `RecordedPlayer::team`, and `demo_bind_players` allies the players when `DemoPlayback::starting_teams` is set (`src/totala/session/demo/src/demo_playback.cpp`). `src/totala/app/netgame/runtime_demo.cpp` sets it from the profile.
- Tests: `demo-playback` (`players_of_one_starting_team_are_allies`, `replay_starts_with_its_teams_allied`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `recorder.replay-starting-teams`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `recorder.replay-starting-teams: true` | On. |
| `recorder.replay-starting-teams: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  recorder.replay-starting-teams: true
```
<!-- END GENERATED: schema -->
