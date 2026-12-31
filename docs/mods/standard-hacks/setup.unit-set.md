# Unit Set

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `setup.unit-set` |
| Games | Kingdoms |
| Area | Game Setup (`setup`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 1 |
| Status | not yet implemented: a profile that turns it on is refused |
<!-- END GENERATED: facts -->

## Description

Kingdoms has two sets of unit definitions: the standard ones, and those of the Crusades Balance option. This entry lets a mod say which of its two folders its units come from. The game does not use the choice yet, so a profile that turns it on is refused; the Crusades Balance box of the battle room goes on choosing the set.

## Configuration example

```yaml
hacks:
  setup.unit-set: false
```

## Details

### Kingdoms behaviour

The battle room's Crusades Balance option chooses the set for each battle.

### Implementation notes

The profile reader resolves the folder the set names into `KingdomsProfile::unit_directory` (`src/data/mod-profile`). No loader reads it yet. `data-mod-profile` checks the reading.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `setup.unit-set`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `setup.unit-set: true` | On, every parameter at its default. |
| `setup.unit-set: {set: crusades}` | On, the parameters named set and the rest at their defaults. |
| `setup.unit-set: crusades` | On, the shorthand: a bare value sets `set`. |
| `setup.unit-set: false` | Off, the same as leaving it out: 4.0BB behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (4.0BB) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `set` | `enum` | - | `standard`, `crusades` | - | `standard` | `crusades` | `match` | `sim` | - |

Adjustable: `match`: as `install`, and the host may also change it for one game.

### Presets

This hack has no presets.

### Shorthand

The hack has one parameter, so a bare value sets `set`: `setup.unit-set: crusades` is `setup.unit-set: {set: crusades}`.

### Every parameter at its default

```yaml
hacks:
  setup.unit-set:
    set: crusades
```
<!-- END GENERATED: schema -->
