# Classic Kingdoms

Classic Kingdoms is the engine's own computer player for Total Annihilation: Kingdoms, written in Lua. It plays exactly as the built-in computer player does: the same units join the same squads, the same orders are given with the same arguments, and every draw from the match's random stream is made on the same tick and in the same order.

It is an example and the documentation of that player. It is not the default. A seat plays Classic Kingdoms only when it is set to it, and the built-in computer player stays the player a game gets when no brain is seated. It plays Kingdoms only.

## Files

| File | What it does |
| --- | --- |
| `oabrain.yaml` | Manifest: id `classic-kingdoms`, one level, full awareness on. |
| `brain.lua` | The seat's set-up, and the four parts of every tick. |
| `lua/schedule.lua` | The countdown that takes in new units, and the squads whose time has come. |
| `lua/budgets.lua` | How many units of each class a builder squad keeps and gathers. |
| `lua/build.lua` | A builder squad's turn: work for each member, new squads, loans and armies. |
| `lua/orders.lua` | The orders of a builder squad's members: patrol, scatter, build and train. |
| `lua/place.lua` | What a builder makes, and where it goes. |
| `lua/tasks/strike.lua` | A strike squad's turn. |
| `lua/tasks/rally.lua` | The turn of the squad behind a strike squad. |
| `lua/tasks/air_patrol.lua` | A flying squad's turn. |
| `lua/retarget.lua` | The walk that chooses weapons and targets, and works the gates. |
| `lua/picture.lua` | Which enemies and allies the seat sees, and the middle of its units. |
| `lua/knowledge.lua` | Counts, limits, weights and priorities of every unit type. |
| `lua/priorities.lua` | How much the seat wants one more of every type. |
| `lua/profile.lua` | The profile's weight and limit lines. |
| `lua/squads.lua` | Where the 99 squads stand, how far they reach, and moves between them. |
| `lua/units.lua` | What the player asks of one unit and of a squad's units. |
| `lua/facts.lua` | What the player asks of a type or a weapon, read once. |
| `lua/numbers.lua` | The engine's 32-bit arithmetic and draws. |
| `lua/rules.lua` | The marks and numbers the player reads, by name. |
| `LICENSE` | The engine's licence. |
| `README.md` | This file. |

## A tick

`onTick` marks a section for each part, and a shadow compares them under those names:

1. `muster`: every three to nine ticks, units that belong to no squad join one. The first time, the seat's opening units do.
2. `builder`, `strike`, `rally`, `air-patrol` and `rest`: each squad whose time has come takes its turn, lowest number first.
3. `retarget`: the walk over finished units.
4. `picture`: the picture of the map, every seventh tick, and the counts.

The seat is set up in the pass that ends the match's loading, and plays its first turn there, as the built-in player does. A seat in a loaded game keeps the tables that the saved game holds, and draws nothing.

Kingdoms has one computer player and no difficulty, so the manifest has one level, Standard, and nothing reads it.

## How the shadow shows it

Seat this folder beside the built-in computer player with `--brain-shadow`. Before every turn of the seat the brain plays that turn on the match, and the match is put back. Then the built-in player plays it. The two logs are compared section by section: squads joined, orders with all their arguments, writes to the seat's tables, and every draw with its bound and its value. No difference means that both did the same things in the same order.

## Same behaviour in the engine

| Lua | Engine source |
| --- | --- |
| `brain.lua` | `src/kingdoms/sim/ai/src/knowledge.cpp` (`sim_step_ai_seat`), `src/kingdoms/sim/ai/src/profile.cpp` (`sim_seed_build_grids`) and `src/kingdoms/sim/orders/src/seat_orders.cpp` (`sim_init_seat_orders`) |
| `lua/schedule.lua` | `src/kingdoms/sim/ai/src/knowledge.cpp` (`sim_step_ai_seat`) and `src/kingdoms/sim/orders/src/build_queue.cpp` (`sim_assign_opening_squads`) |
| `lua/budgets.lua` | `src/kingdoms/sim/orders/src/builder_tick.cpp` (`sim_roll_squad_budgets`, `sim_init_builder_squad`) |
| `lua/build.lua` | `src/kingdoms/sim/orders/src/builder_tick.cpp` (`sim_tick_builder`, `sim_take_squad_units`, `sim_stage_squad_units`, `sim_gather_build_candidates`) |
| `lua/orders.lua` | `src/kingdoms/sim/orders/src/build_sites.cpp` (`issue_scattered_build`, `sim_seek_build_site`, `sim_issue_building_build`, `sim_gate_building_build`) |
| `lua/place.lua` | `src/kingdoms/sim/orders/src/nearby_units.cpp` (`build_type_weight`, `draw_build_entry`, `snap_build_cell`) |
| `lua/tasks/strike.lua` | `src/kingdoms/sim/orders/src/build_queue.cpp` (`sim_tick_build_queue`, `sim_aim_builder_weapon`) |
| `lua/tasks/rally.lua` | `src/kingdoms/sim/orders/src/build_queue.cpp` (`sim_tick_backup_squad`) |
| `lua/tasks/air_patrol.lua` | `src/kingdoms/sim/orders/src/build_queue.cpp` (`sim_tick_vtol_squad`) |
| `lua/retarget.lua` | `src/kingdoms/sim/orders/src/build_queue.cpp` (`sim_retarget_finished_units`) and `src/kingdoms/sim/orders/src/builder_squads.cpp` (`sim_react_to_nearby_unit`, `sim_activate_gate`) |
| `lua/picture.lua` | `src/kingdoms/sim/ai/src/knowledge.cpp` (`sim_bucket_live_units`) and the lists of `src/kingdoms/sim/orders/src/nearby_units.cpp` |
| `lua/knowledge.lua` | `src/kingdoms/sim/ai/src/knowledge.cpp` (`sim_count_live_by_def`, `sim_refresh_ai_counts`, `sim_reset_def_side_rows`, `sim_seat_allows_type`, `sim_below_type_limit`) |
| `lua/priorities.lua` | `src/kingdoms/sim/ai/src/knowledge.cpp` (`sim_write_build_priority`, `sim_score_weapon_defs`, `sim_bump_weapon_score`) |
| `lua/profile.lua` | `src/kingdoms/sim/ai/src/profile.cpp` (`sim_load_default_ai`) and `src/kingdoms/ui/console/src/commands.cpp` (`console_set_ai_weight`, `console_set_ai_limit`) |
| `lua/squads.lua` | `src/kingdoms/sim/orders/src/builder_tick.cpp` (`sim_nearest_squad_slot`, `sim_load_build_site`, `sim_squad_anchor_position`), `src/kingdoms/sim/orders/src/build_sites.cpp` (`build_search_radius`) and `src/kingdoms/sim/orders/src/builder_squads.cpp` (`sim_find_empty_squad_slot`, `sim_walk_builder_orders`) |
| `lua/units.lua` | `src/kingdoms/sim/orders/src/builder_squads.cpp` (`sim_unit_matches_build_class`, `sim_count_ready_builders`, `sim_sum_squad_footprint_span`, `sim_sum_squad_weapon_field`, `sim_average_squad_position`) |
| `lua/numbers.lua` | `src/base/game-math` (`random_bounded` and the wrapping arithmetic) |

The brain asks the engine for facts and gives orders through the `kingdoms` calls of [the standard](https://github.com/open-annihilation/open-annihilation/blob/main/docs/brains/oabrain-standard.md). They read records and carry out one order or one table write each. No call decides anything for the brain.

## How Classic Kingdoms is checked

`kingdoms-app-classic-kingdoms-data` seats this folder beside the built-in player in a battle and changes the battle, round after round, into the states that the computer player's own tests ask about: openings, squads of every class, budgets, sites, profiles, weapons and targets, gates, mana. Both have to do the same in every round. One case lets only the built-in player know of a change and requires the comparison to find it.

`native-kingdoms-classic` plays two battles of 6,000 ticks four ways: with the built-in player, with this folder in shadow, with the package that comes with the game in both computer seats, and with an altered installed copy, which that package replaces. The record of the world and of the random state after every tick has to be the same bytes. A copy with one decision changed is then played in shadow and has to be found.

`kingdoms-app-brain-library-data` asks every call this brain uses against a battle's records.

A brain may spend 2,000,000 instructions in a tick, and the unused part is kept for up to 30 ticks. In the battles of 36,000 ticks that the two were compared over, the largest tick took 73,192, and the bank never fell below 59,926,808 of its 60,000,000.
