# Flying goals

`oa::sim::air_goal_shared` operates directly on the caller's target or seek
record. Each game supplies its own links, position and surface queries,
weapon selection, turn rate, heading and planar length. No goal owns a unit.

A target may follow a flyer at a stand-off distance. A seek goal returns
its current point before advancing in the horizontal plane. A turn rotates
the original step by at most one eighth of the current turn rate and clears
its vertical component. The 48-unit boundary is exclusive. Total Annihilation
also accepts a matching step heading. Kingdoms changes its heading request
when the unit is inside the boundary.

`sim-air-goal-shared-shape` uses reordered fields and a short unit token.
`air-air` and `kingdoms-sim-orders-flying-goal` cover the game records.
