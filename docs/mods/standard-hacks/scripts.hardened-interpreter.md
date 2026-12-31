# Hardened Unit Scripts

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `scripts.hardened-interpreter` |
| Games | Total Annihilation |
| Area | Unit Scripts (`scripts`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | Every machine in the game. |
| Parameters | 0 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

A faulty unit script no longer ends the game. Only the script that goes wrong stops, and the unit plays on. A unit type whose script file cannot be used is disabled, and the chat says so.

![Total Annihilation 3.1c on the left, Open Annihilation on the right: three Stumpy tanks whose firing script divides by zero attack two Solar Collectors; 3.1c ends at the first shot and its picture goes black, Open Annihilation plays on](images/scripts.hardened-interpreter.gif)

*The Stumpy's script here is changed for the picture, so that its firing script divides by zero.*

## Configuration example

```yaml
hacks:
  scripts.hardened-interpreter: true
```

## Details

### Behaviour

Every instruction of a unit script is checked before it runs. A script that would go on in a way that ends a game of 3.1c stops there instead. The unit's other scripts go on, and whatever called the stopped script keeps waiting for it. A script stops when it:

- moves, turns or waits on a piece or axis it does not have,
- reads or writes a variable it does not have, or one of no kind,
- starts another script with more than 32 values,
- reaches past its unit's script memory, or writes over its own place in the code,
- jumps back ten million times without sleeping, waiting or returning.

Other faults have a fixed result:

- A division by zero gives 1000. The least number divided by -1 gives itself.
- A piece the script has and the model lacks reads as 0. A move or turn of it arrives at the next step, so a script that waits for it goes on. An effect there is not made, except an explosion without debris, which is made at the unit.
- A unit is attached only to a piece the model has, or to piece -1, which carries it out of sight.

Scripts that use more of the script memory than their own part still work. A script has 32 values of its own. One that goes a little past them reaches the memory of the unit's other scripts, as in 3.1c, because scripts in use rely on it. If every path through the file needs at most 128 values, and none waits while it holds more than 32, each of its scripts gets the values it needs.

A unit type whose script file is missing or malformed cannot be made. A builder told to build one says it is unable to, and tries again later. Units other players' machines send, and the units a player starts with, are made all the same. In the first tick of the game the chat of this machine names each type with a malformed file, up to 16 of them, and then how many more there are. A missing file is not named, because some mods leave files out on purpose.

### 3.1c baseline

3.1c checks nothing: a division by zero ends the game, a script that never waits holds it for good, and a value outside the script memory changes whatever is there. This engine without the hack stops the match's simulation step with an error where 3.1c would end or hang, and plays a type with no usable script as a plain model.

### Network games

The checks change which scripts go on, so every machine must run the hack. A stopped script stops at the same word on each.

### Interactions

- [`scripts.clear-statics`](scripts.clear-statics.md) is about the values a script starts with, not the ones it reaches.

### Implementation notes

- `Vm::check_instruction` in `src/sim/script-vm/src/hardened_vm.cpp` checks an instruction; `hardened_program.cpp` walks a file's code once when a match loads it.
- `sim::unit_spawn::create` refuses a type with no usable script.
- Tested by `src/sim/script-vm/tests/hardened_test.cpp` (ctest `script-vm-hardened`) and `src/totala/sim/match-runtime/tests/unit_rules_test.cpp` (ctest `match-unit-rules`).

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `scripts.hardened-interpreter`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `scripts.hardened-interpreter: true` | On. |
| `scripts.hardened-interpreter: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

This hack has no parameters.

### Presets

This hack has no presets.

### Shorthand

This hack has no parameters to set: write `true` or `false`.

### Every parameter at its default

```yaml
hacks:
  scripts.hardened-interpreter: true
```
<!-- END GENERATED: schema -->
