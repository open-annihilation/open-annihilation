# Kingdoms mission and skirmish rules

Target `oa-kingdoms-sim-scenario`, header `oa/kingdoms/sim/scenario.hpp`, namespace `oa::kingdoms::sim::scenario`.

Three groups, each with a header, a source, and a test:

- `mission_files.hpp` and `src/sim-mission-01.cpp` declare no routine. The save summary is `oa::data::persist::save_write_game`. The mission list is `oa::data::campaign::campaign_load_mission_list`. A mission's placed units are `oa::data::campaign::campaign_parse_mission_data`. The mission name, file size and index are `campaign_mission_name`, `campaign_mission_file_size` and `campaign_mission_index`. Those functions still take the other game's records, so this module does not call them. The bank text is already `oa::kingdoms::data::persist::savegame_description`.
- `map_script.hpp` and `src/sim-mission-02.cpp` hold the map script. A trigger is a rectangle or a radius. The holder loads and saves the script, runs UnitDestroyed, Start and UnitCreated, places skirmish and multiplayer starts, and runs one mission command. `play_mission_cue` drops a quiet cue or plays it. Six of these routines are named for what they do: `store_trigger_rectangle`, `store_trigger_radius`, `unit_in_trigger`, `place_match_starts`, `prepare_map_script` and `play_mission_cue`.
- `victory.hpp` and `src/sim-mission-03.cpp` check units in a marked circle, along a line and in each player's slots. They apply the shared victory rules to Kingdoms units, save and restore eleven victory accounts and check for the end of a match. A single surviving mobile unit or matching type keeps its objective open. Only KillUnitType saves a counter. The map supplies the circle walk and the campaign supplies the victory list check.

Mission registration remains pending. If a pass line is missing its number, the mission can reuse the preceding line. The shared reader skips the incomplete key. The scenario test covers both results.

`not_implemented` prints `not implemented:` and the name, then ends the program. `not_implemented_routines()` on each group returns that group's names.

The six names in the map-script group above name routines that had no name of their own. Releasing the holder is not part of this group. Starting a match belongs with the match, not with mission rules.

`kingdoms-sim-scenario` prints how many routines still have no body, checks each group's list, and checks that a call of one of those names ends the program and names what it was given. The map-script list is empty.
