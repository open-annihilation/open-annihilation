# Map Side

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Limit id | `limits.map-side` |
| Written as | `map-side` under `limits` |
| Games | Total Annihilation and Kingdoms |
| Area | Limits (`limits`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 1 |
<!-- END GENERATED: facts -->

## Description

How many attribute cells a map may have on a side. A map whose width or
height is past `cells` does not load. The original games ship nothing
past 1,280, which is Seven Islands on a side. The largest side a game
finishes building is 2,040. The default when the limit is on is 2,040.

![Skirmish setup in Total Annihilation with a map 1,600 cells wide, limit off on the left and on on the right: off, choosing the map brings the message "This map is larger than this game plays."; on, the map is chosen and tanks drive around past cell 1,280](images/limits.map-side.gif)

*Total Annihilation, with a map made for the picture. Both sides are Open Annihilation: with the limit off it keeps the original game's 1,280.*

![Play the Machine in Kingdoms with a map 1,600 cells wide, limit off on the left and on on the right: off, the map list does not have the map; on, A Long Road is first in the list and the battle on it starts past cell 1,280](images/limits.map-side-kingdoms.gif)

*Kingdoms leaves a map past the limit out of its list. With the limit on, the map is listed and plays.*

## Configuration example

Written under `limits`. The `limits.` prefix of the registry id is dropped.
`cells` is the shorthand, so a bare number sets it.

```yaml
limits:
  map-side: 2040
```

`true` is 2,040. `{preset: baseline}` is 1,280, the same as leaving the
limit out.

## Details

### What refuses a map

Selecting a map reads its terrain with this limit. A side past it does
not load, and Total Annihilation's picker says "This map is larger than
this game plays." Kingdoms' picker leaves the map out of its list.
A side past 2,040 does not load even when the profile names 2,040.

A battle room that already has a player on Total Annihilation 3.1c
refuses a map past 1,280, puts the previous map back, and says
`*** {player} plays Total Annihilation 3.1c, which cannot play a map larger than 1280 cells.`
That line is the one a raised limit uses when a 3.1c player tries to
join, unless weapon types or sides are raised as well: weapon types win,
then sides, then the map.

### Network games

The limit is part of the profile's sim hash, so every machine must agree.
At 1,280 the key stays out of that hash. Raising `cells` above 1,280
makes the profile OA-only, even when the map the room has chosen is
smaller. It plays only between Open Annihilation machines. The wire
behaviour is
[12.3](../oamod-standard.md#123-wire-behaviour-a-profile-selects).
The presence record does not grow a word for this limit. A build that
does not know the key fails the sim-hash check.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Limit id `limits.map-side`, written as `map-side` under the profile's `limits` block. The `limits.` prefix of the registry id is dropped there.

| Write | Means |
| --- | --- |
| `map-side: true` | On, every parameter at its default. |
| `map-side: {cells: 2040}` | On, the parameters named set and the rest at their defaults. |
| `map-side: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `map-side: 2040` | On, the shorthand: a bare value sets `cells`. |
| `map-side: false` | Off, the same as leaving it out: every parameter at its 3.1c baseline. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `cells` | `int` | attribute cells | `1280` to `2040` | - | `1280` | `2040` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{cells: 1280}` |

`baseline` sets every parameter to its 3.1c value: the limit is on and plays as 3.1c.

### Shorthand

The limit has one parameter, so a bare value sets `cells`: `map-side: 2040` is `map-side: {cells: 2040}`.

### Every parameter at its default

```yaml
limits:
  map-side:
    cells: 2040
```
<!-- END GENERATED: schema -->
