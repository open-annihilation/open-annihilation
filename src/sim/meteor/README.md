# Meteor storms

A meteor storm runs over a record the caller supplies. The fields are member
pointers, so each caller keeps its own record size and its own placement of
every field.

`oa-sim-meteor` (`oa/sim/meteor.hpp`, namespace `oa::sim::meteor`) turns storms
on by storing 1 in the enabled member and off by storing 0. A record that
holds only that flag can do both. Configuring a storm copies the weapon name
and radius and converts density, duration and interval into ticks at 30 per
second, truncating toward zero. A density of 0 makes an infinite hit
quotient, which truncates to 0.

Resetting stops the strike, schedules the next one after one hit interval,
and stores the weapon the caller finds. A missing weapon, or one the caller
does not accept as a meteor weapon, is replaced by the caller's
missing-weapon reference.

A strike draws a target cell and an origin up to 15 cells away from the
caller's rand() stream, then launches a projectile each hit interval from
above the origin. The launch offset uses the shared table sine and cosine.
The caller supplies the tick, the map size, the random draws and the
projectile spawn. The velocity's `origin * 0xfff + target` product wraps in
the 20-bit shift to `(target - origin)` cells over 90 ticks.
