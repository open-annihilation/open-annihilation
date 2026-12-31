# Outdated Recorder Notice

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `recorder.outdated-recorder-notice` |
| Games | Total Annihilation |
| Area | Recorder (`recorder`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Recorders before the current ones could report a cheat that nobody used. With this on, a player whose recorder does so is shown as having an outdated recorder that needs an update, not as a cheater.

![Anna's screen after Ben's old recorder sends its false report: on the left, Open Annihilation with the hack off, which plays 3.1c's rule, "Ben has cheats enabled"; on the right "Ben has an outdated recorder and needs to update it".](images/recorder.outdated-recorder-notice.png)

*The same report in both games: Ben's machine sends what an outdated recorder sends by mistake. Without the hack Ben reads as a cheater, with it as somebody who needs an update. 3.1c itself has no recorder.*

## Configuration example

```yaml
hacks:
  recorder.ta-demo-recorder: true
  recorder.outdated-recorder-notice: true
```

## Details

### Behaviour

Recorders tell each other which cheats they found, in a 32-bit mask (recorder record `0xfb`, message 4). Outdated ones set bit `0x02` by mistake; current ones never do. The first mask of a player that is not 0 is announced once, on this machine alone:

| Mask | Line |
| --- | --- |
| only bit `0x02` | `<player> has an outdated recorder and needs to update it` |
| other bits only | `<player> has cheats enabled` |
| both | `<player> has cheats enabled and an outdated recorder` |

With `cheat-notices: false` in [recorder.ta-demo-recorder](recorder.ta-demo-recorder.md) nothing is said about cheats, and the outdated recorder is still named.

### 3.1c behaviour

3.1c has no recorder. With `recorder.ta-demo-recorder` alone, any bit reads as cheats.

### Network games

It sends nothing and changes only what this machine shows.

### Implementation notes

- `announce_cheat_mask` in `src/totala/netgame/match/src/net_match.cpp`, under `WireRules::outdated_recorder_notice`.
- Tests: `net-match` (`recorder_session_commands_in_the_match`) and `netgame-wire-rules` (`every_rule_maps`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `recorder.outdated-recorder-notice`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `recorder.outdated-recorder-notice: true` | On. |
| `recorder.outdated-recorder-notice: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  recorder.outdated-recorder-notice: true
```
<!-- END GENERATED: schema -->
