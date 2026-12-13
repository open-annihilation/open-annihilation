# Range rings

`oa-ui-range-rings` (`oa/ui/range_rings.hpp`) chooses the circles drawn
around a unit to show its ranges. The records belong to the caller. A layout
gives every field offset and width and the weapon-slot stride, and the caller
turns a weapon reference into that weapon.

With no ring list, the circles are the ones Total Annihilation draws. In play
that is the minimum cloak distance while the unit is cloaked, and for a
kamikaze unit a blast circle that pulses up to half the explosion's area,
plus the unit's reach. With the range display on, the labelled distances and
the weapon ranges are drawn. Weapon rings blink as the tick's low bit changes,
and they are dashed when the caller says so.

A caller that passes a ring list gets those rings and no others. Each ring
names its distance or a weapon slot, its colour (a palette slot or a direct
colour, steady or alternating with the tick), whether a counted label place
advances, and whether the weapon must be enabled. No other game's ring list
is built into this module. Drawing the circle stays with the caller: this
module only chooses the centre, the radius, the colour, the label and the dash.
