# The shared state of a Kingdoms battle

Target `oa-kingdoms-sim-core`, header `oa/kingdoms/sim/core.hpp`, namespace `oa::kingdoms::sim::core`.

Three groups, each with a header, a source, and a test:

- `units.hpp` and `src/sim-core-01.cpp` name `sim_place_unit`, `net_handle_unit_spawn`, and `sim_step_unit`.
- `walk.hpp` and `src/sim-core-02.cpp` name `sim_step_units_and_send_state`, `sim_apply_unit_effects`, and `sim_step_flagged_unit`.
- `tick.hpp` and `src/sim-core-03.cpp` name `sim_read_autostop`, `sim_prepare_tick`, `sim_tick`, `sim_pump_frame`, `sim_start_match`, and `sim_time_match_load`.

None of the twelve has a signature yet. `not_implemented` prints `not implemented:` and the name, then ends the program. `not_implemented_routines` on each group returns that group's names.

The shared generator is `oa::base::game_math::random_bounded` and `oa::base::game_math::seed_random`. The match holds the generator state. When the autostop switch is set, the tick, the frame pump, and match start pass `tick::autostop_seed` (1234) to that generator and the same value to the C runtime generator. Nothing in the engine supplies the C runtime generator yet. A bound below 2 returns 0 and does not advance the state. Heading, the rotation matrix, the cross product, the high multiply, and the scaled divide are shared as well. Scaled sine, scaled cosine and pair rotation are in `oa::base::game_math` and dropping a target is in `oa::sim::unit_events`; they are shared. Only session kind still sits with the other game's code.

`kingdoms-sim-core` prints the twelve names, checks the reseed against the shared seeder, and checks that a call ends the program and names what it was given.
