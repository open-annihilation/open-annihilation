# Kingdoms computer players

Target `oa-kingdoms-sim-ai`, header `oa/kingdoms/sim/ai.hpp`, namespace `oa::kingdoms::sim::ai`.

## Where the computer player's code is

This module loads the computer-player profile and holds the squad table and the seat step. The seat step uses the orders module for opening assignments and retargeting. The match supplies the unit and squad references, the simulation random stream and the phase clock.

- The orders module holds the squad objects, the builder tick, the build sites, the build queue and the seat's build picture: `builder_squads.hpp`, `builder_tick.hpp`, `build_sites.hpp`, `build_queue.hpp` and `nearby_units.hpp`. The seat step and the squad tick call the build queue.
- Opening a seat's build picture calls `sim_seed_build_grids` and `sim_reset_def_side_rows`. The application binds that call.
- The console holds the profile's weight and limit commands. `ProfileHooks` runs them for each seat, weights first.

The profile reader handles words, numbers and punctuation. A leading minus or dot is punctuation. End of text and a NUL both give token zero.

`sim_below_type_limit` passes a limit of -1, and otherwise asks that the count is below the limit. `sim_seat_allows_type` returns 1 unless the seat is below 10 and its limit check is on, then asks that test. `sim_live_type_count` returns the signed short of all live units of that type, and 0 for index 0 or an index at or above `unit_def_count`.

## What this module names

Three groups, each with a header, a source, and a test:

- `profile.hpp` and `src/profile.cpp` provide `profile::sim_load_default_ai`. It uses `oa::sim::ai_shared::profile_order` over `KingdomsGame::players`. The mission profile falls back to `ai\default.txt`. Even if both loads fail, every occupied computer seat gets its weight pass followed by its limit pass. `ProfileHooks` supplies the mission string, borrowed file bytes, console commands and both passes. The land and water margins are 6 and 9 cells. `sim_seed_build_grids` uses the common grid calculation and eight synchronized draws.
- `knowledge.hpp` and `src/knowledge.cpp` step a seat, refresh its unit picture and counts, score build priorities, read profile tokens, load and shuffle computer names, number computer seats, and prepare and recall local squads. The order countdown resets to three through nine ticks. All 99 slots are checked every tick. The picture refreshes after seven ticks, before the count walk. The match supplies the storage for each seat's lists and tables, with one count per definition. `sim_reset_def_side_rows` initializes the profile rows and counts. Kingdoms bases the builder bonus on a build list and clears two count tables and a live total.
- `squads.hpp` and `src/squads.cpp` manage the 100 squad records shared by human commands, computer players, orders and unit updates. `sim_init_squad_record` prepares one record. `sim_assign_unit_squad` replaces a departing unit with the last member, appends to a positive destination and tells the motion navigator when required. The seat supplies bounded storage for the lists. The movement owner supplies the navigator notification.
- Slots 1 through 99 have eight values (`sim_set_squad_dword`, `sim_squad_dword`), a formation word (`sim_squad_field`, `sim_set_squad_formation`) and an occupancy mark (`sim_set_squad_mark`). Changing the mark sets the dirty word. Slot zero participates in setup and release but holds no members.

`not_implemented` prints `not implemented:` and the name, then ends the program.

The path search object and the path navigator belong with movement. The ground-unit filter belongs with orders.

`kingdoms-sim-ai` checks the mission profile, the fallback, missing files, seat selection and pass order. It also checks both grid margins and the diagnostics for a missing routine or required call. It checks order and phase timing, the four unit lists, signed counts, priority draws, profile locks and text, name loading, squad creation and selection. It checks squad record bytes, list membership and order, notification conditions and the bounds of the table and its values. `kingdoms-sim-ai-step` checks that a seat without a computer player does not run the squad countdown.
