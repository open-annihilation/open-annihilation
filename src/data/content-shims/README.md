# Compatibility shims

`oa-data-content-shims` holds the engine's compatibility shims: small
corrections to exact files of published mods whose data cannot work as
written, in 3.1c as in the engine. Header `oa/data/content_shims.hpp`,
namespace `oa::data::content_shims`. The policy, the list of shims with
their evidence and how to add one are in
[docs/mods/compatibility-shims.md](../../../docs/mods/compatibility-shims.md).

## Entry points

- `shims()` returns the engine's table, `engine_table` in
  `src/content_shims.cpp`. Each `Shim` names one file by its kind, size and
  SHA-256 and replaces one little-endian word (`WordPatch`: offset, the word
  expected there, its replacement). The shims of one file sit together.
- `apply_shims(kind, bytes, table)` corrects a file a loader has just read.
  It hashes the file only when a shim of that kind names its size, applies
  every shim of the first file that matches, in table order and only when
  each finds the word it expects, and returns them as a run of the table;
  otherwise the file is left as it is and the run is empty.
- `table_problem(table, index)` checks that a table can be applied as
  written: ids, files and summaries named, ids unique, every word inside its
  file and changed, no two words of a file overlapping, a file's shims
  together.

## Who applies them

- `FileKind::unit_script`: `oa::sim::unit_spawn::load_runtime_type`, before
  it parses a unit's COB script (the script's file hash, its identity in
  saves, is taken of the file as read), and the console's reload of a unit
  type; and `oa::netgame::sync::unit_script_checksum`, the unit sync's hash
  of a unit's script, so that machines that run a script differently report
  different checksums for its unit. The application logs each shim applied
  as a match loads its types (`Runtime::bootstrap_match`).

The module holds no state: the table is constant, and nothing is allocated.

## Tests

`data-content-shims` (`tests/content_shims_test.cpp`): a shim corrects the
exact bytes it names and nothing else; a file one byte away, of another
size or empty is left alone; a table whose word is not where it says leaves
the file alone (the wrong-bytes guard), and so does one whose word lies past
the file's end; a file's shims apply together or not at all; each table
problem is found; and the engine's own table is usable. `net-sync` checks
that a corrected script's unit-sync checksum is the corrected file's.
`native-content-shims` plays the corrected upgrades headless when
`OA_CONTENT_SHIMS_MOD_DIR` names the folder of the mod they belong to.
