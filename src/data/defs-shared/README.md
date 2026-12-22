# Shared definition tables (`oa-data-defs-shared`)

Shared table and unit-definition helpers used by both Total Annihilation and
Total Annihilation: Kingdoms:

- `oa/data/defs_shared/flag_keys.hpp`: on/off keys read into the bits of a flag
  word (`read_flags`) from each game's table of `FlagKey` rows, and the same
  rule for one value (`with_flag`).
- `oa/data/defs_shared/translation_table.hpp`: sorted case-sensitive string
  catalogue (`TranslationTable`) parameterised by text-length cap, UTF-8 cut
  boundary and empty-entry rules (`TranslationRules`).
- `oa/data/defs_shared/yard_map.hpp`: YardMap compiler (`compile_yard_map`)
  parameterised by each game's `YardCodes` table, plus the 16.16 footprint
  half-extents (`footprint_min`, `footprint_max`) and wrapping 32-bit helpers
  (`wrapping_add`, `wrapping_sub`).
