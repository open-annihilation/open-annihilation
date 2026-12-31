# Team-Coloured Nanolathe

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.team-coloured-nanolathe` |
| Games | Total Annihilation and Kingdoms |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 20 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Nanolathe streams and the green glow of unfinished units take the colour of the player who owns them, so it is plain who is building what.

![A yellow and a blue player build side by side: green streams and frames when off, yellow and blue ones when on](images/ui.team-coloured-nanolathe.gif)

![The same in the Full 3D view with the camera turned](images/ui.team-coloured-nanolathe-full-3d.png)

![Kingdoms: a monarch conjures a building, in both games. The sparkles are yellow in the original and the blue of the player's own colour in Open Annihilation.](images/ui.team-coloured-nanolathe-kingdoms.gif)

*Kingdoms: a blue player's monarch conjures the same building in Kingdoms 4.0BB (left) and in Open Annihilation with the hack on (right).*

## Configuration example

```yaml
hacks:
  ui.team-coloured-nanolathe:
    # Player colour 1: its stream and the 16 steps of its unfinished units.
    stream-1: [224, 225, 226, 227, 228, 229]
    frame-1: [224, 224, 225, 225, 226, 226, 227, 227, 228, 228, 229, 229, 230, 230, 231, 231]
```

## Details

### Behaviour

Every colour is a palette index, and the number in a parameter's name is a player colour from 1 to 10, not a player's place in the game.

- **Streams:** `stream-N` holds 1 to 15 colours. Each new particle of that colour's players takes the next one, and keeps it as it flies.
- **Unfinished units:** `frame-N` holds 16 colours, from bright to dark, which stand in for the game's green ramp (`0xa0` to `0xaf`). The pulse and the outline run through them exactly as 3.1c's run through the green.

In the 3D views the light around a stream and an unfinished unit takes the colour too, as does the frame the turned view draws around unfinished units.

Reclaim, capture and repair streams take the colour of the unit that sprays them.

### 3.1c behaviour

All streams cycle through `0xa1` to `0xa7` and all unfinished units through `0xa0` to `0xaf`, whoever owns them.

### Network games

This changes only what this machine shows. Players of one game may differ in it.

### In Kingdoms

Kingdoms' builders spray nothing; sparkles rise around a unit while it is built, in the colour of
its side. With the hack they take the colour of the player who owns the unit, the one the radar
shows, and keep their own brightness. There are no colours to set.

### Implementation notes

- `EffectWorld::nano_colours` (`src/totala/sim/effect-particles`) colours the streams. The emitters and their random draws are the same with the hack on or off.
- `team_pulse_colours` in `src/totala/present/model/src/model_draw.cpp` moves the pulse to a team's ramp.
- In Kingdoms `tinted_sequence` in `src/kingdoms/present/effects/src/world_effects.cpp` makes the
  coloured copy and `tinted_sparkle` in `src/kingdoms/app/src/runtime_match_render.cpp` draws with it.
- Tests: `effect-particles` (`nano_stream_in_team_colours`), `model-render-model-draw`
  (`test_build_effect_in_team_colours`) and `kingdoms-present-effects-04` (`tinted_sparkles`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.team-coloured-nanolathe`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.team-coloured-nanolathe: true` | On, every parameter at its default. |
| `ui.team-coloured-nanolathe: {stream-1: [224, 225, 226, 227, 228, 229]}` | On, the parameters named set and the rest at their defaults. |
| `ui.team-coloured-nanolathe: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `stream-1` | `list<int>` | - | `0` to `255` | 1 to 15 | `[161, 162, 163, 164, 165, 166, 167]` | `[224, 225, 226, 227, 228, 229]` | `fixed` | `view` | - |
| `stream-2` | `list<int>` | - | `0` to `255` | 1 to 15 | `[161, 162, 163, 164, 165, 166, 167]` | `[249, 201, 202, 203, 204, 205]` | `fixed` | `view` | - |
| `stream-3` | `list<int>` | - | `0` to `255` | 1 to 15 | `[161, 162, 163, 164, 165, 166, 167]` | `[81, 82, 83, 84, 85, 86, 87]` | `fixed` | `view` | - |
| `stream-4` | `list<int>` | - | `0` to `255` | 1 to 15 | `[161, 162, 163, 164, 165, 166, 167]` | `[233, 234, 235, 236, 237, 238]` | `fixed` | `view` | - |
| `stream-5` | `list<int>` | - | `0` to `255` | 1 to 15 | `[161, 162, 163, 164, 165, 166, 167]` | `[103, 104, 105, 106, 107, 108, 109]` | `fixed` | `view` | - |
| `stream-6` | `list<int>` | - | `0` to `255` | 1 to 15 | `[161, 162, 163, 164, 165, 166, 167]` | `[217, 218, 219, 220, 221, 222]` | `fixed` | `view` | - |
| `stream-7` | `list<int>` | - | `0` to `255` | 1 to 15 | `[161, 162, 163, 164, 165, 166, 167]` | `[208, 193, 194, 195, 196, 197]` | `fixed` | `view` | - |
| `stream-8` | `list<int>` | - | `0` to `255` | 1 to 15 | `[161, 162, 163, 164, 165, 166, 167]` | `[89, 90, 91, 92, 93, 94, 95]` | `fixed` | `view` | - |
| `stream-9` | `list<int>` | - | `0` to `255` | 1 to 15 | `[161, 162, 163, 164, 165, 166, 167]` | `[129, 130, 131, 132, 133, 134, 135]` | `fixed` | `view` | - |
| `stream-10` | `list<int>` | - | `0` to `255` | 1 to 15 | `[161, 162, 163, 164, 165, 166, 167]` | `[65, 66, 67, 68, 69, 70, 71]` | `fixed` | `view` | - |
| `frame-1` | `list<int>` | - | `0` to `255` | 16 | `[160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175]` | `[224, 224, 225, 225, 226, 226, 227, 227, 228, 228, 229, 229, 230, 230, 231, 231]` | `fixed` | `view` | - |
| `frame-2` | `list<int>` | - | `0` to `255` | 16 | `[160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175]` | `[201, 201, 201, 202, 202, 203, 203, 204, 204, 205, 205, 206, 206, 207, 207, 207]` | `fixed` | `view` | - |
| `frame-3` | `list<int>` | - | `0` to `255` | 16 | `[160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175]` | `[80, 80, 81, 81, 82, 82, 83, 83, 84, 84, 85, 85, 86, 87, 88, 89]` | `fixed` | `view` | - |
| `frame-4` | `list<int>` | - | `0` to `255` | 16 | `[160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175]` | `[232, 232, 233, 233, 234, 234, 235, 235, 236, 236, 237, 237, 238, 238, 239, 239]` | `fixed` | `view` | - |
| `frame-5` | `list<int>` | - | `0` to `255` | 16 | `[160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175]` | `[103, 103, 104, 104, 105, 105, 106, 106, 107, 107, 108, 108, 109, 109, 110, 111]` | `fixed` | `view` | - |
| `frame-6` | `list<int>` | - | `0` to `255` | 16 | `[160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175]` | `[216, 216, 217, 217, 218, 218, 219, 219, 220, 220, 221, 221, 222, 222, 223, 223]` | `fixed` | `view` | - |
| `frame-7` | `list<int>` | - | `0` to `255` | 16 | `[160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175]` | `[192, 192, 193, 193, 194, 194, 195, 195, 196, 196, 197, 197, 198, 198, 199, 199]` | `fixed` | `view` | - |
| `frame-8` | `list<int>` | - | `0` to `255` | 16 | `[160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175]` | `[88, 88, 89, 89, 90, 90, 91, 91, 92, 92, 93, 93, 94, 94, 95, 95]` | `fixed` | `view` | - |
| `frame-9` | `list<int>` | - | `0` to `255` | 16 | `[160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175]` | `[128, 128, 129, 129, 130, 130, 131, 131, 132, 132, 133, 133, 134, 134, 135, 135]` | `fixed` | `view` | - |
| `frame-10` | `list<int>` | - | `0` to `255` | 16 | `[160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175]` | `[64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79]` | `fixed` | `view` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

This hack has no presets.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### In Kingdoms

A profile whose base is `tak-30bb` has these parameters instead:

| Parameter | Type | Unit | Allowed | Length | Baseline (4.0BB) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |

### Every parameter at its default

```yaml
hacks:
  ui.team-coloured-nanolathe:
    stream-1: [224, 225, 226, 227, 228, 229]
    stream-2: [249, 201, 202, 203, 204, 205]
    stream-3: [81, 82, 83, 84, 85, 86, 87]
    stream-4: [233, 234, 235, 236, 237, 238]
    stream-5: [103, 104, 105, 106, 107, 108, 109]
    stream-6: [217, 218, 219, 220, 221, 222]
    stream-7: [208, 193, 194, 195, 196, 197]
    stream-8: [89, 90, 91, 92, 93, 94, 95]
    stream-9: [129, 130, 131, 132, 133, 134, 135]
    stream-10: [65, 66, 67, 68, 69, 70, 71]
    frame-1: [224, 224, 225, 225, 226, 226, 227, 227, 228, 228, 229, 229, 230, 230, 231, 231]
    frame-2: [201, 201, 201, 202, 202, 203, 203, 204, 204, 205, 205, 206, 206, 207, 207, 207]
    frame-3: [80, 80, 81, 81, 82, 82, 83, 83, 84, 84, 85, 85, 86, 87, 88, 89]
    frame-4: [232, 232, 233, 233, 234, 234, 235, 235, 236, 236, 237, 237, 238, 238, 239, 239]
    frame-5: [103, 103, 104, 104, 105, 105, 106, 106, 107, 107, 108, 108, 109, 109, 110, 111]
    frame-6: [216, 216, 217, 217, 218, 218, 219, 219, 220, 220, 221, 221, 222, 222, 223, 223]
    frame-7: [192, 192, 193, 193, 194, 194, 195, 195, 196, 196, 197, 197, 198, 198, 199, 199]
    frame-8: [88, 88, 89, 89, 90, 90, 91, 91, 92, 92, 93, 93, 94, 94, 95, 95]
    frame-9: [128, 128, 129, 129, 130, 130, 131, 131, 132, 132, 133, 133, 134, 134, 135, 135]
    frame-10: [64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79]
```
<!-- END GENERATED: schema -->
