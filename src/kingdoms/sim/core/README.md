# The shared state of a Kingdoms battle

Target `oa-kingdoms-sim-core`, header `oa/kingdoms/sim/core.hpp`, namespace `oa::kingdoms::sim::core`.

An effect column requested above the water or at a corpse has no visible
effect. The call returns immediately and leaves its point untouched.

Battle operations and their tests:

- `units.hpp` and `src/units.cpp` visit finished units, fill a slot, attach motion, scale a spread, place a unit, spawn one from a message, and remove one: `walk_finished_units`, `walk_occupied_seats`, `fill_unit_slot`, `attach_unit_motion`, `prepare_placed_unit`, `unscale_spread`, `scale_spread`, `draw_scaled_spread`, `sim_place_unit`, `net_handle_unit_spawn`, and `sim_remove_unit`. Choosing a free slot multiplies a caller-owned seed by 214013, adds 2531011, and keeps bits 16 through 30.
- `walk.hpp` and `src/walk.cpp` step every seat's units (`sim_step_units_and_send_state`), apply one unit's timed effects (`sim_apply_unit_effects`), and shut one unit down (`sim_step_flagged_unit`). `unit_strength_scale`, `clear_selected_units`, and `advance_selection` belong to that step. The caller supplies a match context and resolves each reference by kind. A seat uses a unit index, while the whole-pool sweep uses a byte position. Either number can also name an unrelated definition, model, script or resource pool. The step calls the unit placement and removal, the flyer footprint steps, the order steps, the motion step, the placed-height settle and the mana step directly, with the parts `WalkWorld` gives.
- `tick.hpp` and `src/tick.cpp` read the autostop switch, sample the wind, turn one clock sample into an iteration count, step the match, pump one frame, set the ten seat modes, start a match, and time that start: `sim_read_autostop`, `sim_step_wind`, `sim_prepare_tick`, `sim_tick`, `sim_pump_frame`, `sim_apply_seat_modes`, `sim_start_match`, and `sim_time_match_load`. Match start refreshes the unit definitions, reads the mission's unit list and calls `core_init_mission_state` before refilling sight over the newly allocated unit pool.
- `mission_init.hpp` and `src/mission_init.cpp` reset the order cursor, select the map script, load the battle tables, prepare the seats and sample the clock. The match supplies the active mission, a 4,160-byte point store with a nonzero first reference, the unit pool, feature and path stores, and the ten resource pools. The view supplies `render_zero_camera_block` and the clock supplies the radar object and display time. `tick::not_implemented_routines` lists the mission operations without a routine and is empty. An interactive start supplies `missing_service` to stop on the first unavailable mission operation and report its name. The match is discarded before sight refill or a ready acknowledgement. Without `missing_service` a missing call ends the program. `kingdoms-sim-core-mission` checks the call order, progress and match bytes. `kingdoms-sim-core` exercises the script, unit pool, movement, economy, alliances and sight together.
- `seats.hpp` names the status bytes of a seat, and gives the seat lookups both games share their rules and what they read of a seat: `seat_rules`, `SeatAccess`, `HostAccess` and `AnyHostAccess`.
- `vector_turns.hpp` and `src/vector_turns.cpp` draw a scaled value, store two aim words from the tick, list units of another seat, and turn a vector.

`not_implemented` prints `not implemented:` and the name, then ends the program.

The shared generator is `oa::base::game_math::random_bounded` and `oa::base::game_math::seed_random`. The match holds the generator state. When the autostop switch is set, the tick, the frame pump, and match start pass `tick::autostop_seed` (1234) to that generator and the same value to the C runtime generator. The clock steps that runtime generator, whose one state the caller names on the clock, when a wind sample is drawn. A bound below 2 returns 0 and does not advance the state. Heading, the rotation matrix, the cross product, the high multiply, and the scaled divide are shared as well. Scaled sine, scaled cosine and pair rotation are in `oa::base::game_math` and dropping a target is in `oa::sim::unit_events`; they are shared.

`kingdoms-sim-core` checks placement, a spawn, and removal. It checks the reseed against the shared seeder, and checks that a call ends the program and names what it was given. It also checks the autostop switch, one wind sample, the iteration count, one simulation step, one frame, the ten seat modes, and match start, plus the shared generator, heading, and rotation. `kingdoms-sim-core-battle` checks the scaled draws, the aim words, the foreign-unit list, and the vector turns.

`cache.hpp` and `src/cache.cpp` carve a block from a circular buffer, measure the block that holds a slot's usable bytes, rebuild the held block, and forget a slot's blocks. A block's prefix is eight bytes on every host, and a slot holds the distance of the usable bytes from the buffer's base. The cache's owner supplies `resolve_slot`, which turns the owner word in a block into its slot: `sim_carve_cache_block`, `sim_cache_block_size`, `sim_rebuild_object_cache`, and `sim_clear_cache_user`. `kingdoms-sim-core-cache` checks them.

`commands.hpp` and `src/commands.cpp` add mana up to the cap, spend mana when covered, recharge and apply the cloak cost, set veteran levels on the current selection, store a wind command, copy a unit definition's key, and snap the live game speed: `util_add_clamped_to_cap`, `util_spend_if_covered`, `sim_tick_mana_and_cloak`, `sim_set_selected_experience`, `sim_command_set_wind`, `sim_copy_unit_def_name`, and `sim_snap_game_speed`. `kingdoms-sim-core-commands` checks them.

`phases.hpp` and `src/phases.cpp` draw a weight index, reset and roll the phase clock, accumulate cycle deltas, sample and peak the history, and clear seat alliances: `sim_pick_by_weight`, `sim_reset_phase_timer`, `sim_calibrate_and_roll_phases`, `sim_accumulate_phase_cycles`, `sim_phase_cycles_div_250`, `sim_phase_sample_by_count`, `sim_peak_phase_cycles_div_250`, `sim_peak_phase_sample`, `sim_reset_seat_alliances`, and `sim_clear_seat_alliance`. `kingdoms-sim-core-phases` checks them.

`remote.hpp` and `src/remote.cpp` read a remote path from a bit cursor and mark allied seats: `sim_unpack_motion_bits`, `sim_next_allied_seat`, `sim_mark_allied_team_bytes` and `sim_rebuild_alliance_rows`. `kingdoms-sim-remote` checks the path words, the mode and mark words, and the allied marks.

`session.hpp` and `src/session.cpp` apply a full unit state, report whether a hostile seat remains, store match phase 3, end a lost match, and pump one frame: `sim_apply_full_unit_state`, `sim_local_has_no_enemy`, `sim_local_unit_limit_zero`, `sim_no_active_enemy_after_warmup`, `sim_local_unit_limit_zero_after_warmup`, `sim_set_match_phase_3`, `sim_seat_plays`, `sim_end_lost_match`, and `sim_pump_match_frame`. The reader stores the build fraction by the rule both games share (`oa/sim/match_records.hpp`), keeping a stored fraction that is not a number, then continues with activity, veteran level and motion. The application writes the timing log. `kingdoms-sim-core-session` checks these routines.

`pool.hpp` and `src/pool.cpp` open the unit pool, order the ten seats, apply a kill record, clear live units and playing seats, and say when a seat's god is due. The pool size and each seat's window come from `oa::sim::unit_slots_shared`, which the other game also uses, as does the slot choice in `sim_place_unit` (an exact slot, or the free slot at the place a 15-bit draw gives); a slot here is free when its unit is not alive. `sim_remove_unit` frees a dead unit's slot and takes the unit off its owner's count with the same module's `clear_slot` and `release_from_owner`. The routines are `sim_allocate_unit_pool`, `sim_compare_seat_for_pool`, `sim_free_unit_pool`, `net_handle_unit_death`, `sim_kill_live_units_of_type`, `sim_kill_every_live_unit`, `sim_kill_units_on_playing_seats`, and `sim_once_at_marked_tick`. `kingdoms-sim-core-roster` checks them.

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

The LAN room and demo reader exclude alliance record 33, so `dispatch`
cannot call `alliance_sound` for two resolved players. Both accept mana
record 40. GiveMana and automatic sharing in Diplomacy use the same pool
transfer. A remote recipient gets a guaranteed message and returns any
overflow with one fewer hop. Playback delivers each recorded gift to its
addressed seat and leaves replies to the recording.

System messages take a separate route. During live play with units placed
and the match in phase 3, the room forwards them through
`dispatch_system_message` and `read_record`. With sending enabled,
`net_dispatch_records` takes a message from sender zero to an occupied local
seat straight to `system_message`. Fixed steps handle departures separately.

- **Player created (3).** A machine admitted before Play can still register a
  player after it. A complete header calls `join`, which seats the newcomer in
  a free seat, gives it a machine group and sends it the settings. `join`
  answers zero, and nothing follows, when no seat is free or the player is
  already seated. On the host, a newcomer whose join data holds another version
  than `version` gives is rejected.
- **Player data or name changed (0x102, 0x103).** The room keeps both notices
  from the dispatcher, so it never needs `create_seat` or `destroy_seat`. A
  battle's players bring their data in their own settings and keep the names
  they joined with. A departure uses event 5 instead.

### Match-end frame pump

`MatchEnd` opens results directly on leaving a battle or when the finish
clock is nonnegative. A resumed skirmish starts a fresh wait with mission kind
2, no restart request and quiet input. Its finish clock eventually sets the
loss bit. `sim_pump_match_frame` then calls the bound `leave_match` and
`open_end_match`. Its other branches are inactive there.

- **Timing.** An expired nonzero AutoStop would call `mapped_bytes`,
  `debug_line` and `write_timing_file`. The wait has an empty command line.
- **Restart.** A set restart word would call `mission_saved`, `mission_word`,
  `mission_apply` and `mission_restore` for kind 1. Kind 2 uses `mission_name`,
  `reload_named` and `init_seat` through `sim_apply_seat_modes`. Both call
  `set_phase`. Live restart goes through the battle menu and a fresh start,
  and the resumed finish accepts no restart command during the wait.

The live view asks `sim_end_lost_match` directly. It does nothing without the
local loss bit, and leaves at once in any battle but a network one. In a
network battle (kind 3) it waits while `host_still_connected` answers zero:
the other machines' last scores are still due. The first pass then calls
`prepare_drop` and `drop_count`. With other people still playing and sending
unblocked it asks `pending_drop`, then `drop_seat` if this machine has no
computer players. `open_drop` tells a player with computer players to stay, or
asks the player whether to watch where the host allows it. Otherwise it calls
`notify_drop` and leaves. On a later pass, once the player stops watching or
no other person plays, it calls `seat_id` and `reject_seat` for each of this
machine's computer players before `notify_drop` and the exit.
