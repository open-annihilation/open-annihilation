# Build sites

`oa/sim/build_site.hpp` places a footprint on a grid of 16-unit cells.
`footprint_origin_cell` rounds the near edge of each axis, with ties going
to the greater cell. `footprint_centre` puts the centre back in 16.16 world
units. Both calculations wrap at 32 bits.

`snap_build_position` updates x and z and returns the origin. For a whole
unit, `snap_to_build_grid` leaves mobile units alone. For a structure it
uses the definition's footprint and asks the game's map for a height at
that origin, even off the map. The height lookup owns the bounds check.
The caller supplies the movement code, map access and height lookup.

`sim-build-site` checks an independent record layout. The match construction
and Kingdoms map tests exercise the two games' own records.
