# Orders given to Kingdoms units

Target `oa-kingdoms-sim-orders`, header `oa/kingdoms/sim/orders.hpp`,
namespace `oa::kingdoms::sim::orders`.

The library holds the orders a Kingdoms unit is given, and the computer
players' squads and build planning. Each header under
`oa/kingdoms/sim/orders/` is one group of routines.

| Header | What it holds |
|---|---|
| `order_queue.hpp` | the order object, a unit's queue, the script table and the saved orders |
| `order_pieces.hpp` | stepping the queue, self-destruct and unit chatter |
| `order_text.hpp` | mission orders in text, cargo and the checks an order makes on a unit |
| `order_commands.hpp`, `order_choice.hpp` | turning a command into an order script |
| `command_dispatch.hpp` | order gestures, repairs over an area and damage by unit definition |
| `issue_orders.hpp` | issuing a build or a move, the drag that picks its units, activity bits |
| `ground_orders.hpp` | standing, waiting, cloak, park and ground moves |
| `chase_orders.hpp` | Attack_Chase, Attack_Melee and Suppress |
| `reclaim_orders.hpp` | reclaim, resurrect, stand by, wander and the ground guard |
| `construction_orders.hpp` | build, mobile build, raising a feature and repair |
| `vtol_build.hpp`, `vtol_flight.hpp`, `vtol_formation.hpp` | the flyers' reclaim, build, unload, evade, seek-attack and formation orders |
| `landing_orders.hpp`, `air_patrol.hpp`, `air_strike.hpp` | landing, pickup, patrol, air-to-air, air strike and air-to-ground |
| `flying_goal.hpp`, `placement.hpp` | flying and sliding goals, footprint tests and squad orders |
| `formation_span.hpp`, `order_reach.hpp`, `squad_slots.hpp` | squad centres, areas, limits and tallies |
| `builder_squads.hpp`, `builder_tick.hpp`, `build_sites.hpp`, `build_queue.hpp`, `nearby_units.hpp` | the computer players' squads, build sites and retargeting |
| `seat_grids.hpp`, `seat_orders.hpp` | a seat's sight grid, its order slots, and the flyers' build and repair |

An opening attack with slot zero asks for the active spell. In automatic
mode it uses the first equipped spell.

A drag replaces or toggles the selection and updates the desktop. Command
gestures and issued orders use the same seat window and drag rectangle.
Scaled repair and regeneration use the same hit path. The fractional health
byte carries between steps. Paid repairs and construction share the seat's
demand accounting and available mana limit.

`order_store.cpp` hands out the match's order slots for every order here. In
Kingdoms a queue has no limit. Here spare slots hold the thousands a player may
queue; when only the slots kept for the units' own orders are left,
`order_issue_built` refuses the newest.

A flying builder raises a feature with `sim_order_vtol_resurrect`. It chooses, pays and
places as the order on foot does, and circles as the other flying workers do:
`air_circling_point` picks the next point of the circle for all of them.

`air_goal_at_point` shares the order queue's bounded slots with build, repair and
feature reclaim. Unit links on flying goals use the same list insertion as orders.

`flying_goal.hpp` builds the linked and sliding goals and sets altitude,
bearing and arrival radius. The sliding goal advances once per position
request. Its heading and arrival queries leave the point in place.
The orders use the same flying goal as movement and the map.
`placement.hpp` handles the sliding goal's saved and network forms, footprint
and cursor checks, visible reclaim points, squad orders and ground tallies.
`formation_span.hpp` rebuilds squad centres and footprint areas, limits the
pace for stragglers and marks changed paths. Its test checks the three movement
groups, the listed and full rosters and all five limits.

VTOL step-out scores eight headings against live tracked units and takes the
first lowest score. At the altitude limit it shares the repair order's turn
back inside the map.

VTOL unload, evade and seek-attack orders use the order queue. A seek
collects allied ground units in map order and follows the first one.

Both of a unit's lists use the shared order scheduler and the match's order
slots. Self-destruct reads the current mouse modifiers.
Guard_NoMove refreshes armed structures before waiting. The building production
and guard orders share the slot refresh. Air and ground orders use the same slot
selection rule.

`build_sites.hpp` holds the module's squad records (`SquadState`, `BuildSquad`,
`BuildSquadTable`) in the game's layout. Preparing a seat initializes its
schedule and win/loss ticks, clears its sight grid and allocates squads.
Occupied remote seats skip local orders and the build picture.
Builder squads read start and sacred site samples directly from movement. They
compare the centre groups computed for the unit's movement class.
Construction waits on the builder script before setting activity.
BuildingBuild places the product at the queried piece, attaches it during
construction and repeats finite or continuous runs. It shares the mobile
builder's placement, worker rate and StartBuilding announcement.
Unit chatter uses the same message ring as self-destruct. Only live units of
the local seat post lines when chatter is enabled.
The backup squad uses the shared rally step to rejoin its strike squad. The
base helper updates its wake time.
Activating an order after loading sends its existing goal to the unit's
navigator. The order keeps both its goal and its event flags.

Orders and flying goals share the watched unit's callback list. The high bit
marks a one-based goal slot on that list. Activity skips links without an
object. Losing the target detaches them too, leaving the goal alive until its
owner releases it.
`order_text.hpp` walks the carrier's child chain to count children or total
their unsigned sizes. VTOL pickup uses the count, capped at six. Ships and
aircraft share boarding and unloading. A ship approaches within a circle and
waits for the passenger to stop. Both send carry changes through movement.
Mission orders can find a placed unit by identifier or type name, continuing
after a previous match. They use the shared mission reader to issue orders,
attach cargo and set standing orders, cloak and level.
Repair uses the shared damage and water depth rules after checking the unit and
its seat.

The order object and its queue have order and goal stores that reuse freed
slots. The shared saved-order codec records build types by unit name and
resolves older numbered types, skipping downloadable definitions. The writer
stores the 82-byte order, its script name and any movement goal. The reader
recovers orders by script name, resolves their targets and restores flying,
sliding and fixed goals.

The battle desktop supplies the cursor and the script lookup as
`DispatchHooks::cursor` and as the `script_id` calls.
`not_implemented` prints `not implemented:` and the routine name, then ends the
program.

Aiming, range and shots belong to combat. Visiting an area belongs to the map.
Stepping a point and a heading belong to movement. A feature under a point
belongs to features. Reading a saved field and restoring a unit from a save
belong to persist.

`kingdoms-sim-orders` checks that `not_implemented` ends the program and names
the routine. Each header has a test of its own, such as
`kingdoms-sim-orders-ground-orders`; `kingdoms-sim-orders-seat-and-vtol` covers
`seat_orders.hpp`.
