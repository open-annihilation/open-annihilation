# Player Mute

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.player-mute` |
| Games | Total Annihilation and Kingdoms |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A player's chat, pings or whiteboard drawings can be hidden with a chat line. Only the player who types it is affected, and nobody is told.

![The line .mute Core: sent as chat when off; on, the game answers that Core's chat, pings and drawings are hidden](images/ui.player-mute.gif)

![Kingdoms: the line .mute and a computer player's name, typed in both games. The original sends it as chat; Open Annihilation answers with the player's name and what is hidden: chat, pings and drawings.](images/ui.player-mute-kingdoms.png)

*Kingdoms: the same line in Kingdoms 4.0BB (left), which sends it as chat, and in Open Annihilation with the hack on (right).*

## Configuration example

```yaml
hacks:
  ui.player-mute: true
```

## Details

### Behaviour

These lines, typed as chat, are carried out here and not sent:

| Line | What it does |
| --- | --- |
| `.mute <name>` | hides the player's chat, pings and drawings |
| `.mute chat <name>` | hides the player's chat |
| `.mute ping <name>` | hides the player's pings (`pings` works too) |
| `.mute draw <name>` | hides the player's drawings (`drawings` works too) |
| `.mute` | lists who is muted |
| `.unmute <name>` | shows everything of the player again |
| `.unmute` or `.unmute all` | shows everyone's again |

A name is matched without regard to case: whole first, and otherwise as the start of one player's name. Commands in a muted player's chat, such as `.give`, still work.

Kingdoms has no pings, so `.mute` hides a player's chat and drawings there.

### 3.1c behaviour

3.1c sends such a line as chat.

### Kingdoms behaviour

Kingdoms sends such a line as chat too.

### Network games

This changes only what this machine shows. Players of one game may differ in it.

### Implementation notes

- `run_mute_line` in `src/ui/player-mutes/src/player_mutes.cpp` reads the lines, for both games. `Runtime::message_muted` and `Runtime::receive_whiteboard_batch` leave the muted things out.
- In Kingdoms `take_mute_line` in `src/kingdoms/app/src/runtime_console.cpp` answers a line, and the match's chat hook and `src/kingdoms/app/src/runtime_shared_views.cpp` leave the muted things out.
- Tests: `ui-player-mutes`, and `native-player-mute` and `native-kingdoms-view-hacks-mute`, which type the lines in a match.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.player-mute`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.player-mute: true` | On. |
| `ui.player-mute: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ui.player-mute: true
```
<!-- END GENERATED: schema -->
