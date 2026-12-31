# Off-Map Aircraft Targets

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `air.off-map-targets` |
| Games | Total Annihilation and Kingdoms |
| Area | Aircraft (`air`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Aircraft that fly a little past the edge of the map can be seen, aimed at and hit. In 3.1c nothing sees an
aircraft off the map, and shots are taken away at the edge, so it is safe there.

![An enemy fighter just past the edge of the map: off, it cannot be seen; on, it shows and can be hit](images/air.off-map-targets.png)

![Kingdoms: a Gryphon flies past the map's left edge over ten Archers. Left, hack off: nothing hits it there and it comes back to attack again. Right, on: the archers shoot it down past the edge](images/air.off-map-targets-kingdoms.gif)

*Kingdoms, a wounded Gryphon that overshoots the map's edge. With the hack off, as in 4.0BB, it is safe there and comes back for another attack; with it on the archers go on hitting it. Of 12 such Gryphons, all 12 were alive after 33 seconds with the hack off and 4 with it on.*

## Configuration example

Reach 32 map cells (512 world units) past the edge:

```yaml
hacks:
  air.off-map-targets: true
```

Reach 10 cells:

```yaml
hacks:
  air.off-map-targets: 10   # shorthand for {margin-cells: 10}
```

## Details

### Behaviour

An aircraft is off the map when its footprint, at its last cell change, was not wholly inside it. The hack
covers airborne units whose footprint is at most `margin-cells` map cells of 16 world units past the edge.
Farther ones stay out of sight and reach, as in 3.1c.

- **Sight.** The aircraft shows to a player who sees the cell of the map nearest to it. Owners, allies and
  cloaking come first, as for any unit.
- **Shots.** A shot past the edge flies on, instead of being taken away, while another player's aircraft is
  within the margin, the shot is within it too, it was fired at most 450 ticks ago and fewer than 270 shots
  are in flight. It strikes the first such aircraft whose footprint and height it is inside. A shot over the
  map also strikes an aircraft that hangs over the edge. A `noexplode` shot is spent by the hit.
- **Blasts.** A blast also hurts the aircraft past the edge within its radius, measured as on the map.

### Network games

Each machine applies the hits of its own players' shots; sight is worked out on every machine.

### Implementation notes

- `src/totala/sim/match-runtime/src/off_map_targets.cpp`; `Match::unit_seen` reads the sight, and
  `Match::resolve_projectile_contact` and `Match::detonate_area` the hits.
- Tests: `match-mod-rules`.

### Kingdoms

The map's cells hold no flyer whose footprint is not wholly on the map, so in 4.0BB nothing sees or
hits it there. The hack does the same as in Total Annihilation, with these differences:

- A shot past the edge flies on while it is within the margin and above height zero, another
  player's flyer is within the margin, and the shot pool is less than nine tenths full.
- The flyer shows to a player who sees the map point nearest to it, taken on the ground.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `air.off-map-targets`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `air.off-map-targets: true` | On, every parameter at its default. |
| `air.off-map-targets: {margin-cells: 32}` | On, the parameters named set and the rest at their defaults. |
| `air.off-map-targets: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `air.off-map-targets: 32` | On, the shorthand: a bare value sets `margin-cells`. |
| `air.off-map-targets: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `margin-cells` | `int` | map cells | `0` to `256` | - | `0` | `32` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{margin-cells: 0}` |

`baseline` sets every parameter to its 3.1c value: the hack is on and plays as 3.1c.

### Shorthand

The hack has one parameter, so a bare value sets `margin-cells`: `air.off-map-targets: 32` is `air.off-map-targets: {margin-cells: 32}`.

### Every parameter at its default

```yaml
hacks:
  air.off-map-targets:
    margin-cells: 32
```
<!-- END GENERATED: schema -->
