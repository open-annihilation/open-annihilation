# Unit Counters

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.unit-counters` |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 5 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Units show their stockpiled shots, and transports how many units they carry, above their health bars. The colour of the squad numbers under the bars can be set as well.

![A missile silo shows 0 +3 and a transport 1/5 over their health bars when on, nothing when off, and the same figures in 3.1c with a mod that has them](images/ui.unit-counters.png)

## Configuration example

```yaml
hacks:
  # Only the transport count, in palette colour 228, and squad numbers in 208.
  ui.unit-counters: {stockpile: false, transport-colour: 228, group-colour: 208}
```

## Details

### Behaviour

The figures are drawn where the health bar is: for the player's own units, while health bars are on. Each line is centred over the bar with a black outline, the lowest one just above it.

- **Stockpile:** `<ready> +<queued>`, the shots ready in all the unit's stockpiled weapons and those still queued. A unit with neither shows nothing.
- **Transport:** `<carried>/<capacity>`. An empty transport shows nothing, and neither does an aircraft that carries one unit at a time. It goes above the stockpile line when both show.

`group-colour` is the palette index the squad digit under the bar is drawn in.

### 3.1c behaviour

3.1c shows neither figure and draws squad digits in palette colour 255.

### Network games

This changes only what this machine shows. Players of one game may differ in it.

### Implementation notes

- `unit_counter_lines` in `src/totala/ui/hud/src/unit_counters.cpp` writes the lines and `Runtime::draw_unit_counters` draws them.
- Test: `ui-hud-unit-counters`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.unit-counters`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.unit-counters: true` | On, every parameter at its default. |
| `ui.unit-counters: {stockpile: true}` | On, the parameters named set and the rest at their defaults. |
| `ui.unit-counters: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `stockpile` | `bool` | - | `true`, `false` | - | `false` | `true` | `fixed` | `view` | - |
| `transport` | `bool` | - | `true`, `false` | - | `false` | `true` | `fixed` | `view` | - |
| `stockpile-colour` | `int` | palette index | `0` to `255` | - | `255` | `255` | `fixed` | `view` | - |
| `transport-colour` | `int` | palette index | `0` to `255` | - | `255` | `255` | `fixed` | `view` | - |
| `group-colour` | `int` | palette index | `0` to `255` | - | `255` | `255` | `fixed` | `view` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

This hack has no presets.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### Every parameter at its default

```yaml
hacks:
  ui.unit-counters:
    stockpile: true
    transport: true
    stockpile-colour: 255
    transport-colour: 255
    group-colour: 255
```
<!-- END GENERATED: schema -->
