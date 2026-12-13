# Kingdoms spells

Target `oa-kingdoms-sim-spells`, header `oa/kingdoms/sim/spells.hpp`, namespace `oa::kingdoms::sim::spells`.

A god's timed appearance is read by `read_god_schedule` and rolled by `god_appearance_second` in the definitions module. Minutes become seconds, truncated toward zero. A chance below zero, a missing file or a missing timing section leaves the window closed. A closed window waits between 30 and 60 minutes in one game in ten, and otherwise has no timed appearance. This library does not declare that load again, and it supplies no further parameter.

The ten marks that record which players have already been given that appearance are not kept here. They belong with the unit step that asks whether a player's god is due.

`src/sim-spells-01.cpp` (`spells/gods.hpp`) registers no routine. `gods::not_implemented()` is empty.

`kingdoms-sim-spells` prints how many routines are not implemented, checks that the list is empty, and checks that the definitions module's timing matches that rule.
