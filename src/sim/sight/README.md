# Sight buffers and remembered sight

`oa::sim::sight` in `oa/sim/sight.hpp` works directly on the caller's grids,
unit table and bounded queue. It owns no match state.

`cell_shift` (5, for 32-unit cells), `queue_capacity` (20 remembered stamps),
`high_word`, `seat_bit`, `mapped_bit_set`, `cell_at` and `point_cell` share the
projected sight-cell lookup (`x >> 5`, `(z - (y >> 1)) >> 5`, unsigned bounds)
and mapped-word bit test across both games. `footprint_visible` tests the near
and diagonally opposite corners of a 16-unit plot footprint, and
`corners_visible` walks the four corners of a unit's bounding box.
`floor_above_sea` gives the lowest stamp height, `visible_choice` picks
between the mapped bit and a caller-supplied count test, and
`restamp_moved` (with `restamp_height_slack` and `RestampPlacement`) moves
a stamp whose cell changed or whose height moved by more than five, in
remove, record and stamp order, each game supplying its own placement,
record and stamp steps.

`mark_seen` is the last step of both games' contact pass: it marks each live
unit that is not yet marked, does not conceal itself and stands in sight.

`refill` fills the requested mapped bytes, resets active players' counts in
their own cell widths, then visits live units after slot zero. Each game
supplies the coverage spans and the stamp operation that selects the player.
An empty mapped span preserves exploration.

`deadline` adds the supplied delay with unsigned wrap. `expire` removes
stamps strictly after their deadlines, reading the count again after a
removal. `compact` preserves order and leaves the old tail in place.
Total Annihilation normally compacts on every tick. Kingdoms compares the
initial count less removals with the current count before closing gaps.

`sim-sight` exercises the cell projection, mapped-bit helpers, footprint
corners, buffer refill and queue expiry on a standalone layout. The match,
visibility state and Kingdoms visibility tests exercise the two games' bindings.

`project_heights` in `oa/sim/sight/heights.hpp` takes a plot sampler
and the destination pairs. It blends the high and low ground on both
sides of each projected row and limits both heights to sea level.
`visibility-state` and `kingdoms-app-match-terrain` check the two layouts.
