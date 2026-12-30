# Sea occupy

The occupy code a unit's script hears for where that unit sits in the sea.
Target `oa-sim-occupy`, header `oa/sim/occupy.hpp`, namespace `oa::sim::occupy`.

`update_sea_occupy` is a template over the caller's unit, definition and map.
The unit provides its layer flags, its 16.16 height and the stored code. The
definition provides the waterline byte and the model's 16.16 top. The map
provides the sea level byte. A caller says whether the waterline is tested
before the surface band, and whether an air unit takes the same bands as a
ground unit or a code the caller supplies.

A ground unit above the sea is above (4). Below the sea the last band that
holds wins: the surface (1) when the unit is less than five world units down,
the waterline (2), then submerged (3) when the model top is below the sea.
When none holds, the stored code stays. Any other layer is none (0). The
script runs only when the code changes, and the new code is stored after that
call.

Total Annihilation calls this with its own unit and definition, an air unit on
the same bands, and the water-state rule choosing the band order. The test
`sim-occupy` runs the same cases on two record shapes whose strides and field
offsets differ.

Nothing in this module is left without a body.
