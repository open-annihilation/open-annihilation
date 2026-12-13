# Kingdoms unit scripts

Target `oa-kingdoms-sim-script`, header `oa/kingdoms/sim/script.hpp`, namespace `oa::kingdoms::sim::script`.

Six groups, each with a header, a source and a test:

- `calls.hpp` and `src/sim-script-01.cpp` name `sim_query_unit_blood` and `sim_script_turn_direction`. Neither has a signature yet. `sim_query_unit_blood` keeps a unit's blood spray. `sim_script_turn_direction` clamps a turn. `query_weapon_name` is `QueryWeapon` and `aim_from_name` is `AimFrom`: one name plus the weapon slot, where the shared calls use a name per slot. `air_occupy_code` is 5. The shared sea bands stop at 4, and an air unit would take a band.
- `machine.hpp` and `src/sim-script-02.cpp` declare no routine. Stepping a thread, moving a piece and saving a thread are the shared script machine. `thread_count` is 16. The shared machine runs 8. Seven instructions are named here and the shared stepper does not run them: shift left, arithmetic shift right, signed remainder, play sound, mission command, a piece and a string, and a piece query.
- `values.hpp` and `src/sim-script-03.cpp` declare no routine. Reading and writing unit values 1 through 20 is the shared unit-value code. `last_unit_value` is 46.
- `program.hpp` and `src/sim-script-06.cpp` declare no routine. Loading a script file is the shared script reader. `script_version` is 6. The reader's default is the other game, so a Kingdoms file is read only when the caller asks for it.
- `pieces.hpp` and `src/sim-script-07.cpp` declare no routine. Piece position, angle and the show, cache and shade flags are the shared script host. `shadow_bit` is bit 3 of the piece flag word. The shared host ignores that call.
- `wind.hpp` and `src/sim-script-08.cpp` declare no routine. `wind_change_name` is `WindChange`. The shared call table has no such name.

SweetSpot, QueryNanoPiece and setSFXoccupy already match the shared names, so this module does not publish them again. Compiled match rules, and a mission script's own get and set, belong to the scenario module. Drawing a blood spray belongs to the hud module. Releasing a callback when its object is destroyed is the shared machine: the callback lives in the thread, and this module does not walk the threads for it.

`not_implemented` prints `not implemented:` and the name, then ends the program. `not_implemented_routines()` returns the two names. The other groups return none.

`kingdoms-sim-script` prints those two names, checks the parameters against the shared machine, the shared unit values, the shared sea codes, the shared call table and the shared script reader, and checks that a call ends the program and names what it was given.
