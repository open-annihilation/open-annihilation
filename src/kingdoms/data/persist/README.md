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

## Mission rows, scores and units

`save_open_kingdoms_saved_game` opens the whole bank through the supplied file source. The mission catalogue uses `save_init_empty_blank_record` for an empty row and `save_read_campaign_mission` for a file under the player's SavedGames folder. The menu binds the Summary reader. The catalogue owns its counted strings and releases their storage together.

`save_read_player_scores` and `save_write_player_scores` handle the clock, the local seat and the ten player accounts. Alliance rows include the eleventh seat. Loading clears pause and sets each player's own alliance. The match supplies player information, resource pools, mission kind and team operations.

`save_write_units` stores live units in pool order. Each gets a script, two order lists numbered together, optional motion, current mana and a 235-byte record. The motion functions take the movement module's `Motion` and preserve the three high flags when loading. `save_read_units` accepts version 44, passing each saved slot to the unit resolver. A 233-byte record passes slot zero. Restoring a live unit still needs the resolver. Writing needs the simulation's script and order writers, squad queries and access to the unit's linked records. An absent required call stops with its name.

`kingdoms-data-persist-sections` checks the bank description, catalogue text, player accounts, unit bytes, short records and the shared radar image writer, including rows with a negative pitch.

A saved game holds no Resume account; the original's files have none. Files from earlier engine builds may still carry one: Version, the sizes of the player, pool, shot and unit records, the shared generator, the runtime generator, the generator copy taken at load, wind, the seat records, resource pools, projectiles in use, and the scalar words of each live unit. `save_read_resume_state` reads that account and leaves in place the links a new placement allocates (script, motion, orders, weapons). A bank without the account leaves the match unchanged. A Resume account whose version or record sizes differ, or whose player, pool, shot or unit blob is the wrong length, is refused before any of those words are copied. Such an account may also hold an AiResume blob (squad timers, squad records, member links, build grids and priority rows) and a Paths blob (each moving unit's navigator and the motion words the unit record leaves out). A present AiResume or Paths blob that cannot be read refuses the save before either blob is applied. Loading puts that navigator back after the restored order has bound its goal, and keeps the goal the order owns. Occupancy links stay as saved, and the match rebuilds each cell's head from them.
