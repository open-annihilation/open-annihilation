# Visibility state

Terrain speed and the line-of-sight stamps. Terrain speed scans the unit
footprint with unsigned 16-bit accumulation, then treats that word as signed
for both `type_speed * sum` and SetSpeed.

Every stamp goes through a `SightStamp` descriptor and a `SightContext`: the
game's visibility rules and sea level, the standard masks, the altitude
heights and ray table, each player's coverage grid and the shared mapped
words. `sight_context_error` checks a context once at the boundary; the stamp
routines themselves do not throw.

- `project_sight_cell`, `add_area_coverage`, `remove_area_coverage`,
  `map_area`, `update_area_coverage` and `refresh_area_coverage` are the
  stamp routines, standard and altitude branches both.
- `stamp_unit_sight`, `move_unit_sight` and `clear_unit_sight` build the
  descriptor from the canonical `Unit`, `UnitDef` and `Player` and write the
  stamp words back. `unit_sight_stamp` builds the descriptor alone, for a
  caller that keeps its own stamps, as a match's watch of a recorded player
  does.
- `point_sight_cell` is the sight cell a point is read in: X over 32, and
  Z less half the height over 32, through [shared sight](../../../sim/sight/README.md).
  The match reads unit and point sight through it, and `map_area` and the
  remembered-sight queue capacity also use the shared sight helpers.
- `type_sight_stamp`, `place_sight_stamp` and `visit_covered_cells` answer
  what a unit of a type would see from a point without stamping it: the
  descriptor, its placement under a `SightTables` (the masks, altitude
  tables and rules, without the counts), and every cell the rule covers,
  as often as a stamp counts it. The counting and mapping stamps walk the
  same code, so the answer is the stamp's own. A brain reads sight this
  way.
- `remember_sight` keeps the viewer's sight of a dead unit's position in the
  remembered-sight table. `expire_remembered_sight` removes coverage and
  closes gaps through [shared sight](../../../sim/sight/README.md).

Each player's coverage holds, per sight cell, the count of the stamps that
see it, in 16 bits. 3.1c keeps that count in a byte, so a cell 256 stamps
see, as the cells beside a crowd under altitude sight are, reads as out of
sight. `count_in_sight` reads a count one of two ways: the simulation's
reading (`SightReading::simulation`) takes the low byte and keeps 3.1c's
results, and the player's reading (`SightReading::player`) takes the whole
count, for what the player is shown alone.

Under allied vision (`SightContext::allied_vision`, the hack
`intel.allied-los-sharing`) every count of a stamp goes to each player in
use whose row the owner's alliance row names, in player order, then to the
owner, and marks the fog and radar stale. A player another machine
simulates is counted only while it is the viewpoint player, the owner
included; when the owner is not counted the descriptor stays owned by the
last ally counted, so the rest of the same move or fresh stamp (its second
count and its mapping) goes to that ally.

The match (`src/totala/sim/match-runtime`) stamps units on creation and movement,
clears a dying unit's stamp and remembers the viewer's dead for 60 ticks, and
expires that memory every tick.
