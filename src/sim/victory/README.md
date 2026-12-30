# Victory checks

The rules a mission uses to decide that a side has won or lost: registering the conditions a header names, testing them against units, deciding that the match is over, and saving each condition's account. Both games call this module. Both have the same eighteen condition kinds, header keys and savegame accounts. Each game supplies its own condition record, the counters it saves, and the numbers that differ: how many units still count as all gone, how a type name is written, and whether an empty victory group or an empty defeat group receives a default.

Target `oa-sim-victory`, headers `oa/sim/victory/apply.hpp`, `oa/sim/victory/bind.hpp` and `oa/sim/victory/kinds.hpp`, namespace `oa::sim::victory`.

`descriptors` names every kind once: its group, its key and its account. Each game hands it to `register_conditions`, and `account_rows` makes the game's account table from it. `end_check` asks the caller which game kinds end the match. `save_condition` and `load_condition` use the caller's account table. The test `sim-victory-record` runs them on a record that is neither game's.
