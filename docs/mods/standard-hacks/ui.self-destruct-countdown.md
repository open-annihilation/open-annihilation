# Self-Destruct Countdown

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `ui.self-destruct-countdown` |
| Games | Total Annihilation and Kingdoms |
| Area | Interface (`ui`) |
| Scope | view: local display only; each player may differ |
| Runs on | Each machine, for its own view. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A unit told to destroy itself shows the count it has left as a number above it, so you can see which units are about to go and how soon. In both games the number shows only where you turn it on: 3.1c and Kingdoms 4.0BB show none.

![Total Annihilation: a commander told to destroy itself, without a number when off and with a 5 when on](images/ui.self-destruct-countdown.png)

![Kingdoms: a monarch told to destroy itself, in both games. Both show the message Leaving Your Command; only Open Annihilation counts 2 and 1 above the monarch before it dies.](images/ui.self-destruct-countdown-kingdoms.gif)

*Kingdoms: the same order in Kingdoms 4.0BB (left) and in Open Annihilation with the hack on (right).*

## Configuration example

```yaml
hacks:
  ui.self-destruct-countdown: true
```

In Kingdoms the same line goes in a profile whose base is `tak-30bb`. In either game you can also turn it on in Settings, under Developer, with Developer Mode on.

## Details

### Behaviour

- In Total Annihilation the number appears above the health bar of any unit you can see, including other players' units. With [Unit Counters](ui.unit-counters.md) on as well, it stands above their lines. A unit drawn as a dot in the far view shows it too.
- In Kingdoms the number stands over the health bar in the letters of the squad numbers, for your own units. It shows with the health bars turned off as well.
- The number is the count the unit itself keeps. It goes when the order is taken back.
- In Kingdoms the count's length is the unit type's own. A type that goes off without counting shows no number.

### 3.1c behaviour

A unit that counts down carries no number. Its owner hears the count.

### Kingdoms behaviour

A unit that counts down carries no number. The message line says that the self-destruct is engaged.

### Network games

This changes only what this machine shows. Players of one game may differ in it.

### Implementation notes

- Total Annihilation: `Runtime::self_destruct_count` and `Runtime::draw_self_destruct_count` in `src/totala/app/runtime_hud.cpp`.
- Kingdoms: `self_destruct_count` in `src/kingdoms/sim/orders/src/order_pieces.cpp` reads the count, and `ui_hud_refresh_selection` in `src/kingdoms/ui/hud/src/selection.cpp` prints it through `BattleFrameHooks::countdown`.
- Tests: the scene `ui.self-destruct-countdown` of `native-hacks`, `native-render-tiers`, `kingdoms-ui-hud-selection`, `kingdoms-sim-orders-ground-orders` and `native-kingdoms-view-hacks-countdown`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `ui.self-destruct-countdown`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `ui.self-destruct-countdown: true` | On. |
| `ui.self-destruct-countdown: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  ui.self-destruct-countdown: true
```
<!-- END GENERATED: schema -->
