# Kingdoms unit scripts

Target `oa-kingdoms-sim-script`, header `oa/kingdoms/sim/script.hpp`, namespace `oa::kingdoms::sim::script`.

The call group clamps a turn, places and queries pieces, packs their angles, stores the sea occupy code and flies detached pieces. The machine group configures the shared script machine. The piece group checks the owning unit's carry chain. The wind group binds the shared checksum and named script call to Kingdoms records. Loading a script file is the script reader. This module publishes the parameters below.

Six groups, each with a header, a source and a test:

- `calls.hpp` and `src/sim-script-01.cpp` clamp a turn (`turn_direction`), pack a piece's angles onto the unit (`pack_piece_angles`), answer QueryBlood with that piece's point and direction (`query_blood_point`), and store the sea occupy code (`update_sfx_occupy`), starting setSFXoccupy only when it changes. An air unit takes `air_occupy_code` (5) and does not use the sea bands. `query_weapon_name` is `QueryWeapon` and `aim_from_name` is `AimFrom`: one name plus the weapon slot.
- `machine::profile` configures the shared script machine with 16 threads, the scheduler rate, the unit value limit and eight instruction bindings. The host clears the shadow flag through `dont_shadow` and sets it through `set_piece_flag`. Sound, mission and piece hooks resolve string indices in the loaded script. The shared unit-script calls run `tick(0)` after a successful immediate start. A missing function or full thread bank returns zero through a parameterized call’s callback. The VM has no operation to detach a callback by identity.
- `values.hpp` and `src/sim-script-03.cpp` declare no routine. `last_unit_value` is 46.
- `program::cob_load_script_blob` reads versions through 6 with the shared COB reader and hashes the unchanged file bytes. Sound pairs keep their number and resolve the second word as a name. Versions 5 and 6 also read indexed strings. `cob_init_script_owner` copies the title into the owner's storage and sets up a stopped machine. `cob_alloc_script_state` binds the image for as long as it stays loaded. The machine saves the file hash and retains it, statics and piece motion on detachment.
- `pieces::cob_chain_has_id` uses the shared carry walk on `PieceMachine::unit`, `KingdomsUnit::chain` and `chain_next`. A reference is one plus the unit pool index. The walk compares each child's unsigned slot index with the whole script argument. A missing reference ends the search, and the pool size bounds a cycle. `kingdoms-sim-script` checks the first and later children, missing links and full-width comparisons.
- `wind.hpp` and `src/sim-script-08.cpp` use the shared script checksum for `scripts\<unit name>.cob` without content corrections. The loader supplies the variant lookup and keeps the file alive through the checksum. A stored hash skips the read. When both the match and the unit definition signal wind, the named call queues `WindChange` with the speed and the difference of the unsigned headings. The script waits for the next machine step.

A launch finds a free slot among 100 and carves space in the 100,000-byte cache for a request, a machine, the copied pieces and their vertex room. A full pool or a failed carve leaves the unit unchanged. The root can take its children with it. The box uses model vertices across the original tree, starting at the first transformed vertex. Each tick checks expiry, sea and ground in order. The shared pool stores one tick less than requested because it tests the count before decrementing. A spent piece drops its emitter and releases both surfaces before the slot clears. Pieces never bounce.

A piece starts at its model offset plus its script translation. Each parent turns that point and adds its own offset and translation. The root parent adds the unit's angles. The model position reverses Z before the world position adds the unit's coordinates. A piece box starts at the origin and grows around the transformed vertices. Its centre uses all three coordinates as given.

QueryWeapon selects a piece when the caller supplies a negative index. AimFrom falls back to QueryWeapon only for an answer of -1. Both scripts receive the weapon slot as a byte in their second argument. SweetSpot returns the world centre of the selected piece's box. QueryNanoPiece returns the selected piece's world position.

Compiled match rules, and a mission script's own get and set, belong to the scenario module. Drawing a flying piece belongs to the model presenter. A callback lives in the thread.

`not_implemented` prints `not implemented:` and the name, then ends the program. The list `not_implemented_routines` names ten pending piece operations. The shared machine delegates piece state to its host. It has no piece table binding or shadow read. The Kingdoms host still needs to read the individual flag bits, update angles and flags, and invalidate cached transforms. The shadow argument sets bit 3 (`shadow_bit`) for 1 and clears it for 0. An unset call hook ends the program the same way and names the call.

`kingdoms-sim-script` checks the published parameters, checks version 6 and the reader's default, checks turns, positions, angles, piece queries and sea occupancy, checks subtree walks, launch, flight and release, and checks that an unset call ends the program and names what it was given.

`kingdoms-sim-script` also checks name lookup, thread allocation, immediate and deferred calls, synchronous queries, scheduling, the instruction bindings, piece motion and the 16-thread save layout.
