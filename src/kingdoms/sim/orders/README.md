# Orders given to Kingdoms units

Target `oa-kingdoms-sim-orders`, header `oa/kingdoms/sim/orders.hpp`,
namespace `oa::kingdoms::sim::orders`.

Unit 28 chooses commands for a selection, handles order gestures, rebinds
callbacks, checks reclaim targets, shares repairs over an area and looks up
weapon damage by unit definition. Units 22 and 28 use the same seat window
and drag rectangle. A drag replaces or toggles the selection and updates
the desktop. Scaled repair and the resting cursor lookup are not implemented.

`flying_goal.hpp` builds the linked and sliding goals and sets altitude,
bearing and arrival radius. The sliding goal advances once per position
request. Its heading and arrival queries leave the point in place.
The orders use the same flying goal as movement and the map.
`placement.hpp` handles the sliding goal's saved and network forms, footprint
and cursor checks, visible reclaim points, squad orders and ground tallies.
`formation_span.hpp` rebuilds squad centres and footprint areas, limits the
pace for stragglers and marks changed paths. The formation span test checks
the three movement groups, the listed and full rosters and all five limits.

VTOL unload, evade and seek-attack orders use the order queue. A seek
collects allied ground units in map order and follows the first one.

The library is the orders a Kingdoms unit is given. Twenty-three units, one
source each. Units 04 to 08 hold the computer players' squads and build
planning. 18 routines are named and have no body yet. VTOL patrol and air-to-air orders are declared. Air strike and air-to-ground orders have bodies. Reclaim, reclaim inside a rectangle, standby, wander, park, and a ground guard have bodies. The ground-orders unit holds the standing, cloak, park, and ground-move orders. The builder-squad
routines and the VTOL formation orders and the landing orders are declared. Unit 26 queues
orders and handles self-destruct with the current mouse modifiers. Both lists
use the shared order scheduler and the match's order slots. The script table's
name and record lookups are not implemented yet.
The squad-slot tallies are declared and implemented. Issuing a building and
seeking a site have bodies, and `build_sites.hpp` holds the module's squad
records (`SquadState`, `BuildSquad`, `BuildSquadTable`) in the game's layout. Choosing the order script for a command has a body. Unit 27 holds the seat sight grids, footprint grades, the chain mark, and order sounds. Releasing the seat sight grids, the footprint grade, the chain mark and the order sound have bodies; preparing them is declared and not implemented. Issuing a build or a move, the drag that picks its units, and the activity bits an order sets are declared and implemented.
Unit 25 fills a seat’s squad slots and runs the flyer build and repair orders.
Seven shared order calls are pending for build progress, repair, script checks,
name and record lookup, goal attachment and unit chatter.
Build, mobile build, feature construction, and repair are declared and implemented.
Unit 07 holds the strike and VTOL squad ticks, the strike, backup and VTOL
constructors, both builder-slot searches, the high-slot search, opening squad
assignment, weapon aim and the finished-unit retarget walk. The backup squad
tick awaits the shared rally step.
Nearby-unit gathering, the build drawn from a seat picture, and the cell class have bodies.
The build list, standing fire order, activity callbacks and unfinished build check have bodies.
Unit 20 walks the carrier's child chain to count children or total their
unsigned sizes. VTOL pickup uses the count, capped at six. Landing and
pickup send carry changes through movement.
Finding a placed unit, reading a whole mission order line and checking
repair and loading are not implemented yet.
`not_implemented_routines()` lists them. Calling `not_implemented` prints
`not implemented:` and the routine name, then ends the program. Builder
squads and the VTOL formation orders and the landing orders are declared. The order object and its queue have bodies, with order and goal stores that reuse freed slots; reading and writing saved orders is declared and not implemented. VTOL reclaim, mobile build, the piece extent, the footprint probe, and build-by-name have bodies, and that order is a pinned record.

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

`kingdoms-sim-orders` prints the 18 names and checks that calling
`not_implemented` ends the program and names the routine. Each unit test
prints that unit's names.
