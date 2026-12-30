# Kingdoms definition text

Target `oa-kingdoms-data-tdf`, header `oa/kingdoms/data/tdf.hpp`, namespace `oa::kingdoms::data::tdf`.

The shared reader parses definition text. How many sections a block holds is `oa::formats::tdf::child_count`. That call takes the block and nothing else.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-data-tdf` checks that calling `not_implemented` ends the program and prints the name it was given. `kingdoms-data-tdf-sections` checks that `child_count` is called with only a block.

`reader::load_campaign_book` loads one campaign book, shows its file name, and advances the selected mission from the saved Victory key. `reader::open_path` reads one definition file. `oa::formats::tdf::buffer_hash` folds a body. A path of 256 bytes is the engine's limit: one that does not fit ends the program and names the path. An unset call ends the program and names that call. `kingdoms-data-tdf-reader` checks these.

`oa/kingdoms/data/tdf/asset_open.hpp` binds `reader::open_path` to the mounted game files, once for every caller. `reader::asset_open_hooks` opens, sizes, reads and closes a file of the `AssetStore` in a `reader::AssetSource`, and passes on whether it came from an archive (1) or is a loose file (0). The caller supplies `describe`, so each decides what a file that does not parse means:

* The mission unit list ends the program when it does not parse, and also when it is there but cannot be read (`AssetSource::failed`). Without the list every unit would be allowed.
* The menu's track numbers (`interface.tdf`) and the computer players' names (`AINames.tdf`) are left out when their file does not parse or cannot be read. This is the engine's own answer: the game itself closes when any definition file does not parse. Both files are optional here, and a damaged one in an add-on does not close the game.

A file that is absent or empty is not an error for any of them. `reader::base_variant` and `reader::write_base_path` are the two path calls the last two share: no variant directory is active, and the path is the base directory's. `kingdoms-data-tdf-reader` checks a loose, an archived, an absent, an empty and a damaged file, and `kingdoms-data-tdf-installed-data` opens the two installed files.
