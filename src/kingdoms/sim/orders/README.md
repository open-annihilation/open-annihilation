# Orders given to Kingdoms units

Target `oa-kingdoms-sim-orders`, header `oa/kingdoms/sim/orders.hpp`,
namespace `oa::kingdoms::sim::orders`.

The library is the orders a Kingdoms unit is given. Twenty-three units, one
source each. Units 04 to 08 hold the computer players' squads and build
planning. 80 routines are named and have no body yet.
`not_implemented_routines()` lists them. Calling `not_implemented` prints
`not implemented:` and the routine name, then ends the program. No routine
is declared, because an order is not a pinned record.

These are already done elsewhere, so they are not declared here:

- The flag lobby join reads is a platform setting, not an order.
- A goal is a plain struct. The store of its base table is not declared.
- Aiming, range, and shots belong to combat.
- Visiting an area belongs to the map. Stepping a point and a heading belong
  to movement. A feature under a point belongs to features.
- Reading a saved field, and restoring a unit from a save, belong to persist.
- The red-black map helpers are the language runtime.
- Per-type limit text is a console command, so it is not declared here.

The engine has these for the other game's records only. Kingdoms cannot
call them yet, so they are not declared here:

- Counting carried children is `attached_child_count`. It walks the other
  game's unit record and stops after 65,535 links.
- The height a footprint test leaves is what `Match::building_site` returns
  for the other game. Reading that test's result belongs with the map.

`kingdoms-sim-orders` prints the 80 names and checks that calling
`not_implemented` ends the program and names the routine. Each unit test
prints that unit's names.
