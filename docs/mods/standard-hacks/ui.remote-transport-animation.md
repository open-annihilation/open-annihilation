# Remote Transport Animation

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.remote-transport-animation` |
| Games | Total Annihilation |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | not yet implemented: a profile that turns it on is refused |
<!-- END GENERATED: facts -->

## Description

Shows other players' transports picking up and setting down their cargo. This build does not do it yet: a profile that turns the hack on is refused.

## Configuration example

```yaml
hacks:
  ui.remote-transport-animation: true
```

## Details

Off, the game plays as 3.1c does.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.remote-transport-animation`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.remote-transport-animation: true` | On. |
| `ui.remote-transport-animation: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ui.remote-transport-animation: true
```
<!-- END GENERATED: schema -->
