# Sight buffers and remembered sight

`oa::sim::sight` in `oa/sim/sight.hpp` works directly on the caller's grids,
unit table and bounded queue. It owns no match state.

`refill` fills the requested mapped bytes, resets active players' counts in
their own cell widths, then visits live units after slot zero. Each game
supplies the coverage spans and the stamp operation that selects the player.
An empty mapped span preserves exploration.

`deadline` adds the supplied delay with unsigned wrap. `expire` removes
stamps strictly after their deadlines, reading the count again after a
removal. `compact` preserves order and leaves the old tail in place.
Total Annihilation normally compacts on every tick. Kingdoms compares the
initial count less removals with the current count before closing gaps.

`sim-sight` exercises a different record layout. The match, visibility state
and Kingdoms visibility tests exercise the two games' bindings.

`project_heights` in `oa/sim/sight/heights.hpp` takes a plot sampler
and the destination pairs. It blends the high and low ground on both
sides of each projected row and limits both heights to sea level.
`visibility-state` and `kingdoms-app-match-terrain` check the two layouts.
