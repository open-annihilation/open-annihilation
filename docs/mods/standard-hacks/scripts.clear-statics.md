# Script Variables Start at Zero

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `scripts.clear-statics` |
| Games | Total Annihilation |
| Area | Unit Scripts (`scripts`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A new unit's script variables start at zero. Open Annihilation always does this, so the hack changes nothing: it stays part of the profile hash, for profiles that name it.

![Total Annihilation 3.1c on the left, Open Annihilation on the right: three Solar Collectors are destroyed and the commander builds two new ones; in 3.1c the new ones stay shut, in Open Annihilation they open](images/scripts.clear-statics.gif)

*The collector's script here is changed for the picture: it notes in its variables that it has opened, and opens only when they read zero. In 3.1c the new collectors find what the destroyed ones noted. The building is sped up.*

## Configuration example

```yaml
hacks:
  scripts.clear-statics: true
```

## Details

### Behaviour

A unit script keeps variables of its own for as long as the unit lives. Every new unit's variables are zero before its `Create` script runs, on or off. A saved game brings back the values it saved.

### 3.1c baseline

3.1c leaves the variables at whatever the memory held before. A script that reads one before setting it can then act differently from one unit, or one machine, to the next.

### Implementation notes

- Each unit gets a script machine of its own (`Vm::size_program_storage` in `src/sim/script-vm/src/script_vm.cpp`), made with every variable at zero.
- Tested by `new_units_start_with_clear_statics` in `src/totala/sim/match-runtime/tests/unit_rules_test.cpp` (ctest `match-unit-rules`): a unit made in a dead unit's place reads zero.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `scripts.clear-statics`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `scripts.clear-statics: true` | On. |
| `scripts.clear-statics: false` | Off, the same as leaving it out. A new unit's script variables start at zero either way. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  scripts.clear-statics: true
```
<!-- END GENERATED: schema -->
