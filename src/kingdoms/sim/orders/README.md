# Orders given to Kingdoms units

Target `oa-kingdoms-sim-orders`, header `oa/kingdoms/sim/orders.hpp`,
namespace `oa::kingdoms::sim::orders`.

An opening attack with slot zero asks for the active spell. In automatic
mode it uses the first equipped spell.

Unit 28 chooses commands for a selection, handles order gestures, rebinds
callbacks, checks reclaim targets, shares repairs over an area and looks up
weapon damage by unit definition. Units 22 and 28 use the same seat window
and drag rectangle. A drag replaces or toggles the selection and updates
the desktop. The resting cursor lookup is still pending.
Unit 24 applies scaled repair and regeneration through the same hit path.
The fractional health byte carries between steps. Paid repairs and
construction share the seat's demand accounting and available mana limit.

`order_store.cpp` hands out the match's order slots for every unit of this module. The
original's queues have no limit. Here spare slots hold the thousands a player may queue; when
only the slots kept for the units' own orders are left, `order_issue_built` refuses the newest.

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
pace for stragglers and marks changed paths. The formation span test checks
the three movement groups, the listed and full rosters and all five limits.

VTOL step-out scores eight headings against live tracked units and takes the
first lowest score. At the altitude limit it shares the repair order’s turn
back inside the map.

VTOL unload, evade and seek-attack orders use the order queue. A seek
collects allied ground units in map order and follows the first one.

The library is the orders a Kingdoms unit is given. Twenty-three units, one
source each. Units 04 to 08 hold the computer players' squads and build
planning. Eight named routines still need bodies. VTOL patrol and air-to-air orders are declared. Air strike and air-to-ground orders have bodies. Reclaim, reclaim inside a rectangle, standby, wander, park, and a ground guard have bodies. The ground-orders unit holds the standing, cloak, park, and ground-move orders. The builder-squad
routines and the VTOL formation orders and the landing orders are declared. Unit 26 queues
orders and handles self-destruct with the current mouse modifiers. Both lists
use the shared order scheduler and the match's order slots. The script table's
name and record lookups are not implemented yet.
Guard_NoMove refreshes armed structures before waiting. The building production and guard orders share the slot refresh. Air and ground orders use the same slot selection rule.

The squad-slot tallies are declared and implemented. Issuing a building and
seeking a site have bodies, and `build_sites.hpp` holds the module's squad
records (`SquadState`, `BuildSquad`, `BuildSquadTable`) in the game's layout. Choosing the order script for a command has a body. Unit 27 holds the seat sight grids, footprint grades, the chain mark, and order sounds. Preparing a seat initializes its schedule and win/loss ticks, clears its sight grid and allocates squads. Occupied remote seats skip local orders and the build picture. Issuing a build or a move, the drag that picks its units, and the activity bits an order sets are declared and implemented.
Builder squads read start and sacred site samples directly from movement. They compare the centre groups computed for the unit’s movement class.
Unit 25 fills a seat’s squad slots and runs the flyer build and repair orders.
Construction waits on the builder script before setting activity.
BuildingBuild places the product at the queried piece, attaches it during
construction and repeats finite or continuous runs. It shares the mobile
builder’s placement, worker rate and StartBuilding announcement.
Unit chatter uses the same message ring as self-destruct. Only live units of
the local seat post lines when chatter is enabled.
Two shared order calls are pending for name lookup and record lookup.
Build, mobile build, feature construction, and repair are declared and implemented.
Unit 07 holds the strike and VTOL squad ticks, the strike, backup and VTOL
constructors, both builder-slot searches, the high-slot search, opening squad
assignment, weapon aim and the finished-unit retarget walk. The backup squad
uses the shared rally step to rejoin its strike squad. The base helper updates its wake time.
Nearby-unit gathering, the build drawn from a seat picture, and the cell class have bodies.
The build list, standing fire order, activity callbacks and unfinished build check have bodies.
Activating an order after loading sends its existing goal to the unit's
navigator. The order keeps both its goal and its event flags.

Orders and flying goals share the watched unit's callback list. The high bit
marks a one-based goal slot on that list. Activity skips links without an
object. Losing the target detaches them too, leaving the goal alive until its
owner releases it.
Unit 20 walks the carrier's child chain to count children or total their
unsigned sizes. VTOL pickup uses the count, capped at six. Ships and aircraft
share boarding and unloading. A ship approaches within a circle and waits
for the passenger to stop. Both send carry changes through movement.
Mission orders can find a placed unit by identifier or type name, continuing
after a previous match. Unit 20 uses the shared mission reader to issue
orders, attach cargo and set standing orders, cloak and level.
Repair uses the shared damage and water depth rules after checking the unit and its seat.
Checking loading is not implemented yet.
`not_implemented_routines()` lists them. Calling `not_implemented` prints
`not implemented:` and the routine name, then ends the program. Builder
squads and the VTOL formation orders and the landing orders are declared. The order object and its queue have bodies, with order and goal stores that reuse freed slots; the shared saved-order codec records build types by unit name and resolves older numbered types, skipping downloadable definitions. The writer stores the 82-byte order, its script name and any movement goal. The reader recovers orders by script name, resolves their targets and restores flying, sliding and fixed goals. VTOL reclaim, mobile build, the piece extent, the footprint probe, and build-by-name have bodies, and that order is a pinned record.

These are already done elsewhere, so they are not declared here:

- The flag lobby join reads is a platform setting, not an order.
- Aiming, range, and shots belong to combat.
- Visiting an area belongs to the map. Stepping a point and a heading belong
  to movement. A feature under a point belongs to features.
- Reading a saved field, and restoring a unit from a save, belong to persist.
- The red-black map helpers are the language runtime.
- Per-type limit text is a console command, so it is not declared here.

The height a footprint test leaves is what `Match::building_site` returns
for the other game. Reading that test's result belongs with the map.

`kingdoms-sim-orders` prints the 13 names and checks that calling
`not_implemented` ends the program and names the routine. Each unit test
prints that unit's names.
