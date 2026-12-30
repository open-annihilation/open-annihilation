# Kingdoms economy

Target `oa-kingdoms-sim-economy` exposes `oa/kingdoms/sim/economy.hpp`.
The routines live in `oa::kingdoms::sim::economy::pool`.

`sim_alloc_seat_resources` uses `sim_clear_resource_block` to initialise ten
match-owned `KingdomsPlayerPool` records. Each `KingdomsPlayer::float_object`
is a one-based reference. The extra player record gets no pool. Playing
seats initialize their sight grids and squads through `sim_init_seat_grids`
before the default AI profile runs.

`sim_roll_resource_sample` settles the balance and saves one tick of level,
production and demand. The three `sim_sum_sample_column_*` functions use the
oldest 29 of 30 samples for mean level and per-second rates. They sum in
order in double precision, then multiply by a single-precision scale.

`sim_transfer_seat_resource` charges gifts to demand. Local recipients above
their cap return the excess. Occupied remote recipients require a sender in
`ShareHooks` and keep their local copy of the balance unchanged.

`kingdoms-sim-economy` checks the pool bytes, sample figures, gifts and
setup order. It substitutes the grid initialiser. `not_implemented()` is empty.
