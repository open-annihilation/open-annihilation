# Kingdoms unit scripts

Target `oa-kingdoms-sim-script`, header `oa/kingdoms/sim/script.hpp`, namespace `oa::kingdoms::sim::script`.

The call group clamps a turn, packs piece angles, answers QueryBlood and stores the sea occupy code. The other groups name no routine. Loading a script file is the script reader. This module publishes the parameters below.

Six groups, each with a header, a source and a test:

- `calls.hpp` and `src/sim-script-01.cpp` clamp a turn (`turn_direction`), pack a piece's angles onto the unit (`pack_piece_angles`), answer QueryBlood with that piece's point and direction (`query_blood_point`), and store the sea occupy code (`update_sfx_occupy`), starting setSFXoccupy only when it changes. An air unit takes `air_occupy_code` (5) and does not use the sea bands. `query_weapon_name` is `QueryWeapon` and `aim_from_name` is `AimFrom`: one name plus the weapon slot. Nothing in this group is left without a body.
- `machine.hpp` and `src/sim-script-02.cpp` declare no routine. `thread_count` is 16. Eight instructions are published and not implemented here: a piece flag, shift left, arithmetic shift right, signed remainder, play sound, mission command, a piece and a string, and a piece query.
- `values.hpp` and `src/sim-script-03.cpp` declare no routine. `last_unit_value` is 46.
- `program.hpp` and `src/sim-script-06.cpp` declare no routine. Loading a script file is the shared script reader. A Kingdoms file is version 6, and the reader's default is the other game.
- `pieces.hpp` and `src/sim-script-07.cpp` declare no routine. `shadow_bit` is bit 3 of the piece flag word. The call's second argument is the flag: 1 sets the bit and 0 clears it.
- `wind.hpp` and `src/sim-script-08.cpp` declare no routine. `wind_change_name` is `WindChange`.

SweetSpot, QueryNanoPiece and setSFXoccupy are not published again. Compiled match rules, and a mission script's own get and set, belong to the scenario module. Drawing a flying piece belongs to the model presenter. A callback lives in the thread.

`not_implemented` prints `not implemented:` and the name, then ends the program. Every group returns none. An unset call hook ends the program the same way and names the call.

`kingdoms-sim-script` checks the published parameters, checks version 6 and the reader's default, checks the turn, the packed angles, the blood point and the sea occupy code, checks the flying-piece pool with no bounce, and checks that an unset call ends the program and names what it was given.
