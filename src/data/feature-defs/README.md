# Feature definitions

Header-only reader both games use for a feature table.

`oa-data-feature-defs` (`oa/data/feature_defs/read.hpp`, namespace `oa::data::feature_defs`) finds a feature's section across the open documents and a record by its name, appends a section as a record, and fills the wreck links of a table.

`append` reads, in this order: the name and description, the footprint and height, a model or a picture file, the picture's six sequences and then the game's own, the spread chance, energy, damage and flag word, the game's own keys, the spark time, the burn weapon and, for an animating feature, the two cursors. A picture file whose name matches an earlier record's stored file name is not opened again: the record stores the game's reuse word and takes its sequences from the earlier file. `link_wrecks` walks the table as it grows, so a wreck it appends is linked in turn.

Each game supplies one policy type, described at the top of the header: its record and table, the flag bits, the reuse word, how much of a name and a description a record keeps, whether an empty `object` or an empty sequence name counts, its wreck keys in order, whether a missing feature ends the load, and the calls that open a model, a picture, a sequence, a burn weapon and a cursor and read the keys only that game has. The module has no record of its own and includes no game header. Listing the feature files stays with each game.

Total Annihilation's policy is in `src/totala/sim/map-runtime/src/feature_defs.cpp` and Kingdoms' in `src/kingdoms/data/defs/features/src/features.cpp`; their tests (`feature-defs`, `kingdoms-data-defs-features`) check the records this reader produces.
