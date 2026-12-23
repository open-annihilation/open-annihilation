# Kingdoms feature definitions

Reads feature files into feature records.

The section search, the record's common fields, picture reuse, the six picture sequences and the wreck pass are the reader both games share, `oa-data-feature-defs` (`src/data/feature-defs`). This module supplies Kingdoms' policy for it: the record, its flag keys, the model and side match, the flames, the sound and damage keys, the burn weapon block, the names kept beside each record, and the rule that a wreck no file defines is the none index. It also lists the feature files and clears the rotting mark.

`net_list_feature_files` scans the mounted features directory recursively.
The match keeps the parsed documents in directory order. `load_feature_names`
reads the selected names and follows wreck links in that same set of documents.
An empty file contributes no definitions. Once the wreck pass is complete,
`release_feature_files` frees the trees and directory storage together.

A fresh record starts clear, so a byte the load does not write stays 0. A missing description is empty. Footprints, height, damage and spread chance keep the low part of the integer. Energy and a sacred site are the file's numbers with no scale. Spark time and the time a corpse takes to rot are seconds times 30, truncated toward zero, and the rot time keeps its low 16 bits.

A picture feature sets the picture bit and remembers the picture name. A name whose first 16 bytes match an earlier feature's stored picture name stores the six bytes `REUSE` and a terminating zero, and leaves the other ten bytes as they were. A model feature clears the picture bit. The first three characters of the object name select a side prefix, the last match winning, and that side's palette, stone and frozen pictures are copied. No match stores the caller's feature palette and leaves stone and frozen at 0.

Flag keys keep the low bit of the integer, so 2 stores off and 3 stores on. Auto-reclaim starts on. A feature that is not indestructible is marked as rotting; an indestructible one is not. After wrecks are linked, a rotting feature is followed through the wreck it leaves and the wreck it burns to. If one of those is both indestructible and blocking, the rotting mark is cleared. The two bytes after the spread chance are left 0.

A damage category is lowercased and hashed with the shared text hash. An absent category stores 0. A sound class is the number of that name in the list the caller supplies, or -1. The class is kept only when its delay is at least one tick; the variance is still stored whenever a class number was found. A burn weapon is the `BurnWeapon` block, not the `burnweapon` key.

Picture, sequence, model and weapon references stay 0 unless a host opens them. The names the file asked for, including a blank one, are kept beside the record. An animating feature starts its cursors only when those sequences were opened.

`load_text` and `load_catalog` keep the first section of a repeated name. `load_names` appends every requested name, then the same wreck and rot passes. `load_feature` appends one section and does not resolve wrecks. `find` returns the first match.

Target `oa-kingdoms-data-defs-features`, header `oa/kingdoms/data/defs_features.hpp`, namespace `oa::kingdoms::data::defs_features`.

The test `kingdoms-data-defs-features` checks the records a file produces. `kingdoms-data-defs-features-data` checks that every installed feature file loads and pins twenty of the records.
