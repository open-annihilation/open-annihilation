# Unit selection

Selecting, marking and grouping units over a record the caller supplies.
The record's size is the stride from one unit to the next. The caller names
each field, the bit that means selected, how many type ids the bit set
holds, and which units may be chosen or are on screen.

`oa-sim-selection-shared` (`oa/sim/selection_shared.hpp`, namespace
`oa::sim::selection_shared`) holds the walks:

- whether an id is in the on-screen list
- selecting every shown unit whose type matches one already selected
- selecting by a type mask, adding or replacing, on screen or across the map
- setting the selected bit on listed units a caller accepts
- clearing flag bits a caller names, on the units a caller keeps
- the next selected id, wrapping the caller's id range
- marking listed units visited
- the screen rectangle of a drag, and whether a unit's map point lies in it
- selecting the units a box test takes, toggling or replacing
- counting units, and stopping at the first a caller accepts
- moving selected units into a squad
- recalling a squad, including the summed map position of the units that belong

The caller clears the type-bit words before gathering types. A type id at
or past the bit count is ignored. Map coordinates are already whole numbers:
the caller reads them out of its own record. Speech, the selection sound,
the order panel and the camera stay with the caller.

A list of the units that are selected, grown by the caller, is not
implemented.
