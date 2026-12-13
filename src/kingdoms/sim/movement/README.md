# How Kingdoms units move

Target `oa-kingdoms-sim-movement`, header `oa/kingdoms/sim/movement.hpp`, namespace `oa::kingdoms::sim::movement`.

Two routines are named and have no body yet: `sim_step_flyers_second` and `sim_step_flyers_first`, in `flyers.hpp` and `src/flyers.cpp`. `sim_step_flyers_second` stamps one flying unit's footprint onto the map plots. `sim_step_flyers_first` clears or restores the footprint a flying unit last wrote. `not_implemented_routines()` names both. `not_implemented` prints `not implemented:` and the name, then ends the program.

Path slots, squad size and carry links are not called from this module. `SearchHeap::allocate_slot` is in `src/sim/ground-orders`. `squad_size` is in `src/sim/ai`. `Match::set_carry_link`, `Match::apply_carry_link` and `Match::link_carried_unit` are in `src/sim/match-runtime`. Each of those modules is tagged for one game and written on that game's records, so this module cannot include them until they move to a module both games use and take the records as a parameter. The carry record's length is already stored by transport. This module adds no value of its own for those calls.

One scan of a flyer's track list has no name and is not declared. The desktop refresh after a carry change belongs to the heads-up display.

`kingdoms-sim-movement` prints the two names, checks that list, and checks that calling each declared routine ends the program and names it.
