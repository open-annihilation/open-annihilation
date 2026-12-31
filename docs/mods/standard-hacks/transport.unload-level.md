# Level Unloading

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `transport.unload-level` |
| Games | Total Annihilation |
| Area | Transports (`transport`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A unit set down by a transport stands level. In 3.1c it keeps the tilt it hung at, and a unit that never leans with the ground, such as a Kbot or a ship, keeps it for good.

![A Peewee set down by a Bear on a hillside, 3.1c on the left and Open Annihilation with the hack on the right. In 3.1c the Peewee leans over as far as the Bear did; with the hack it stands upright](images/transport.unload-level.png)

*A Peewee set down by a hover transport that stood on a slope. Left: 3.1c. Right: Open Annihilation with this hack.*

## Configuration example

```yaml
hacks:
  transport.unload-level: true
```

## Details

### Behaviour

When a transport lets a unit go onto the ground or the sea, the unit's pitch and roll are set to zero and its heading is kept. A vehicle on a slope leans with the ground again on its next step, as always.

A unit let go into the air, such as an aircraft leaving a repair pad, keeps its attitude.

### 3.1c baseline

The unit keeps the pitch and roll of its transport at the moment it was let go. Units that follow the ground lose the tilt when they settle on it; upright and floating units do not.

### Network games

Every machine applies the rule when it applies the release, so all of them show and simulate the same attitude. The hack is part of the profile hash, so every machine must run with the same setting.

### Interactions

None.

### Implementation notes

- Applied in `CarryAccess::level` in `src/totala/sim/match-runtime/src/tick.cpp`, which reads `MatchRules::transport.unload_level.enabled` and acts on a release into movement layer 1.
- Tested by `unloaded_unit_stands_level` in `src/totala/sim/match-runtime/tests/transports_test.cpp` (ctest `match-transports`): a release onto the ground with the hack on and off, and one into the air with it on.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `transport.unload-level`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `transport.unload-level: true` | On. |
| `transport.unload-level: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  transport.unload-level: true
```
<!-- END GENERATED: schema -->
