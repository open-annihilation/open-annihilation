# How Kingdoms units move

Target `oa-kingdoms-sim-movement`, header `oa/kingdoms/sim/movement.hpp`, namespace `oa::kingdoms::sim::movement`.

`flyers.hpp` and `src/flyers.cpp` hold the flying footprint. `sim_step_flyers_second` stamps one flying unit's footprint onto the map plots. `sim_step_flyers_first` clears that footprint or rebuilds it from the flyers that still cover the saved cells. `flyer_track_holds` reports whether a unit's track list contains a slot. The list holds seven slots. A count of minus one means it overflowed, and a saved cell of `0xd8f1` means the footprint is not on the map. A plot holding `0xffff` means too many flyers covered that cell. The choice among the flyers on one cell uses the shared generator. Append and remove on the track list are the calls `track.hpp` declares. The unit window is the map module's `UnitWindow`. A plot outside the plot array, a missing unit window, a definition that does not resolve, a missing generator state and a list entry past the seventh end the program with the routine's name, `: missing ` and the part, for example `sim_step_flyers_first: missing unit window`. `not_implemented_routines()` names `path_sift_heap_down`, `path_grow_node_heap`, `sim_damp_and_bank` and `sim_step_flyer_velocity`. `not_implemented` prints `not implemented:` and the name, then ends the program.

`path_grids.hpp` holds the shoreline samples and the path grids. `sim_build_class_paths` builds one shoreline sample for each of the ten start positions and appends it, then gives every movement class that has a name a path grid for the map. `sim_refresh_movement_classes` refreshes each of those classes. A start position is a horizontal 16.16 word, a height, and a vertical 16.16 word. A shoreline sample is a live byte, the sample's tile, and twenty-four shore tiles.

`sim_build_class_paths` calls six hooks, and each one must be set. An unset hook ends the program and names itself.

- `start_position` looks up one numbered start position on the mission. Any nonzero return means the position is present.
- `clear_sample` clears one shoreline sample: the live byte becomes zero and the bytes after it become `0xff`.
- `shore_slot` walks one shoreline direction. Only the low eight bits of its return accept the tile it writes.
- `allocate_path_grid` allocates one class's path grid for the map's width and height. It is called on that class.
- `fill_path_grid` fills that grid from the map plots. It is called on that class.
- `refresh_move_class` refreshes one live class from the shoreline samples. It is called on that class. `sim_build_class_paths` makes this call only when the match has no mission script. `sim_refresh_movement_classes` makes it for every live class.

The samples built from start positions are one list. The owner provides storage for ten samples, one per start position, and `sim_build_class_paths` appends those ten in the routine: it stores the sample at the count, then adds one. An append into a full list names that list and ends the program. ? The other list is the shoreline samples map-object placement appends and the build-candidate search reads. Placement is `net_place_map_object`, which belongs to the features module. It appends one sample for a feature whose sacred-site value is nonzero, and it does not place a second feature on a cell that already holds one, so that list is at most the map's cell count. The features module should confirm the bound. `sim_build_class_paths` does not append to that list. It walks the samples already there and refreshes each shore slot, reading the count again for every sample and the storage again after every shore walk.

Path slots, squad size and carry links are not called from this module. `SearchHeap::allocate_slot` is in `src/sim/ground-orders`. `squad_size` is in `src/sim/ai`. `Match::set_carry_link`, `Match::apply_carry_link` and `Match::link_carried_unit` are in `src/sim/match-runtime`. Each of those modules is tagged for one game and written on that game's records, so this module cannot include them until they move to a module both games use and take the records as a parameter. The carry record's length is already stored by transport. This module adds no value of its own for those calls.

`flyer_track_holds` reads one unit's track list. The desktop refresh after a carry change belongs to the heads-up display.

`grades.hpp` grades a movement-class rectangle, tests whether a footprint can stand, links a unit to a grid cell, and stores navigator goals. An open cell with no road grades 6. A road can keep 7. A blocking feature that decays grades 1, and one that does not decay rejects the rectangle. A gate on an open mark grades 3. The grade window is cleared one cell west and north of the origin, then one grade is stored for each cell of the rectangle. A navigator with no goal and no new goal is left as it was. Binding a goal sets the third flag bit. A local flyer sets the low bit of the flag stored in its point bytes. `kingdoms-sim-move-grade` checks those grades, the footprint test, the grid links and the navigator goals.

`kingdoms-sim-movement` checks the track-list scan, the cells a footprint writes, the draw that picks one flyer, and that an unset hook or a missing plot ends the program and names it.

`kingdoms-sim-path-grids` checks the ten start lookups in order, the packed tiles (including a position west of the origin), the cleared sample, which shore walks are stored, the progress quotients and the final 100, that a shore walk which moves the map-object list is still followed, that a full start list ends the program and names the list, and that each unset hook ends the program and names itself.

`vtol_goal.hpp` holds one flying goal. `sim_pick_goal_heading` writes the heading that goal asks for: toward the target's sweet spot, the target's own heading, or the heading stored on the goal. `sim_unit_reaches_goal` reads the goal's point and reports whether the unit is inside it. A goal that carries its own radius uses that radius and ignores the target, the heading and the height. Otherwise the horizontal distance must be at most half a world unit, and the goal can also require a target, a matching heading and a height within one world unit. The horizontal distance is rounded at 53-bit precision.

`VtolGoal` carries two 32-bit links. The caller supplies the units they name. A missing unit ends the program when a call needs to read it. On the sweet-spot path, `sim_pick_goal_heading` calls `sweet_spot`, then stores the low sixteen bits of `sim_heading_between_points` from the steered unit to that point. `sim_unit_reaches_goal` always calls `goal_point`. An unset hook ends the program and names itself.

- `goal_point` writes the goal's point before the distance is measured.
- `sweet_spot` writes the target's sweet spot. The sweet-spot query binds it once piece queries are usable by both games.

`kingdoms-sim-vtol-goal` checks the link positions, heading direction, distance rounding at the radius, the half-unit boundary and wrapped differences. It also checks the messages for missing units and unset hooks.

`track.hpp` holds coordinate steps, the seven-slot track list, a carry link and a drop, and the heading between two points. `util_step_toward` moves one coordinate toward another by a step and stops on the target. `util_step_coord_pair` steps both halves of a packed pair by the low sixteen bits of the step, wrapping each half. `util_max_axis_delta` is the larger absolute difference of the two halves. `util_step_pair_closer` replaces a stored pair with a step from the farther of two other pairs toward the nearer. `util_octant_from_signs` is the direction word for the signs of those halves; the high bits of the vertical difference stay in the word. `sim_push_track_slot` appends a slot and `sim_remove_track_slot` takes one out. `sim_heading_between_points` is the heading from one point to another, using x and z. `sim_heading_or_keep` keeps a supplied heading when the points share x and z.

`sim_link_carried_unit` sends a carry link for a live unit whose carrier is empty or already this owner. `sim_drop_carried_if_clear` sends one with a null parent when that unit is carried here and its footprint can sit on its cell. The owner is the unit the script machine's piece table names. That piece table is not a named field yet, so the caller passes the unit and the identity the carrier word is compared with.

Those two routines call hooks. An unset hook ends the program and names itself.

- `send_carry_link` sends the link. The send keeps the low eight bits of the piece and the mode, and the whole flag word. `Match::set_carry_link` binds this once carry links are usable by both games. They are not, so this module does not call it.
- `test_move_cells` tests the child's footprint. Any nonzero return lets the drop send. The footprint test binds this. It is not declared yet.

`kingdoms-sim-steps` checks the steps, the track list, the carry calls and the headings, including a wrapped coordinate, a closed track list and a half turn. It also checks that a short unit pool ends the program and names the pool, and that each unset hook ends the program and names itself.

`goals.hpp` holds a circle goal, a ring goal, a rectangle goal and an airborne goal. A circle stores a cell, a radius and a scaled square. A ring stores a cell, an inner radius, an outer radius and the scaled square of that outer radius. A rectangle stores four edges. An airborne goal stores flags, three shorts, a range, a held unit, a link, a position and a tail word. A circle contributes one cell. A ring contributes sixteen cells. A rectangle contributes the cells on its border. A full store names the list and ends the program.

Loading and saving call the save cursor. An unset hook ends the program and names the hook. Packing an airborne goal calls the bit writer, and unpacking one calls the bit reader. Building or loading an airborne goal calls the unit link. Loading one also calls the unit resolver. A ring's world point calls `sim_heading_between_points`. The save cursor, the bit packer, the unit link and the unit resolver are not declared for both games yet, so this module does not call them.

`kingdoms-sim-nav-goals` checks the cells, the distances, the border, the sixteen ring samples, the packed records and the airborne flags, including a wrapped cell gap, a radius of 30001, a negative inner radius and an index of 0. It also checks that each unset hook and a full cell list end the program and name themselves.

`path_nav.hpp` holds a waypoint path, a remote path of three points, and a flying navigator. `path_init_path_navigator` masks the marks and zeroes the count and the stamp. `path_store_waypoints` copies up to 64 pairs, or clears the stored mark when the count is zero. `path_note_path_active` adds or removes the path from that seat's active-path count. The count list has one entry per seat; an index past the last seat names `active_path_counts` and ends the program. `path_toggle_nav_bit` sets or clears the held mark, and sets the changed mark only when the held mark changes. `path_drop_waypoint_prefix` slides the pairs down. `path_expand_waypoints` writes 16.16 triples. `path_poll_path_goal` asks the goal, advances when the second point is within a squared distance of 25, and arms the path when its wait ends. The remote path has the same expand and drop, without marks. `path_clear_dword` stores zero through its argument. `path_copy_remote_dword` copies the remote path's copied word. `path_init_vtol_navigator` copies the unit position and heading when the unit is present, and `path_copy_vtol_pose` copies those words back out.

Construction calls `path_init_navigator`, which stores the unit's slot and clears the goal. A unit with no slot ends the program and names the navigator unit. A stored count of zero calls `goal_accepts`, and a reject calls `sim_or_child_flag` through the navigator's mark. The poll calls `goal_accepts`, and a goal that accepts calls `sim_or_child_flag` and `goal_finished`. A goal that is finished calls `path_bind_goal`. An unset goal hook or an unset mark ends the program and names the call. The waits draw through `random_bounded`. A count of zero reads the unit slot as a pair. Becoming active clears the low four bits of the unit's `flag_tail`.

`kingdoms-sim-path-nav` checks the marks, the 64-pair cap, the seat counts, the slide, the expanded triples, arrival at 25 and at 26, each wait, and that each unset hook and a full active-path list end the program and name themselves.

`ground.hpp` holds the start of a flight, the pitched speed cap and steering toward a goal. `path_sift_heap_down` and `path_grow_node_heap` are the shared path heap's sift and reserve. They have no body in this module. `sim_begin_flight` clears three weapon slots, sends a carry link when the unit is carried, marks the activity, and unless suppressed plays BeginFlight and posts that name. When the low two motion bits are 1 the mode becomes 2. `sim_limit_speed_by_pitch` adds a speed change, applies the road or water scale and then mode 0x100 or 0x200, may replace the limit from terrain, and caps the speed by the pitch. The velocity follows the heading. `sim_steer_toward_goal` brakes when there is no goal, and faces the rest heading once stopped if the stop bit is set. With a goal it aims along route spans 2 and 3, pulls a far aim back, and speeds up only when both square tests pass.

Those routines call hooks. An unset hook ends the program and names itself.

- `clear_weapon_busy` clears the weapon slots. The combat clear binds this.
- `send_carry_link` sends the carry link when the unit is carried. The shared send is not usable by both games yet. An unset hook ends the program and names the call.
- `toggle_activity` marks the activity. The activity toggle binds this.
- `play_and_post` plays BeginFlight on the script slot. The script player binds this.
- `post_script_event` posts that name. The script-event post binds this.
- Mode 2 is `sim_set_motion_mode` on this motion. That call also sends activity (1, 1). The match and the links are forwarded; mode 2 does not read them.
- `terrain_enabled`, `terrain_present`, `terrain_ground`, `terrain_water` and `terrain_factor` read the ground under the unit. The movement class binds them. The class word is `unit.squad_index`.
- `goal_present` and `read_route` read the goal. The goal driver binds them.
- `scaled_speed_limit` writes the scaled limit. The orders speed limit binds this.

`kingdoms-sim-move-03` checks the pitched caps, the two mode scales, a road on a second motion, the terrain samples including an empty seat and a zero ground factor, the flight calls including a suppress other than 0 or 1 and a mode bit beside other flag bits, the near and far aims, a segment of one world unit, a turn whose road bit is on the unit's motion, and that a missing record and each unset hook end the program and name themselves.

`class_motion.hpp` holds one unit's motion, the packed grid beside a movement class, and one step of a unit that is carried or standing on the ground. `sim_damp_and_bank` waits on `air_attitude` (tier `totala`): the attitude must take a unit and a motion as parameters, and the game supplies the vertical term. `sim_set_motion_mode` stores the low two flag bits from the flag word read after the activity send. Mode 1 waits on that attitude step before the send. `sim_speed_percent` and `sim_signed_speed_percent` are percentages of the unit's speed limit. A road or water bit on the motion the unit names scales that limit. `sim_turn_rate_percent` is a percentage of the turn rate. `sim_set_move_rate` stores a band in flag bits 2 and 3 and starts MoveRate when the band changes. `sim_init_motion` clears the step words and builds one navigator: a local flyer, a remote flyer, a remote ground path, or a local ground path. The two flyers store different kinds. `sim_step_motion` marks the road and the sea, steps the navigator, and then waits on the shared flight step or steers with `sim_steer_toward_goal`. `sim_step_flyer_velocity` waits on `air_flight_step`. `sim_step_carried_or_ground` follows a carrier. A free unit whose position and mode are unchanged returns, and the same cell stores the position. The block stage waits on `integrate_unattached`. A carried floater's water height is the low 32 bits of the waterline shift. A not-a-number build time counts as finished. `sim_init_movement_class` opens the depths at 10000 and -10000 and the slopes at 255. `sim_clear_movement_class` clears the carried slots and stores zero where the clear leaves a byte unspecified. `sim_clear_sample_24` clears `live`, `tile` and each shore. `sim_find_movement_class` uses `defs_movement::find`. `sim_alloc_class_grid` stores the width, the height and a marker of 0 or 1. The caller owns the grid span. `sim_lower_class_rect` lowers a rectangle of that grid. `sim_free_movement_class` clears the slot triples and leaves the name and the grid marker. The caller owns both. `sim_free_movement_classes` sets each live name to zero and replaces each grid with an empty one. `sim_stamp_unit_on_class_grids`, `sim_advance_class_windows` and `sim_restamp_stale_unit` keep each class window. The noted unit is the unit's slot in the window. The window walk starts at unit index 1.

An unset call ends the program and names itself. A missing record names the routine and the record.

- `path_init_local_vtol` and `path_init_remote_vtol` build the two flyers. `path_init_path_navigator` and `path_init_remote_path` build the ground navigators. A null offer for the chosen kind stores no navigator.
- `send_activity` sends an activity change. The orders module is not linked here, so the send stays on the hooks.
- `sim_steer_toward_goal` steers a unit that is not flying.
- `start_named_script` starts MoveRate.
- `update_sfx_occupy` stores the occupy code.
- `accumulate_phase` samples one phase. The simulation core binds this.
- `navigator_step`, `navigator_query` and `navigator_aim` are the navigator calls. The navigator binds them.
- `orders_when_due` runs a due order. The orders module binds this.
- `sample_passability` samples one class. No map routine owns this sample.
- `piece_world_position` and `piece_orientation` read a carried piece. The script module binds them.

The road and sea marks and a carried unit's cell move call the map module directly. The scaled sine, cosine and truncation call the shared math.

`kingdoms-sim-class-motion` checks the percentages of the unit's speed limit, the move-rate bands, the two flyer kinds, the class-grid nibbles, the window lags of 10 and 150, and that an unset call or a missing record ends the program and names it. The attitude step, the flight step and the ground block stage end the program and name themselves.

`load_limits` stores a missing bad water depth as the depth just read, and clears the noted unit and both window ticks. The shared loader does not do those three clears or those two bad depths.

`path_search.hpp` holds one seat's path search: the open heap, the marked grid, and the budget shared across that seat's searches. `path_mark_cell` marks a cell and sets its block bit. `path_expand_neighbor` opens a neighbor or cheapens the node already on it. `path_pop_and_expand` drops the open root and expands its neighbors. `path_trace_waypoints` walks the marked grid back to the start and stores the corners. `path_prepare_search` fills the costs from the unit and probes the goal. `path_release_search` restamps the unit and clears it. `path_release_search_if_match` does that when the goal matches. `path_budget_from_tick_age` is the budget for one seat from the tick age. `path_free_search_grid` releases the four blocks. `path_advance_seat_searches` shares one pass of that budget across the seats that have active paths.

An unset hook ends the program and names the call. A cell, a node, a heap slot or a seat index past the storage the owner gave names that list and ends the program.

`kingdoms-sim-path-search` checks the budgets, the mark bits, the neighbor costs, the pop, the stored corners, the turn and road costs, the seat shares, and that an unset hook and a full list end the program and name themselves.
