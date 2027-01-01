# Metal Maker Auto Stop

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `economy.metal-maker-auto-stop` |
| Games | Total Annihilation |
| Area | Economy (`economy`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 2 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Metal makers turn themselves off while their player's metal store is full, and on again once part of it is free.
Their energy goes to something else instead of into metal that is lost.

![Four metal makers beside a full metal store, 4 seconds into the battle. Off, they run, use 240 energy a second and 363 of 1,000 energy is left. On, they rest, use none, and all 1,000 is left.](images/economy.metal-maker-auto-stop.png)

*The same four metal makers, 4 seconds after the battle starts with a full metal store.*

## Configuration example

```yaml
hacks:
  economy.metal-maker-auto-stop:
    stop-percent: 100
    free-percent: 10
```

With these values, the defaults, the makers stop when the store is full and start again when a tenth of it is
free. `{stop-percent: 90, free-percent: 30}` stops them at 90% and starts them at 70%.

## Details

### Which units

A metal maker is a finished building that can be switched on and off, makes metal and uses energy to do it. That
is read from the unit's file (`OnOffable`, `MakesMetal`, `EnergyUse`), so a mod's makers take part too. Metal
extractors, and units that move, do not.

### Behaviour

- All of a player's makers stop together and start together. Between the two levels nothing changes, so they do
  not flicker.
- If `free-percent` would start them at or above the level that stops them, they start 1% of the store below it.
- A maker that stops closes, uses no energy and makes no metal, as if it were switched off. Its On/Off button
  still shows On, because the player left it on.
- A maker the player switches off stays off, whatever the store holds. Pressing the button on a resting maker
  switches it off for good; switching one on while the store is full leaves it resting until metal is spent.
- A maker that is finished while the store is full rests too.
- A player with no metal storage keeps every maker running.
- Each player's makers follow that player's own store. Metal shared with an ally, or received from one, counts
  once it has left or reached the store. A maker that rests when it is captured or given to another
  player arrives switched on, and follows the new owner's store; one its player switched off arrives off.
- Computer players' makers follow the same rule, and a computer player that switches one off or on is obeyed.
- Saved games keep which makers are resting.

### Enhanced Mode

[Enhanced Mode](../../enhanced-mode.md#revision-2) has this on from Revision 2, at the default levels. A mod that
turns the hack on keeps its own levels there.

### 3.1c behaviour

A metal maker runs until somebody switches it off. Metal made past the store's size is lost, and the energy with
it.

### Network games

The machine that owns the makers decides, and the other machines see them open and close as they do when a player
presses the button. They also know which makers rest, so one captured or given away meanwhile arrives on. Every
machine of the match must have the same settings.

### Implementation notes

- `Match::rest_metal_makers` in `src/totala/sim/match-runtime/src/metal_makers.cpp` runs after each settlement of
  a player's economy. A resting maker has `OA_UNIT_STATE_RESTING` in its state flags, which are saved and
  shared with the unit. Whose makers rest is the match's `metal-makers` save table, written only while the rule is
  on and left out of the shared digest.
- Tests: `match-economy-rules` (`metal_makers_rest_while_the_store_is_full`, `metal_maker_levels_and_kinds`,
  `metal_makers_follow_their_players_store`, `resting_metal_makers_change_machines`) and `native-hacks`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `economy.metal-maker-auto-stop`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `economy.metal-maker-auto-stop: true` | On, every parameter at its default. |
| `economy.metal-maker-auto-stop: {stop-percent: 100}` | On, the parameters named set and the rest at their defaults. |
| `economy.metal-maker-auto-stop: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `stop-percent` | `int` | percent | `1` to `100` | - | `100` | `100` | `fixed` | `sim` | - |
| `free-percent` | `int` | percent | `1` to `100` | - | `10` | `10` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

This hack has no presets.

### Shorthand

This hack takes no shorthand: write `true`, `false` or a parameter map.

### Every parameter at its default

```yaml
hacks:
  economy.metal-maker-auto-stop:
    stop-percent: 100
    free-percent: 10
```
<!-- END GENERATED: schema -->
