# Range rings

`oa-ui-range-rings` (`oa/ui/range_rings.hpp`) chooses the circles drawn
around a unit to show its ranges. The records and the ring list belong to
the caller. A layout gives the weapon-slot stride and the fields the
in-play circles read, and the caller turns a weapon reference into that
weapon.

`draw` walks the caller's list. An empty list draws nothing. Each ring
names its distance or a weapon slot, its colour (a palette slot or a direct
colour, steady or alternating with the tick), whether a counted label place
advances, which slot's enable flag gates a weapon, and whether the circle
is dashed.

`draw_in_play` is a separate request. It draws the cloak distance while a
cloak flag is on, and, when the definition says the unit is a kamikaze, a
blast circle that pulses up to half the explosion's area plus the unit's
reach. A ring list is not consulted. Its circles take the layout's two
palette slots, or its two 32-bit colours when `direct_in_play` is set.

No ring list is built into this module. Drawing the circle stays with the
caller: this module only chooses the centre, the radius, the colour, the
label and the dash.
