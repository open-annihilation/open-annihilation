# Kingdoms unit scripts

Target `oa-kingdoms-sim-script`, header `oa/kingdoms/sim/script.hpp`, namespace `oa::kingdoms::sim::script`.

The call group clamps a turn, places and queries pieces, packs their angles, stores the sea occupy code and flies detached pieces. The machine group configures the shared script machine. The values group reads and writes unit and piece state. The piece group checks the owning unit's carry chain. The wind group binds the shared named script call to Kingdoms records.

Seven groups, each with a header, a source and a test:

- `binding.hpp` and `src/binding.cpp` load the definition's geometry and COB image once. A unit gets its own machine and model. `pieces::cob_bind_script_object` links the model before `Create` starts. A missing or rejected script leaves the model attached and the script link clear, and every later call on that unit starts nothing. A missing or rejected model gives the type the match's empty geometry, one piece with nothing to draw.
- `calls.hpp` and `src/calls.cpp` clamp a turn (`turn_direction`), pack a piece's angles onto the unit (`pack_piece_angles`), answer QueryBlood with that piece's point and direction (`query_blood_point`), and store the sea occupy code (`update_sfx_occupy`), starting setSFXoccupy only when it changes. An air unit takes `air_occupy_code` (5) and does not use the sea bands. A weapon query calls `QueryWeapon` or `AimFrom` with the weapon slot.
- `machine::post_script_event` looks up a named unit event and submits the index, even when absent, through the order queue’s script sender with no arguments.
- `machine::profile` configures the shared script machine with 16 threads, the scheduler rate, the unit value limit and eight instruction bindings. The host clears the shadow flag through `dont_shadow` and sets it through `set_piece_flag`; a piece the model does not have is passed over. Sound, mission and piece hooks resolve string indices in the loaded script. An immediate start runs one step at once, through `machine::step_scripts`. A missing function or full thread bank returns zero through a parameterized call’s callback. The VM has no operation to detach a callback by identity.
- `machine::step_scripts` and `machine::query_script` run a unit's scripts for a match. The original has no limit on them. Here one step runs at most `step_instructions`, and once all units' scripts have run `tick_instructions` in a tick each step is held to `least_instructions`, which no installed script reaches. `Allowance` counts instructions and no time, so every machine and every replay ends the same script at the same place. A script that runs past the limit, or that holds an instruction the machine cannot run, ends alone.
- `values::cob_query_unit_value` and `values::cob_set_unit_value` use the shared script dispatch. The match supplies the unit and definition tables, the running machine's pieces, motion links and the veteran level service. GET includes wind, heading, movement, piece angles and offsets, and the order bits up to selector 46. SET changes weapon flags and machine state. A weapon slot or piece number comes from the script as it stands: SET passes over a slot the unit does not have, and GET answers zero for a piece it does not have. Every SET marks the unit, even for an unknown selector. A yard request checks clearance before changing the bit, stamping the footprint and notifying movement.
- `values::cob_read_static_var`, `values::cob_write_static_var` and `values::cob_read_script_short` use the shared piece operations. A changed translation clears the piece marker and requests a refresh. Cached pieces also invalidate the machine's transforms.
- `program::cob_load_script_blob` reads versions through 6 with the shared COB reader and hashes the unchanged file bytes. Sound pairs keep their number and resolve the second word as a name. Versions 5 and 6 also read indexed strings. `cob_init_script_owner` copies the title into the owner's storage and sets up a stopped machine. `cob_alloc_script_state` binds the image for as long as it stays loaded. The machine saves the file hash and retains it, statics and piece motion on detachment.
- `pieces::cob_chain_has_id` finds the carrier by the one-based slot in `PieceMachine::unit`. Each carry link (`KingdomsUnit::chain` or `chain_next`) stores `unit_array_begin + index * sizeof(KingdomsUnit)`. The shared walk uses `map::carried_unit_slot` to recover that index. The walk compares each child's unsigned slot index with the whole script argument. A zero, misaligned or out-of-pool link ends the search, and the pool size bounds a cycle. `kingdoms-sim-script` checks the first and later children, missing links and full-width comparisons. `kingdoms-sim-script-host` asks about two passengers and a unit outside their chain.
- `wind.hpp` starts the script of a wind change. When both the match and the unit definition signal wind, the named call queues `WindChange` with the speed and the difference of the unsigned headings. The script waits for the next machine step.

The script and the world renderer share one packed `FlyingPool` for explosions, cache state, flying pieces and the preview. The pool stores a cursor relative to the match, while each flying slot holds a distance into the cache. A launch finds a free slot among 100 and carves space in the 100,000-byte cache for a request, a machine, the copied pieces and their vertex room. A full pool or a failed carve leaves the unit unchanged. The root can take its children with it. The box uses model vertices across the original tree, starting at the first transformed vertex. Each tick checks expiry, sea and ground in order. The shared pool stores one tick less than requested because it tests the count before decrementing. A spent piece drops its emitter and releases both surfaces before the slot clears. Pieces never bounce.

A piece starts at its model offset plus its script translation. Each parent turns that point and adds its own offset and translation. The root parent adds the unit's angles. The model position reverses Z before the world position adds the unit's coordinates. A piece box starts at the origin and grows around the transformed vertices. Its centre uses all three coordinates as given.

QueryWeapon selects a piece when the caller supplies a negative index. AimFrom falls back to QueryWeapon only for an answer of -1. Both scripts receive the weapon slot as a byte in their second argument. SweetSpot returns the world centre of the selected piece's box, or the unit's position for a piece it does not have. QueryBlood sprays nothing for one. QueryNanoPiece returns the selected piece's world position.

Compiled match rules, and a mission script's own get and set, belong to the scenario module. Drawing a flying piece belongs to the model presenter. A callback lives in the thread.

`not_implemented` prints `not implemented:` and the name, then ends the program.

## Unit host lifetime

Keep one `UnitHost` from `unit_host.hpp` at a stable address for each occupied script slot. Construct it with the placed unit and `HostServices`, then give `cob_init_script_owner` that host and `host.hooks()`. Attach the program and set `unit.script_machine` before starting Create. Run later named calls on the same machine. Release the machine before reusing the host or model.

The match resolves the current `HostModel` from the model link and returns a `ValueWorld` with the current unit, grid, order and motion services. The host reads and writes the live model pieces in script order. Translation and angle changes clear the transform marker. A cached piece also invalidates the model picture. Visibility tests the full input before writing its low bit. Cache, shade and shadow writes always invalidate the picture. The cache instruction also refreshes the layers. Sound, mission and effect operations belong to the match. A piece number past the model's last piece reads as zero, and writes and effects on it are passed over. No installed script attaches or drops a unit, but a mod's can: the host passes the slot, the piece and the mode to the match, which links the unit through the carry link every transport uses. The match passes over a slot with no living unit, a building, a unit that carries others and a carrier that is itself carried.

`kingdoms-sim-script-host` checks all of these piece writes, the three saved flag reads and the thread bank across indexed and named calls. `kingdoms-sim-script-host-data` runs the installed ARAKING and TARNECRO scripts through Create and submits SetMaxReloadTime.

`kingdoms-sim-script` checks the published parameters, checks version 6 and the reader's default, checks turns, positions, angles, piece queries and sea occupancy, checks unit values, yard changes, subtree walks, launch, flight, release and shutdown, and checks that an unset call ends the program and names what it was given.

`kingdoms-sim-script` also checks name lookup, thread allocation, immediate and deferred calls, synchronous queries, scheduling, the instruction bindings, piece motion and the 16-thread save layout.

## Placing a unit

The match supplies `UnitEnv::calls.context` and forwards `calls.bind_script` to
`sim_bind_unit_script` with its `UnitScripts` and the placed unit. Use the writable
array behind `defs` and `def_count`, one image per definition, and one stable
slot per entry in `units` (including slot zero) through `unit_count`. Keep
the variant, scheduler rate, name scratch space and model pool with the match.
The definition number and unit slot index are zero-based. The definition's
`script` names an image, the unit's `script` names a slot, and its
`script_machine` names a model object. Each link is one-based with zero for none.

The match resolves object names from the loaded assets and supplies file access,
geometry, model construction and a persistent host for each machine. The host
can read the slot's object link during the first instruction. Reset the owner
on unit release. Keep loaded images alive until their machines are gone.
