# Kingdoms match digest

`oa-kingdoms-sim-brains` folds a tick and the live units into one digest.
`world_digest` in `oa/kingdoms/sim/brains.hpp` is that function. The same
units and tick produce the same digest.

A Kingdoms brain is seated by the shared host (`oa::sim::brains`), through
the Kingdoms app. This library does not load a script, keep a seat, or
remember orders.
