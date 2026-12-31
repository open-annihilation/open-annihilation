# Shading Floor

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.shading-floor` |
| Games | Total Annihilation |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Some models have corners that turn out at the darkest shade there is, which shows as black specks. This draws those corners at a lighter shade.

![A power plant with black corners when off, lighter ones at level 5 and lighter still at level 20](images/ui.shading-floor.png)

## Configuration example

```yaml
hacks:
  # Shade level 3 instead of 5.
  ui.shading-floor: 3
```

## Details

### Behaviour

A lit model gives each corner a shade level from 0 to 31, from the angle of its surface to the light. A corner whose level works out at exactly 0 takes `level` instead. Every other corner keeps its own, those of 1 to 4 included.

It applies to shaded units and buildings in every graphics mode.

### 3.1c behaviour

Level 0 is the darkest row of the shade table.

### Network games

This changes only what this machine shows. Players of one game may differ in it.

### Implementation notes

- `shade_row` in `src/present/gpu-world/src/model_meshes.cpp`, and the same rule in `src/totala/present/model/src/model_draw.cpp`.
- Test: `present-gpu-world-model-meshes`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.shading-floor`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.shading-floor: true` | On, every parameter at its default. |
| `ui.shading-floor: {level: 5}` | On, the parameters named set and the rest at their defaults. |
| `ui.shading-floor: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `ui.shading-floor: 5` | On, the shorthand: a bare value sets `level`. |
| `ui.shading-floor: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `level` | `int` | shade level | `0` to `31` | - | `0` | `5` | `fixed` | `view` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{level: 0}` |

`baseline` sets every parameter to its 3.1c value: the hack is on and plays as 3.1c.

### Shorthand

The hack has one parameter, so a bare value sets `level`: `ui.shading-floor: 5` is `ui.shading-floor: {level: 5}`.

### Every parameter at its default

```yaml
hacks:
  ui.shading-floor:
    level: 5
```
<!-- END GENERATED: schema -->
