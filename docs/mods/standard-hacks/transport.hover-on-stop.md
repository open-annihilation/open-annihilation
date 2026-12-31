# Loaded Transports Hover on Stop

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `transport.hover-on-stop` |
| Games | Total Annihilation |
| Area | Transports (`transport`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Stop no longer lands an air transport that carries a unit. It stops where it is and hovers with its cargo.

![An Atlas on its way with a Peewee is told to stop, 3.1c on the left and Open Annihilation with the hack on the right. In 3.1c it comes down and lands; with the hack it stays in the air](images/transport.hover-on-stop.gif)

*Stop is pressed while a loaded Atlas is on its way. Left: 3.1c, where it lands. Right: Open Annihilation with this hack.*

## Configuration example

```yaml
hacks:
  transport.hover-on-stop: true
```

## Details

### Behaviour

A Stop order given to a flying transport with cargo aboard ends its orders and holds its fire as before, but the transport stays in the air over the spot. An empty transport, and any other aircraft, still lands on Stop if it can.

### 3.1c baseline

Every aircraft told to stop looks for a place to land, loaded or not. A loaded transport comes down with its cargo under it.

### Network games

The machine that owns the transport applies the rule. The hack is part of the profile hash, so every machine must run with the same setting.

### Interactions

None.

### Implementation notes

- Applied in `GroundMissions::stop` in `src/totala/sim/match-runtime/src/tick_missions_command.cpp`, which reads `MatchRules::transport.hover_on_stop.enabled`. The transport's default mission does the hovering.
- Tested by `loaded_air_transport_hovers_on_stop` in `src/totala/sim/match-runtime/tests/transports_test.cpp` (ctest `match-transports`): a loaded transport with the hack on and off, and an empty one with it on.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `transport.hover-on-stop`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `transport.hover-on-stop: true` | On. |
| `transport.hover-on-stop: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  transport.hover-on-stop: true
```
<!-- END GENERATED: schema -->
