# Kingdoms computer players

Target `oa-kingdoms-sim-ai`, header `oa/kingdoms/sim/ai.hpp`, namespace `oa::kingdoms::sim::ai`.

Three groups, each with a header, a source, and a test:

- `profile.hpp` and `src/sim-ai-01.cpp` name `sim_load_default_ai`. It has no signature yet. It loads the computer profile for each computer seat, and the fallback profile when the mission file is missing. The build grids are `oa::sim::ai::seed_grids`. That function still takes the other game's records and the other game's margins, so this module does not call it. This module publishes `land_grid_margin` 6 and `water_grid_margin` 9.
- `knowledge.hpp` and `src/sim-ai-02.cpp` name `sim_pump_ai_callbacks`, `sim_step_ai_seat`, `sim_clear_flagged_squads`, `sim_score_weapon_defs`, `sim_bump_weapon_score`, `sim_write_build_priority`, `sim_store_def_byte`, `sim_store_def_limit`, `sim_def_side_count`, `sim_def_side_limit`, `sim_apply_weight_text`, `sim_apply_second_weight_text`, `sim_bucket_live_units`, `sim_count_live_by_def`, `sim_refresh_ai_counts`, `sim_push_ground_unit`, `sim_command_ai_scale`, `sim_command_create_squad`, `sim_command_select_squad`, `sim_command_add_squad`, `sim_load_ai_names`, `sim_number_ai_seats`, `sim_init_ai_reader`, `sim_read_ai_token`, `sim_read_ai_int`, `sim_report_ai_parse_error`, `sim_zero_search_block`, `sim_reset_path_navigator`, `sim_alloc_ai_search`, `sim_free_ai_search` and `sim_alloc_squads`. None has a signature yet. The per-definition reset is `oa::sim::ai::reset_tables`. It still takes the other game's records, it adds the builder weight from a builder flag rather than from a build list, and it does not clear the second count table or the live-unit total, so this module does not call it.
- `squads.hpp` and `src/sim-ai-04.cpp` name `sim_init_squad_record`, `sim_free_squads`, `sim_assign_unit_squad`, `sim_set_squad_dword`, `sim_squad_dword`, `sim_squad_field` and `sim_set_squad_mark`. None has a signature yet.

`not_implemented` prints `not implemented:` and the name, then ends the program. `not_implemented_routines()` on each group returns that group's names.

Two camera commands belong with the view. Releasing a span of counted strings, and the deleting destructor, are the compiler's. The build-grid seed is not declared here.

`kingdoms-sim-ai` prints the thirty-nine names, checks that list and the two margins, and checks that a call ends the program and names what it was given.
