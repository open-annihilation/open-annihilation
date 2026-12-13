# How Kingdoms units move

Target `oa-kingdoms-sim-movement`, header `oa/kingdoms/sim/movement.hpp`, namespace `oa::kingdoms::sim::movement`.

Two routines are named and have no body yet: `sim_step_flyers_second` and `sim_step_flyers_first`, in `flyers.hpp` and `src/flyers.cpp`. `sim_step_flyers_second` stamps one flying unit's footprint onto the map plots. `sim_step_flyers_first` clears or restores the footprint a flying unit last wrote. `not_implemented_routines()` is the module's list of routines with no body, and it names those two. `not_implemented` prints `not implemented:` and the name, then ends the program.

`path_grids.hpp` holds the shoreline samples and the path grids. `sim_build_class_paths` builds one shoreline sample for each of the ten start positions and appends it, then gives every movement class that has a name a path grid for the map. `sim_refresh_movement_classes` refreshes each of those classes. A start position is a horizontal 16.16 word, a height, and a vertical 16.16 word. A shoreline sample is a live byte, the sample's tile, and twenty-four shore tiles.

`sim_build_class_paths` calls six hooks, and each one must be set. An unset hook ends the program and names itself.

- `start_position` looks up one numbered start position on the mission. Any nonzero return means the position is present.
- `clear_sample` clears one shoreline sample: the live byte becomes zero and the bytes after it become `0xff`.
- `shore_slot` walks one shoreline direction. Only the low eight bits of its return accept the tile it writes.
- `allocate_path_grid` allocates one class's path grid for the map's width and height. It is called on that class.
- `fill_path_grid` fills that grid from the map plots. It is called on that class.
- `refresh_move_class` refreshes one live class from the shoreline samples. It is called on that class. `sim_build_class_paths` makes this call only when the match has no mission script. `sim_refresh_movement_classes` makes it for every live class.

The samples built from start positions are one list. ? The other list is the shoreline samples map-object placement appends and the build-candidate search reads. `sim_build_class_paths` does not append to that list. It walks the samples already there and refreshes each shore slot, reading the list's size again for every sample.

Path slots, squad size and carry links are not called from this module. `SearchHeap::allocate_slot` is in `src/sim/ground-orders`. `squad_size` is in `src/sim/ai`. `Match::set_carry_link`, `Match::apply_carry_link` and `Match::link_carried_unit` are in `src/sim/match-runtime`. Each of those modules is tagged for one game and written on that game's records, so this module cannot include them until they move to a module both games use and take the records as a parameter. The carry record's length is already stored by transport. This module adds no value of its own for those calls.

One scan of a flyer's track list has no name and is not declared. The desktop refresh after a carry change belongs to the heads-up display.

`kingdoms-sim-movement` prints the two names, checks that list, and checks that calling each declared routine ends the program and names it.

`kingdoms-sim-path-grids` checks the ten start lookups in order, the packed tiles (including a position west of the origin), the cleared sample, which shore walks are stored, the progress quotients and the final 100, that a shore walk which moves the map-object list is still followed, and that each unset hook ends the program and names itself.
