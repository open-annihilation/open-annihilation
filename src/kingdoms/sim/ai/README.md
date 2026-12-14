# Kingdoms computer players

Target `oa-kingdoms-sim-ai`, header `oa/kingdoms/sim/ai.hpp`, namespace `oa::kingdoms::sim::ai`.

## Where the computer player's code is

This module loads the computer-player profile and lists the routines still to implement. The squad table and seat commands live here. Other modules handle the following parts of computer play.

- `sim-orders-04`, `sim-orders-05`, `sim-orders-06`, `sim-orders-07` and `sim-orders-08` (78 routines) are the computer player: the squad objects, the builder tick, build sites, the build queue and the per-player record's readers. They stay in `src/kingdoms/sim/orders`. The build queue is `sim-orders-07`. The seat step and the squad tick call it. The readers are `sim-orders-08`. One of them is the only caller of the count refresh.
- `sim-orders-25` holds five routines of this player, including the deleting destructor.
- `sim-orders-27` holds two routines of this player.
- `sim-map-02` constructs the per-seat record. It calls the build-grid seed and the per-definition reset.
- `console-04` holds the profile's weight and limit commands, the only callers of those two loops.
- `console-01` sets the flag that says the profile matches the plan before each downloadable pass.
- `runtime-06` holds the profile lexer. It has no row of its own. It returns 0 at the end of the text or at a NUL.
- `audio-03` is the limit test (a limit of -1 passes, otherwise the count is below the limit). Only the live-unit query calls it.

Two routines have rows here and no name, so they are not registered. Their unit is not assigned yet. The live-unit query returns 1 unless the seat is below 10 and `units_live` is set, then asks the limit test. The type count returns the signed short of all live units of that type, and 0 for index 0 or an index at or above `unit_def_count`.

## What this module names

Three groups, each with a header, a source, and a test:

- `profile.hpp` and `src/sim-ai-01.cpp` provide `profile::sim_load_default_ai`. It uses `oa::sim::ai_shared::profile_order` over `KingdomsGame::players`. The mission profile falls back to `ai\default.txt`. Even if both loads fail, every occupied computer seat gets its weight pass followed by its limit pass. `ProfileHooks` supplies the mission string, borrowed file bytes, console commands and both passes. The land and water margins are 6 and 9 cells. Grid seeding still needs a body that accepts these margins and this game's seat record.
- `knowledge.hpp` and `src/sim-ai-02.cpp` name `sim_step_ai_seat`, `sim_clear_flagged_squads`, `sim_def_side_count`, `sim_def_side_limit`, `sim_refresh_ai_counts`, `sim_command_create_squad`, `sim_command_select_squad`, `sim_command_add_squad`, `sim_load_ai_names`, `sim_number_ai_seats`, `sim_init_ai_reader`, `sim_read_ai_token`, `sim_read_ai_int`, `sim_report_ai_parse_error` and `sim_alloc_squads`. None has a signature yet. The per-definition reset is `oa::sim::ai::reset_tables`. It still takes the other game's records, it adds the builder weight from a builder flag rather than from a build list, and it does not clear the second count table or the live-unit total, so this module does not call it. The threat score, the build priority, the weight and limit loops, the downloadable passes, the live counts and the squad tick are the same shape in the other game and still take that game's records, so this module does not call them either.
- `squads.hpp` and `src/sim-ai-04.cpp` manage the 100 squad records shared by human commands, computer players, orders and unit updates. `sim_init_squad_record` prepares one record and `sim_free_squads` drops the lists and detaches the table. `sim_assign_unit_squad` replaces a departing unit with the last member, appends to a positive destination and tells the motion navigator when required. The seat supplies bounded storage for the lists. The movement owner supplies the navigator notification.
- Slots 1 through 99 have eight values (`sim_set_squad_dword`, `sim_squad_dword`), a formation word (`sim_squad_field`) and an occupancy mark (`sim_set_squad_mark`). Changing the mark sets the dirty word. Slot zero participates in setup and release but holds no members.

`not_implemented` prints `not implemented:` and the name, then ends the program. `not_implemented_routines()` on each group returns that group's names. The profile group lists `ai_seed_patrol_offsets` for build-grid seeding. The squad group returns an empty list.

Two camera commands belong with the view. Releasing a span of counted strings, and the deleting destructor of the path navigator, are the compiler's. The path search object and the path navigator belong with movement. The ground-unit filter belongs with orders.

`kingdoms-sim-ai` checks the mission profile, the fallback, missing files, seat selection and pass order. It also checks the pending names, both grid margins and the diagnostics for a missing routine or required call. It checks squad record bytes, list membership and order, notification conditions and the bounds of the table and its values.
