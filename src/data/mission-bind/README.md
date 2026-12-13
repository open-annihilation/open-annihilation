# Mission binding

The three fields a loaded mission keeps about itself (its name, its file size and its index) and the schema tables that place its units, start positions and features. Both games call this module. Each game supplies its own records. The map-cell scale is read from the mission record on each use. The string-pool granule and the immunity bit are the caller's.

The list of mission names in a campaign document is the mission-table module. This module does not walk that list.

Target `oa-data-mission-bind`, header `oa/data/mission_bind.hpp`, namespace `oa::data::mission_bind`. The test `data-mission-bind` reads a record that is neither game's.
