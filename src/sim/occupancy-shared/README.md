# Map occupancy

The templates in `oa/sim/occupancy_shared.hpp` operate in place on the
caller's unit table and row-major plot and bucket tables. They own no
storage. Supply terrain and bucket widths and heights, the off-map bucket,
and the unit table including its reserved slot zero. A map view can use
spans over the game's records.

- `Grid<Access>` links, moves and unlinks bucket members. The head and
  successor use the same encoding. Zero ends a chain. `link` and
  `linked_unit` encode and resolve grid links independently of the plot
  slot. The rectangle walk visits columns first, with one bucket of
  margin, testing each parent and its children separately.
- `Occupancy<Access>` registers, refreshes and removes footprints.
  Access supplies unit geometry, flags, layer selection, plot reads and
  writes, owner and liveness checks, and yard marks. Registration and
  removal change marks on claiming cells. A refresh can also change a
  gate on any yard cell. Removal wakes displaced units before reporting
  the change and restoring any flight state.
- `can_occupy`, `footprint_build_height` and `building_site` use the
  terrain dimensions, sea level and plot heights. The caller resolves
  sight, occupancy exceptions, slope limits and feature properties.
  A special cell contributes the required area of the feature under
  it, or no value when absent. One matching cell suffices for an area
  of one. Larger sites need as many matches as the last feature's area.
- `can_land` tests the footprint under a landing unit through
  `can_occupy`, with one slope limit for dry and submerged ground. A unit
  that avoids water needs ground at or above sea level. The caller tests
  the map border and sight first, and says which occupants block.

- `grade_rectangle` finds the lowest grade in a rectangle and leaves at the
  first zero. `grade_with_border` grades a footprint and, above the edge
  grade, the four strips around it, in `oa/sim/occupancy_shared/grading.hpp`.
  The caller supplies the cell rule and its `GradeBands`: 3, 3 and 1 in
  Total Annihilation, 7, 6 and 4 in Kingdoms.

The Total Annihilation bindings live in
[spatial-state](../../totala/sim/spatial-state/README.md) and the match's building-site
test. Kingdoms' map footprints and its landing test call the same
placement rules over their own plots. The `sim-occupancy-shared` test
exercises a second record layout with a single layer, slot-plus-one grid
links, live and inactive units, yard gates and multi-cell sites. It also
checks the height and placement results on a rectangular map, and the
recorded landings in `tests/landing_cases.hpp`, which Kingdoms' landing
test runs too.

`oa/sim/occupancy_shared/terrain.hpp` prepares the grid from the caller's
plot records. Total Annihilation updates the last row and column with
the available vertices. Kingdoms leaves these edges intact. Both games
spread bucket heights in two passes. `spatial-state`, `map-runtime` and
`kingdoms-app-match-terrain` cover the two layouts.
