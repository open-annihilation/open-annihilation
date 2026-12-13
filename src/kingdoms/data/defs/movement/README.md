# Kingdoms movement classes

Reads the movement-class definition file into 32 class records.

A fresh table gives every class, including one the file never names, a maximum water depth of 10000, a minimum of -10000, the same two bad depths, and slope limits of 255. A missing bad depth copies the depth just read, and a missing bad slope is half the slope just read. The maximum slope is then limited by the maximum water slope, and each bad slope by its maximum.

Footprints, water depths and slopes are read by the shared movement-class reader. This record adds the two bad water depths. The bytes after the slope limits are carried with the class. A load stores zero in the noted unit and in the near and far tick bounds, and leaves the bytes around them. The table is reset on each load; the game sets it once at start-up.

Target `oa-kingdoms-data-defs-movement`, header `oa/kingdoms/data/defs_movement.hpp`, namespace `oa::kingdoms::data::defs_movement`.

`load_text` parses the file and does not open one. `find` looks a class up by name. The test `kingdoms-data-defs-movement` checks the limits, and `kingdoms-data-defs-movement-data` checks every limit of the eleven classes in an installed game.
