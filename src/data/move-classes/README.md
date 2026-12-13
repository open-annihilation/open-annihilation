# Movement-class limits

Header-only reader both games use for a movement-class table.

`oa-data-move-classes` (`oa/data/move_classes/read.hpp`, namespace `oa::data::move_classes`) resets a class to water depths of 10000 and -10000 and slope limits of 255, reads footprints, depths and slopes from a CLASS section, walks CLASS0 through CLASS31, and finds a class by name. A record's other fields stay as the caller left them. Each game supplies its own record and adds any keys only that record carries.
