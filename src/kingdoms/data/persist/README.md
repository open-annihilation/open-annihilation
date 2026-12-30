# Saved Kingdoms games

Target `oa-kingdoms-data-persist`, header `oa/kingdoms/data/persist.hpp`, namespace `oa::kingdoms::data::persist`.

This library reads and writes the sight grid through the shared saved-game bank. `bank_layout` describes Kingdoms records. `SightGridStorage` pairs the owner's bytes with the reference of the first byte. The caller of the command-line save binds its three hooks (`CommandSaveHooks`). An unset hook ends the program and names the call.

`save_write_terrain_mapping` writes the sight grid under account `Mapping` and blob `Data`. The byte count is half the product of the tile counts, after the high bit of that product is cleared. Tile counts are read before the blob opens. The grid reference is read after it opens. The write runs even when the account is new, the blob is empty, or the count is zero.

`save_read_terrain_mapping` reads that same blob. It copies nothing when the account was created, the blob holds no bytes, or the size differs from the byte count. Tile counts are read after the blob is open and holds bytes. The grid reference is read after the size matches.

`save_prepare_multiplayer_savegame_path` writes a command-line save when the signed token count is greater than one. The token at index 1 is formatted as `savegame\<token>.sav` in a 256-byte buffer. The directory `savegame` is created, then the sections are written with the description `Generic Game Description` and game id `0x29a`. A name that does not fit is cut so the path stays inside the buffer. A count of one or less makes no call. The application does not call this routine.

The description every Kingdoms save carries is `savegame_description`, `Kingdoms Saved Game v1`. The section writer stores that description. The command-line call above passes `Generic Game Description`.

`not_implemented` prints `not implemented:` and the name, then ends the program.

The optional listing beside a save is not supplied here. The list of saved games on the load screen belongs to `src/kingdoms/ui/ingame-menus`.

The saved-game checks load the sight grids of saved games, check their digests, and compare every field and blob after writing and reading each bank. They also exercise short records, invalid blob ranges and a mismatched map.

`kingdoms-data-persist` checks the sight-grid byte count, the command-line path, and that an unset hook ends the program. It also checks the block scramble, its inverse, and the chunk checksum against fixed bytes. `kingdoms-data-persist-saves-data` reads the saved games of the `kingdoms-saves` folder: `OA_REGRESSION_RESOURCES/kingdoms-saves` when that variable names it, otherwise the sibling of `OA_KINGDOMS_CORPUS_DIR`, otherwise `~/open-annihilation/regression-resources/kingdoms-saves`. It unpacks each save's name pool and checks that description against `savegame_description`. It skips when that folder is not installed.

## Scores and units

`save_open_kingdoms_saved_game` opens the whole bank through the supplied file source. 

`save_read_player_scores` and `save_write_player_scores` handle the clock, the local seat and the ten player accounts. Alliance rows include the eleventh seat. Loading clears pause and sets each player's own alliance. The match supplies player information, resource pools, mission kind and team operations. The reader stores the seat, logo and team as they stand. `saved_players_fit` tests them first, and a restore that finds one out of range stops before it changes the match.

`save_write_units` stores live units in pool order. Each gets a script, two order lists numbered together, optional motion, current mana and a 235-byte record. The motion functions take the movement module's `Motion` and preserve the three high flags when loading. `save_read_units` accepts version 44, passing each saved slot to the unit resolver. A 233-byte record passes slot zero. `saved_unit_ids` lists the numbers that hold a record, so a count the file overstates costs nothing. The caller supplies the unit resolver for a load, and for a save the script and order writers, squad queries and access to the unit's linked records (`src/kingdoms/app/src/saved_units.cpp`). An absent required call stops with its name.

`kingdoms-data-persist-sections` checks the bank description, catalogue text, player accounts, unit bytes, short records, an overstated unit count, player numbers out of range and the shared radar image writer, including rows with a negative pitch.

A saved game uses the game's own accounts. It holds no Resume account. A file that still carries one, which an earlier engine build wrote, is refused: Load reports SAVED_GAME_CURRUPT and does not start the match. So is a file whose local seat, logo or team is out of range. So is a file that asks for more units, orders, squads, players or moving features than a match holds. So is a file the installed game cannot load: its map is missing or has fewer starts than the save has players, a feature lies outside the map, a unit's script record does not fit the installed script, or it was played with another mod. The game's own box says so over the screen or the battle the file was chosen in. A fault that shows only while the units are placed ends the load with the same box, after the running battle has been left.
