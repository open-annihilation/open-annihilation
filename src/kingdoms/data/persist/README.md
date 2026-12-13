# Saved Kingdoms games

Target `oa-kingdoms-data-persist`, header `oa/kingdoms/data/persist.hpp`, namespace `oa::kingdoms::data::persist`.

This library reads and writes the sight grid through the shared saved-game bank. `bank_layout` describes Kingdoms records. `SightGridStorage` pairs the owner's bytes with the reference of the first byte. The command parser, file layer and mission section writer bind the three command-line save hooks. An unset hook ends the program and names the call.

`save_write_terrain_mapping` writes the sight grid under account `Mapping` and blob `Data`. The byte count is half the product of the tile counts, after the high bit of that product is cleared. Tile counts are read before the blob opens. The grid reference is read after it opens. The write runs even when the account is new, the blob is empty, or the count is zero.

`save_read_terrain_mapping` reads that same blob. It copies nothing when the account was created, the blob holds no bytes, or the size differs from the byte count. Tile counts are read after the blob is open and holds bytes. The grid reference is read after the size matches.

`save_prepare_multiplayer_savegame_path` writes a command-line save when the signed token count is greater than one. The token at index 1 is formatted as `savegame\<token>.sav` in a 256-byte buffer. The directory `savegame` is created, then the sections are written with the description `Generic Game Description` and game id `0x29a`. A name that does not fit is cut so the path stays inside the buffer. A count of one or less makes no call.

The description every Kingdoms save carries is `savegame_description`, `Kingdoms Saved Game v1`. The section writer stores that description. The command-line call above passes `Generic Game Description`.

`not_implemented_routines()` is empty. `not_implemented` prints `not implemented:` and the name, then ends the program. Both live in `src/persist.cpp`.

The optional listing beside a save is not supplied here. The list of saved games on the load screen belongs to `src/kingdoms/ui/ingame-menus`.

The saved-game checks load seven sight grids, check their digests, and compare every field and blob after writing and reading each bank. They also exercise short records, invalid blob ranges and a mismatched map.

`kingdoms-data-persist` checks the sight-grid byte count, the command-line path, and that an unset hook ends the program. It also checks the block scramble, its inverse, and the chunk checksum against fixed bytes. `kingdoms-data-persist-saves-data` reads the suite's `kingdoms-saves` resource: `OA_REGRESSION_RESOURCES/kingdoms-saves` when that variable names it, otherwise the sibling of `OA_KINGDOMS_CORPUS_DIR`, otherwise `~/open-annihilation/regression-resources/kingdoms-saves`. It unpacks each save's name pool and checks that description against `savegame_description`. It skips when that folder is not installed.
