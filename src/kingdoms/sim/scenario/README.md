# Kingdoms mission and skirmish rules

Target `oa-kingdoms-sim-scenario`, header `oa/kingdoms/sim/scenario.hpp`, namespace `oa::kingdoms::sim::scenario`.

Three groups, each with a header, a source, and a test:

- `mission_files.hpp` and `src/sim-mission-01.cpp` declare no routine. The save summary is `oa::data::persist::save_write_game`. The mission list is `oa::data::campaign::campaign_load_mission_list`. A mission's placed units are `oa::data::campaign::campaign_parse_mission_data`. The mission name, file size and index are `campaign_mission_name`, `campaign_mission_file_size` and `campaign_mission_index`. Those functions still take the other game's records, so this module does not call them. The bank text is already `oa::kingdoms::data::persist::savegame_description`.
- `map_script.hpp` and `src/sim-mission-02.cpp` name `sim_load_trigger_rect`, `sim_save_trigger_rect`, `sim_create_map_script`, `sim_save_map_script`, `sim_load_map_script`, `sim_script_unit_destroyed`, `sim_script_map_start`, `sim_place_player_start`, `sim_script_unit_created`, `sim_save_map_triggers`, `sim_load_map_triggers` and `sim_exec_mission_command`. None has a signature yet.
- `victory.hpp` and `src/sim-mission-03.cpp` name `sim_scan_move_to_radius`. It asks which units stand inside the marked circle. The other victory and defeat tests, their save accounts, and the end-of-match check stay with the existing scenario handlers. This module does not copy them.

`not_implemented` prints `not implemented:` and the name, then ends the program. `not_implemented_routines()` on each group returns that group's names.

Routines with no name yet are not declared. They cover storing a trigger rectangle or radius, testing that a unit is inside one, choosing start positions, constructing the map script, releasing it, and a sound cue that is sometimes dropped. Releasing the map script also frees its trigger slots. Starting a match belongs with the match, not with mission rules.

`kingdoms-sim-scenario` prints the thirteen names, checks that list, and checks that a call ends the program and names what it was given.
