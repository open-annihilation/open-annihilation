# Victory checks

The rules a mission uses to decide that a side has won or lost: registering the conditions a header names, testing them against units, deciding that the match is over, and saving each condition's account. Both games call this module. Each game supplies its own condition record, its condition table, and the numbers that differ (how many units still count as "all gone", whether an unfinished build fraction counts as finished, how a line is measured, how a type name is written).

Target `oa-sim-victory`, headers `oa/sim/victory/apply.hpp` and `oa/sim/victory/bind.hpp`, namespace `oa::sim::victory`.

`register_conditions` reads the caller's key table. `end_check` asks the caller which game kinds end the match. `save_condition` and `load_condition` use the caller's account table. The test `sim-victory-record` runs them on a record that is neither game's.
