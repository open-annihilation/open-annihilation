# Share Thresholds in Percent

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `sharing.percent-thresholds` |
| Games | Total Annihilation |
| Area | Sharing (`sharing`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The machine that owns the unit or player concerned. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

The level above which a player shares metal or energy with allies can be a percentage of storage. The
threshold then follows the storage: 50% stays half of it as storage is built or lost.

![The answer to `+setsharemetal 50%`: on the left, Total Annihilation 3.1c, "OK. Will share metal if above 50" and the red mark at the start of the metal bar; on the right, Open Annihilation, "OK. Will share metal if above 50% (2500)" and the mark in the middle of the bar.](images/sharing.percent-thresholds.png)

*The same command in both games. 3.1c reads the 50 and shares nearly everything; with the hack it is half of the 5000 of storage.*

## Configuration example

```yaml
hacks:
  sharing.percent-thresholds: true
```

## Details

### Commands

| Command | Does |
| --- | --- |
| `+setsharemetal <n>%` | Shares metal above that part of storage, from 0% to 100%. |
| `+setshareenergy <n>%` | Shares energy above that part of storage, from 0% to 100%. |
| `+setsharemetal <amount>`, `+setshareenergy <amount>` | A plain amount, as in 3.1c. It ends the percentage. |

### Behaviour

The game answers a percentage with the amount it stands for now, and works the amount out again after every
tick. Each player has percentages of their own for metal and energy. A new battle starts with 3.1c's plain
amounts, and a saved game keeps the percentages.

With [ui.share-dialog-and-lobby-buttons](ui.share-dialog-and-lobby-buttons.md) on and threshold sliders in the
share panel, the sliders run from 0% to 100% and their readouts show the percentage. A plain amount is shown as
its part of the storage, and stays a plain amount until its slider is moved.

[sharing.give-commands](sharing.give-commands.md) takes a percentage too, but works it out once, when the
command is given. With both on, the percentage follows the storage.

### 3.1c behaviour

A threshold is an amount. A percentage sign is ignored, so `50%` is 50 units, and the sliders run up to the
storage.

### Network games

The thresholds belong to the player who set them, and only that player's machine reads them. What it shares
travels as every gift does.

### Implementation notes

- `Match::set_share_threshold_percent` and `Match::follow_share_threshold_percents` in
  `src/totala/sim/match-runtime/src/unit_rules.cpp`. The percentages are the match's
  `share-threshold-percents` save table, written only while the hack is on and left out of the shared digest.
- `set_share_threshold` in `src/totala/ui/console/src/commands.cpp` reads the command, and
  `prepare_share_dialog_extras` in `src/totala/app/runtime_team_panels.cpp` sets up the sliders.
- Tests: `match-mod-rules` (`share_thresholds_follow_storage`) and `ui-console` (`test_share_percent_commands`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `sharing.percent-thresholds`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `sharing.percent-thresholds: true` | On. |
| `sharing.percent-thresholds: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  sharing.percent-thresholds: true
```
<!-- END GENERATED: schema -->
