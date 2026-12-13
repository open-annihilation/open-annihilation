# Kingdoms computer players

Target `oa-kingdoms-sim-ai`, header `oa/kingdoms/sim/ai.hpp`, namespace `oa::kingdoms::sim::ai`.

## Where the computer player's code is

This module's tickets write the twenty-two names below. Every other unit keeps the computer-player code it already holds, and that unit's ticket writes it.

- `sim-orders-04`, `sim-orders-05`, `sim-orders-06`, `sim-orders-07` and `sim-orders-08` (78 routines) are the computer player: the squad objects, the builder tick, build sites, the build queue and the per-player record's readers. They stay in `src/kingdoms/sim/orders`. The build queue is `sim-orders-07`. The seat step and the squad tick call it. The readers are `sim-orders-08`. One of them is the only caller of the count refresh.
- `sim-orders-25` holds five routines of this player, including the deleting destructor.
- `sim-orders-27` holds two routines of this player.
- `sim-map-02` constructs the per-seat record. It calls the build-grid seed and the per-definition reset.
- `console-04` holds the profile's weight and limit commands, the only callers of those two loops.
- `console-01` runs one profile text.
- `runtime-06` holds the profile lexer. It has no row of its own. It returns 0 at the end of the text or at a NUL.
- `audio-03` is the limit test (a limit of -1 passes, otherwise the count is below the limit). Only the live-unit query calls it.

Two routines have rows here and no name, so they are not registered. Their unit is not assigned yet. The live-unit query returns 1 unless the seat is below 10 and `units_live` is set, then asks the limit test. The type count returns the signed short of all live units of that type, and 0 for index 0 or an index at or above `unit_def_count`.

## What this module names

Three groups, each with a header, a source, and a test:

- `profile.hpp` and `src/sim-ai-01.cpp` name no routine. They publish `land_grid_margin` 6 and `water_grid_margin` 9. The build grids are `oa::sim::ai::seed_grids` and the profile load is `oa::sim::ai::apply_profile`. Both still take the other game's records, so this module does not call them.
- `knowledge.hpp` and `src/sim-ai-02.cpp` name `sim_step_ai_seat`, `sim_clear_flagged_squads`, `sim_def_side_count`, `sim_def_side_limit`, `sim_refresh_ai_counts`, `sim_command_create_squad`, `sim_command_select_squad`, `sim_command_add_squad`, `sim_load_ai_names`, `sim_number_ai_seats`, `sim_init_ai_reader`, `sim_read_ai_token`, `sim_read_ai_int`, `sim_report_ai_parse_error` and `sim_alloc_squads`. None has a signature yet. The per-definition reset is `oa::sim::ai::reset_tables`. It still takes the other game's records, it adds the builder weight from a builder flag rather than from a build list, and it does not clear the second count table or the live-unit total, so this module does not call it. The threat score, the build priority, the weight and limit loops, the downloadable passes, the live counts and the squad tick are the same shape in the other game and still take that game's records, so this module does not call them either.
- `squads.hpp` and `src/sim-ai-04.cpp` name `sim_init_squad_record`, `sim_free_squads`, `sim_assign_unit_squad`, `sim_set_squad_dword`, `sim_squad_dword`, `sim_squad_field` and `sim_set_squad_mark`. None has a signature yet. The squad table belongs to every seat. The local human commands, the unit-state read, the unit-state write, and the orders use it. It is not only a computer player's table, and `sim-ai-04` is that table.

`not_implemented` prints `not implemented:` and the name, then ends the program. `not_implemented_routines()` on each group returns that group's names. The profile group returns an empty list.

Two camera commands belong with the view. Releasing a span of counted strings, and the deleting destructor of the path navigator, are the compiler's. The build-grid seed is not declared here. The path search object and the path navigator belong with movement. The ground-unit filter belongs with orders.

`kingdoms-sim-ai` prints the twenty-two names, checks that list and the two margins, and checks that one call ends the program and names what it was given.
