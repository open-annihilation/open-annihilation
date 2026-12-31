# Nanoframes Give No Sight

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `intel.nanoframes-give-no-sight` |
| Games | Total Annihilation |
| Area | Vision and Radar (`intel`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A unit under construction shows its owner nothing around it. It starts to see once it is finished. In 3.1c a
nanoframe sees as far as the finished unit from the moment it is placed, which makes a cheap scout of any
building.

![The same base: off, an unfinished tower keeps the land around it in sight; on, only finished units do](images/intel.nanoframes-give-no-sight.png)

## Configuration example

```yaml
hacks:
  intel.nanoframes-give-no-sight: true
```

Let a mod's own key exempt a type:

```yaml
data-keys:
  unit:
    NanoframeSight: intel.nanoframe-sight
hacks:
  intel.nanoframes-give-no-sight: true
```

## Details

### Behaviour

While a unit's build fraction is not 0, it leaves no sight stamp: it adds nothing to its owner's line of
sight, maps nothing, and leaves no remembered sight where it dies. On the first sight update after it is
finished it is stamped as a new unit is. A finished unit that is taken apart loses its stamp again.

Radar, sonar and jammers are not changed.

A type whose unit file gives the key bound to `intel.nanoframe-sight` an odd number sees while under
construction, as in 3.1c.

### Network games

Every machine keeps the sight of the players it shows or simulates, so all of them must agree on the rule.

### Implementation notes

- `Match::unit_gives_sight` decides; `Match::update_sight`, `Match::update_moving_sight` and
  `Match::update_watch_sight` in `src/totala/sim/match-runtime/src/match.cpp` apply it, and
  `Match::teardown_dead_unit` in `src/totala/sim/match-runtime/src/tick_damage.cpp` on a death.
- A unit without a stamp holds the cell `unseeing_sight_cell` (`src/totala/sim/visibility-state`).
- Tests: `match-mod-rules` and `defs-rule-keys`.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `intel.nanoframes-give-no-sight`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `intel.nanoframes-give-no-sight: true` | On. |
| `intel.nanoframes-give-no-sight: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Data keys

These data keys are read only while the hack is on:

| Data key | File | Usual key | Overrides |
| --- | --- | --- | --- |
| `intel.nanoframe-sight` | unit | `NanoframeSight` | - |

### Every parameter at its default

```yaml
hacks:
  intel.nanoframes-give-no-sight: true
```
<!-- END GENERATED: schema -->
