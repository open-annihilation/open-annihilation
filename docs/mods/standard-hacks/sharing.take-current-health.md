# Take Keeps Current Health

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `sharing.take-current-health` |
| Games | Total Annihilation |
| Area | Sharing (`sharing`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A unit taken over with `.take` arrives with the health it has now. Without this it arrives with the health of the silent player's last full report of it, which can be minutes old, and a unit finished after that report stays behind.

![Ben's screen after `.take`: on the left, Open Annihilation with the hack off, which plays 3.1c's rule, Ben has one Solar Collector and an energy income of +45; on the right two, and +65.](images/sharing.take-current-health.png)

*Anna finishes a second Solar Collector and Anna's machine falls silent at once; Ben types `.take` after more than 30 seconds. Off, the new collector stays behind and is lost; on, it arrives too. 3.1c has no `.take` at all: off shows the take without this hack.*

## Configuration example

```yaml
hacks:
  recorder.ta-demo-recorder: true
  sharing.recorder-take-give: true
  sharing.take-current-health: true
```

## Details

### Behaviour

It changes what [.take and .takecmd](sharing.recorder-take-give.md) hand over, and nothing else.

- **Health.** The taker's machine counts the damage each unit has taken since it was created, from every damage message it hears or sends; healing takes from the count and a paralyzer's hit adds nothing. A taken unit arrives with the better of two numbers: the health this machine shows for it, and its type's full health less the damage counted. It is never more than full health.
- **Dead units.** A unit with no health left by both numbers stays behind, as does one whose death was announced.
- **Finished units.** A unit is taken once its owner's machine reported it finished, even when no full report of it has come since.

| Full health | Shown | Damage counted | Arrives with |
| --- | --- | --- | --- |
| 1334 | 305 | 0 | 1334 |
| 1334 | 0 | 100 | 1234 |
| 1334 | 1300 | 900 | 1300 |
| 100 | -5 | 200 | stays behind |

### 3.1c behaviour

3.1c has no `.take`. Without this hack the command hands units over with the health of their last full report.

### Network games

The taker's machine alone works the health out, and the unit transfer it makes is an ordinary one. The hack is part of the profile hash, so every machine uses the same setting.

### Interactions

It needs [sharing.recorder-take-give](sharing.recorder-take-give.md) and does nothing without it.

### Implementation notes

- `recorder_note_health`, `take_health` and `taken_unit_health` in `src/totala/netgame/match/src/net_match.cpp`.
- Test: `net-match` (`a_take_hands_units_over_with_their_current_health`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `sharing.take-current-health`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `sharing.take-current-health: true` | On. |
| `sharing.take-current-health: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  sharing.take-current-health: true
```
<!-- END GENERATED: schema -->
