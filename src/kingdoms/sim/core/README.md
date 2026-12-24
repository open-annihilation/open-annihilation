# The shared state of a Kingdoms battle

Target `oa-kingdoms-sim-core`, header `oa/kingdoms/sim/core.hpp`, namespace `oa::kingdoms::sim::core`.

An effect column requested above the water or at a corpse has no visible
effect. The call returns immediately and leaves its point untouched.

Battle operations and their tests:

- `units.hpp` and `src/sim-core-01.cpp` visit finished units, fill a slot, attach motion, scale a spread, place a unit, spawn one from a message, and remove one: `walk_finished_units`, `walk_occupied_seats`, `fill_unit_slot`, `attach_unit_motion`, `prepare_placed_unit`, `unscale_spread`, `scale_spread`, `draw_scaled_spread`, `sim_place_unit`, `net_handle_unit_spawn`, and `sim_remove_unit`. `units::not_implemented_routines` is empty. Choosing a free slot multiplies a caller-owned seed by 214013, adds 2531011, and keeps bits 16 through 30.
- `walk.hpp` and `src/sim-core-02.cpp` step every seat's units (`sim_step_units_and_send_state`), apply one unit's timed effects (`sim_apply_unit_effects`), and shut one unit down (`sim_step_flagged_unit`). `unit_strength_scale`, `clear_selected_units`, and `advance_selection` belong to that step. The caller supplies a match context and resolves each reference by kind. A seat uses a unit index, while the whole-pool sweep uses a byte position. Either number can also name an unrelated definition, model, script or resource pool. The step calls the unit placement and removal, the flyer footprint steps, the order steps, the motion step, the placed-height settle and the mana step directly, with the parts `WalkWorld` gives. `walk::not_implemented_routines` is empty.
- `tick.hpp` and `src/sim-core-03.cpp` read the autostop switch, sample the wind, turn one clock sample into an iteration count, step the match, pump one frame, set the ten seat modes, start a match, and time that start: `sim_read_autostop`, `sim_step_wind`, `sim_prepare_tick`, `sim_tick`, `sim_pump_frame`, `sim_apply_seat_modes`, `sim_start_match`, and `sim_time_match_load`. Match start refreshes the unit definitions, reads the mission's unit list and calls `core_init_mission_state` before refilling sight over the newly allocated unit pool.
- `mission_init.hpp` and `src/mission_init.cpp` reset the order cursor, select the map script, load the battle tables, prepare the seats and sample the clock. The match supplies the active mission, a 4,160-byte point store with a nonzero first reference, the unit pool, feature and path stores, and the ten resource pools. The view supplies `render_zero_camera_block` and the clock supplies the radar object and display time. `tick::not_implemented_routines` lists the remaining loading services. An interactive start supplies `missing_service` to stop on the first unavailable mission operation and report its name. The match is discarded before sight refill or a ready acknowledgement. Other callers retain fatal missing calls. `kingdoms-sim-core-mission` checks the call order, progress and match bytes. `kingdoms-sim-core` exercises the script, unit pool, movement, economy, alliances and sight together.
- `battle.hpp` and `src/sim-core-15.cpp` draw a scaled value, store two aim words from the tick, list units of another seat, and turn a vector.

The clock routines have bodies. `not_implemented` prints `not implemented:` and the name, then ends the program. `not_implemented_routines` on each group returns that group's names.

The shared generator is `oa::base::game_math::random_bounded` and `oa::base::game_math::seed_random`. The match holds the generator state. When the autostop switch is set, the tick, the frame pump, and match start pass `tick::autostop_seed` (1234) to that generator and the same value to the C runtime generator. The clock steps that runtime generator, whose one state the caller names on the clock, when a wind sample is drawn. A bound below 2 returns 0 and does not advance the state. Heading, the rotation matrix, the cross product, the high multiply, and the scaled divide are shared as well. Scaled sine, scaled cosine and pair rotation are in `oa::base::game_math` and dropping a target is in `oa::sim::unit_events`; they are shared. Only session kind still sits with the other game's code.

`kingdoms-sim-core` checks that the unit list is empty, then placement, a spawn, and removal. It checks the reseed against the shared seeder, and checks that a call ends the program and names what it was given. It also checks the autostop switch, one wind sample, the iteration count, one simulation step, one frame, the ten seat modes, and match start, plus the shared generator, heading, and rotation. `kingdoms-sim-core-battle` checks the scaled draws, the aim words, the foreign-unit list, and the vector turns.

`cache.hpp` and `src/sim-core-17.cpp` carve a block from a circular buffer, measure the block that holds a slot's usable bytes, rebuild the held block, and forget a slot's blocks. A block's prefix is eight bytes on every host, and a slot holds the distance of the usable bytes from the buffer's base. The cache's owner supplies `resolve_slot`, which turns the owner word in a block into its slot: `sim_carve_cache_block`, `sim_cache_block_size`, `sim_rebuild_object_cache`, and `sim_clear_cache_user`. Each of the four has a body. `kingdoms-sim-core-cache` checks them.

`commands.hpp` and `src/sim-core-05.cpp` add mana up to the cap, spend mana when covered, recharge and apply the cloak cost, negate a heading's horizontal vector, store the object-cache scale, set veteran levels on the current selection, store a wind command, copy a unit definition's key, and snap, raise, or lower the live game speed: `util_add_clamped_to_cap`, `util_spend_if_covered`, `sim_tick_mana_and_cloak`, `sim_heading_vector_negated`, `sim_set_object_cache_scale`, `sim_set_selected_experience`, `sim_command_set_wind`, `sim_copy_unit_def_name`, `sim_snap_game_speed`, `sim_raise_game_speed`, and `sim_lower_game_speed`. Each of the eleven has a body. `commands::not_implemented_routines` is empty. `kingdoms-sim-core-commands` checks them.

`phases.hpp` and `src/sim-core-11.cpp` draw a weight index, reset and roll the phase clock, accumulate cycle deltas, sample and peak the history, and clear seat alliances: `sim_pick_by_weight`, `sim_reset_phase_timer`, `sim_calibrate_and_roll_phases`, `sim_accumulate_phase_cycles`, `sim_phase_cycles_div_250`, `sim_phase_sample_by_count`, `sim_peak_phase_cycles_div_250`, `sim_peak_phase_sample`, `sim_reset_seat_alliances`, `sim_clear_seat_alliance`, and `sim_local_allied_to_seat`. All eleven have bodies. `phases_not_implemented` is empty. `kingdoms-sim-core-phases` checks them.

`remote.hpp` and `src/sim-core-08.cpp` read a remote path from a bit cursor and mark allied seats: `sim_unpack_motion_bits` and `sim_mark_allied_team_bytes`. Both have bodies. `remote::not_implemented_routines` is empty. `kingdoms-sim-remote` checks the path words, the mode and mark words, and the allied marks.

`session.hpp` and `src/sim-core-13.cpp` apply a full unit state, report whether a hostile seat remains, shut a match down, store match phase 3, and pump one frame. The eight routines are `sim_apply_full_unit_state`, `sim_local_has_no_enemy`, `sim_local_unit_limit_zero`, `sim_no_active_enemy_after_warmup`, `sim_local_unit_limit_zero_after_warmup`, `sim_shutdown_match`, `sim_set_match_phase_3`, and `sim_pump_match_frame`. Each has a body, and `session::not_implemented_routines` is empty. The reader stores the build fraction by the rule both games share (`oa/sim/match_records.hpp`), keeping a stored fraction that is not a number, then continues with activity, veteran level and motion. The application writes the timing log. `kingdoms-sim-core-session` checks these routines.

`pool.hpp` and `src/sim-core-12.cpp` open the unit pool, order the ten seats, walk a line of ground for the tallest height, apply a kill record, clear live units and playing seats, and say when a seat's god is due. The pool size and each seat's window come from `oa::sim::unit_slots_shared`, which the other game also uses, as does the slot choice in `sim_place_unit` (an exact slot, or the free slot at the place a 15-bit draw gives); a slot here is free when its unit is not alive. `sim_remove_unit` frees a dead unit's slot and takes the unit off its owner's count with the same module's `clear_slot` and `release_from_owner`. The nine routines are `sim_max_height_along_line`, `sim_allocate_unit_pool`, `sim_compare_seat_for_pool`, `sim_free_unit_pool`, `net_handle_unit_death`, `sim_kill_live_units_of_type`, `sim_kill_every_live_unit`, `sim_kill_units_on_playing_seats`, and `sim_once_at_marked_tick`. Each has a body. `pool::not_implemented_routines` is empty. `kingdoms-sim-core-roster` checks them.

## Which battle callbacks can run

### Unit walk and battle display

The match binds `water_hit` to the combat hit handler. The walk checks the
signed whole part of the unit's height every 30 ticks. At sea level or below,
a locally simulated unit takes the map's damage unless it can hover. A hit
has kind 13 and no attacker. Removal counts a loss without awarding a kill.

The remaining unbound calls have these conditions in a running match.

- `show_desktop` and `refresh_ui` require the selection refresh bit. Pool
  setup clears it and the battle leaves it clear.
- `append_timing` needs AutoStop and `write_picture` needs a positive movie
  index. Neither is set in play. The map is already available at match start,
  so the download fallback (`build_path`, `lookup_text`, `report_failure`)
  does not run.
- Selection needs `open_models`, `object_name`, `load_model` and `extent` only
  when placement has left the model missing. The `motion`, `stats`, `builder`,
  `traffic` and `path` displays require inactive diagnostic flags.
- Software spells supply no hardware effect destination for `copy_effect`,
  `step_grid` or `destroy_effect`. A custom spell with SmokeTrail can reach
  `emit_smoke`. The installed spells do not request it.
- A passenger's recursive removal normally unlinks it. The direct calls
  `detach_carried` and `reparent` require the same passenger still at the head
  of the carrier's chain after removal.

### Network battle dispatch

The LAN room's `accept` and the demo reader's `battle_takes` both exclude
alliance record 33 and mana record 40. Consequently `dispatch` cannot call
`alliance_sound` for two resolved players, and `apply_share` cannot call
`share` to return excess mana with hops left. Players can reach two stops
before a mana record is sent. Giving mana to a remote seat with GiveMana
needs `net_send_shared_resource`. Enabling automatic sharing with an ally in
Diplomacy needs `StatusHooks::give` once the pool is over half full.

System messages take a separate route. During live play with units placed
and the match in phase 3, the room forwards them through
`dispatch_system_message` and `read_record`. With sending enabled,
`net_dispatch_records` takes a message from sender zero to an occupied local
seat straight to `system_message`. Fixed steps handle departures separately.

- **Player created (3).** A third player can find a live game with space and
  press Join after the host and first guest have entered battle. Room seating
  stops at Play but the session can still issue a player ID. Adding the remote
  player posts a creation notice. On both machines a complete header calls
  `join` before checking who hosts, stopping the battle.
- **Version check.** `version` would need a successful `join`, a host simulated
  here, the local high host flag clear and 21 bytes of resolved join data.
  The LAN receiver supplies no such span. A matching length fails the data
  check and a different length takes the rejection branch directly.
- **Player data changed (0x102).** An open session can post this notice for
  a known remote, non-system player. A complete player header calls
  `create_seat` before looking up the ID and `destroy_seat` after processing
  the temporary seat. Neither is reached by the game's controls. Initial
  data travels with creation and room settings use setup record 30. No
  game action calls `engine_set_player_data`. A peer that sends this separate
  notification could reach the first call. A departure uses event 5 instead.

### Match-end frame pump

`MatchEnd` opens results directly on leaving a battle or when the finish
clock is nonnegative. The live view waits for that clock and the local loss
bit, and a LAN finish leaves the session. A resumed skirmish starts a fresh
wait with mission kind 2, no restart request and quiet input. Its finish
clock eventually sets the loss bit. `sim_pump_match_frame` then calls the
bound `leave_match` and `open_end_match`. These other branches are inactive.

- **Timing.** An expired nonzero AutoStop would call `mapped_bytes`,
  `debug_line` and `write_timing_file`. The wait has an empty command line.
- **Connection loss.** Only kind 3 with local loss calls
  `host_still_connected`. A connected host path needs `SeatInfoHooks::info_at`
  (`player_info`). The first notice calls `prepare_drop` and `drop_count`.
  With drops waiting and sending unblocked it checks `pending_drop`, then
  `drop_seat` if none is pending. A pending drop or a flagged seat calls
  `open_drop`. Otherwise it calls `notify_drop` and leaves. Once a drop is
  noted, closing the prompt or reaching zero drops can call `seat_id` and
  `reject_seat` for eligible seats with status 2 before `notify_drop` and exit.
- **Restart.** A set restart word would call `mission_saved`, `mission_word`,
  `mission_apply` and `mission_restore` for kind 1. Kind 2 uses `mission_name`,
  `reload_named` and `init_seat` through `sim_apply_seat_modes`. Both call
  `set_phase`. Live restart goes through the battle menu and a fresh start,
  and the resumed finish accepts no restart command during the wait.
