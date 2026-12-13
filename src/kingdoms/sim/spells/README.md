# Kingdoms spells

Target `oa-kingdoms-sim-spells`, header `oa/kingdoms/sim/spells.hpp`, namespace `oa::kingdoms::sim::spells`.

A god's timed appearance is read by `read_god_schedule` and rolled by `god_appearance_second` in the definitions module. Minutes become seconds, truncated toward zero. A chance below zero, a missing file or a missing timing section leaves the window closed. A closed window waits between 30 and 60 minutes in one game in ten, and otherwise has no timed appearance. This library does not declare that load again, and it supplies no further parameter.

The ten marks that record which players have already been given that appearance are not kept here. They belong with the unit step that asks whether a player's god is due.

`src/sim-spells-01.cpp` (`spells/gods.hpp`) registers no routine. `gods::not_implemented()` is empty.

`kingdoms-sim-spells` prints how many routines are not implemented, checks that the list is empty, and checks that the definitions module's timing matches that rule.

`fill_selected_mana` and `clear_selected_mana` (`spells/mana.hpp`, `src/sim-spells-02.cpp`) change the current mana of the units the local player has selected. ManaMe adds 999999 and keeps the result within the unit's maximum. NoMana spends the current mana, which sets a finite current value to zero and leaves the maximum as it is. The selected units are collected through a hook, and the add and the spend are hooks. An unset hook ends the program and names the call. The caller provides the pointer store. The collector walks only the local seat's units, so the list never holds more than that seat's unit window (`KingdomsGame.units_per_player`); a full store ends the program with `list full: selected units`, an unset collector with `not implemented: selected units`. `mana_not_implemented` is empty.

`kingdoms-sim-spells-mana` checks those results against literal mana values and checks that an unset hook or a full store ends the program.
