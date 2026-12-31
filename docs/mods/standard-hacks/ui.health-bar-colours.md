# Five-Colour Health Bars

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.health-bar-colours` |
| Games | Total Annihilation and Kingdoms |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

The health bar under a unit goes through five colours as the unit is damaged, where 3.1c and Kingdoms have three. It shows sooner how badly a unit is hurt.

![Health bars at 90, 70, 50, 30 and 12% health, enlarged: three colours when off, five when on, and the same five in 3.1c with a mod that has them](images/ui.health-bar-colours.png)

![Kingdoms: five archers, from nearly full health on the left to a sliver on the right, in both games. The original's bars are green, green, yellow, yellow and red; Open Annihilation's are green, yellow-green, yellow, orange and red.](images/ui.health-bar-colours-kingdoms.png)

*Kingdoms: the same five damaged archers in Kingdoms 4.0BB (left) and in Open Annihilation with the hack on (right).*

## Configuration example

```yaml
hacks:
  ui.health-bar-colours: true
```

## Details

### Behaviour

The fill's colour follows the unit's health as a whole percentage of its full health, rounded down:

| Health | UI colour slot |
| --- | --- |
| 80 and above | 10 |
| 60 to 79 | 0x5a |
| 40 to 59 | 14 |
| 20 to 39 | 0x3b |
| under 20 | 0x20 |

The slots are looked up in the frontend palette, so a mod that changes that palette changes the bars. The bar's size and place are as in 3.1c, and the panel's damage bar is not changed.

In Kingdoms the bar over a unit changes at the same percentages: green, yellow-green, yellow, orange and red. The colours are fixed, as Kingdoms' own three are.

### 3.1c behaviour

Slot 10 above two thirds of full health, 14 above one third and 12 otherwise.

### Kingdoms behaviour

Green above two thirds of full health, yellow above one third and red below.

### Network games

This changes only what this machine shows. Players of one game may differ in it.

### Implementation notes

- `health_shade` in `src/present/drawing/include/oa/present/drawing/health_shade.hpp` picks one of the five shades, for both games.
- `unit_health_bar` in `src/totala/ui/hud/src/health_bar.cpp` gives each shade its colour in Total Annihilation, and `plate_ink` in `src/kingdoms/app/src/match_display.cpp` in Kingdoms.
- Tests: `present-drawing` covers the shades, `ui-hud-health-bar` (`five_colours`) the bar in Total Annihilation, and `native-kingdoms-view-hacks-health` a tower being raised in Kingdoms, off and on, with the same battle played.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.health-bar-colours`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.health-bar-colours: true` | On. |
| `ui.health-bar-colours: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ui.health-bar-colours: true
```
<!-- END GENERATED: schema -->
